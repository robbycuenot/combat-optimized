/* where the light of a moving object is: the game looks its marker up by name (the object's tag, its list of attachments, the text, the model, the marker, the instance), makes a matrix from the instance,
   multiplies whole matrices, and then reads the light's tag for the sphere it reaches. Everything but the bone's matrix is the same for every light in that place of that kind of object: kept here, 64 bytes
   each. The sums are those of matrix4x3_multiply and light_compute_bounding_sphere, in the same order. Included by object_lights.c */
enum { MOVING_LAMPS = 64, MOVING_LAMP_MARKER = 1, MOVING_LAMP_ROOT, MOVING_LAMP_OTHER };      /* on its marker; no such marker: on the first bone as it is; anything else: the long way */
static struct moving_lamp { long definition_index, light_definition_index; short attachment; byte kind, node, region, permutation, has_along, pad; float forward[3], up[3], position[3], along, radius; long unused; } moving_lamps[MOVING_LAMPS] __attribute__((aligned(32)));
static byte moving_lamp_of[MAXIMUM_LIGHTS_PER_MAP];		/* light -> the one it had last */
static int moving_lamp_tags; extern int port_tags_changed; extern short model_find_marker(long model_index, char const *name);
typedef float moving_v __attribute__((vector_size(16))); typedef float moving_h __attribute__((vector_size(8), aligned(4), may_alias));
/* x, 0, y, z: in the pieces they were written in */
static __forceinline moving_v moving_read(float const *p) { moving_v r; __asm__("movss %1, %0\n\tmovhps %2, %0" : "=&x"(r) : "m"(p[0]), "m"(*(moving_h const *)(p + 1))); return r; }
static __forceinline void moving_write(float *p, moving_v v) { __asm__("movss %2, %0\n\tmovhps %2, %1" : "=m"(p[0]), "=m"(*(moving_h *)(p + 1)) : "x"(v)); }
static __forceinline moving_v moving_one(float const *p) { moving_v r; __asm__("movss %1, %0\n\tshufps $0, %0, %0" : "=x"(r) : "m"(*p)); return r; }

static __attribute__((noinline)) void moving_lamp_new(struct moving_lamp *p, struct point_light const *light, struct object_datum const *object)
{
	struct point_light_definition const *d = point_light_definition_get(light->definition_index); long const model_index = object_definition_get(object->definition_index)->object.model.index;
	char const *name = object_get_attachment_marker_name(light->object_index, light->object_attachment_index); float radius = d->geometry.radius_modifier_upper_bound * d->geometry.radius; short marker_index;

	memset(p, 0, sizeof *p); p->kind = MOVING_LAMP_OTHER; p->definition_index = object->definition_index; p->light_definition_index = light->definition_index; p->attachment = light->object_attachment_index;
	/* light_compute_bounding_sphere(light_index, TRUE, FALSE, TRUE) */
	if (!TEST_FLAG(d->flags, _light_no_specular_bit)) radius *= d->geometry.specular_radius_multiplier;
	if (radius < d->geometry.lens_flare_radius) p->radius = d->geometry.lens_flare_radius;
	else if (d->geometry.cutoff_angle < _pi2)
	{
		p->has_along = 1;
		if (d->geometry.cutoff_angle < _pi / 4.f) p->along = p->radius = radius / d->geometry.runtime_cosine_cutoff_angle;
		else { p->radius = radius * d->geometry.runtime_sine_cutoff_angle; radius *= d->geometry.runtime_cosine_cutoff_angle; p->along = radius; }
	}
	else p->radius = radius;
	if (model_index == NONE) return;
	if ((marker_index = model_find_marker(model_index, name)) == NONE) p->kind = MOVING_LAMP_ROOT;
	else
	{
		struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model_definition_get(model_index)->markers, marker_index, struct model_marker);

		if (marker->instances.count == 1)
		{
			struct model_marker_instance const *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, 0, struct model_marker_instance); real_matrix4x3 matrix;

			matrix4x3_from_point_and_quaternion(&matrix, &instance->translation, &instance->rotation);
			p->region = instance->region_index; p->permutation = instance->permutation_index; p->node = instance->node_index; p->kind = MOVING_LAMP_MARKER;
			memcpy(p->forward, &matrix.forward, 12); memcpy(p->up, &matrix.up, 12); memcpy(p->position, &matrix.position, 12);
		}
	}
}
#define MOVING_LAMP_IS(p) ((p)->kind && (p)->definition_index == object->definition_index && (p)->light_definition_index == light->definition_index && (p)->attachment == light->object_attachment_index)
static __attribute__((noinline)) struct moving_lamp *moving_lamp_find(struct point_light const *light, struct object_datum const *object)
{
	static int next; struct moving_lamp *p;

	for (p = moving_lamps; p < moving_lamps + MOVING_LAMPS; p++) if (MOVING_LAMP_IS(p)) return p;
	p = &moving_lamps[next = (next + 1) % MOVING_LAMPS]; moving_lamp_new(p, light, object);
	return p;
}
/* sets position, forward and up of the light and the sphere it reaches. 0: do it the long way */
static __forceinline int moving_lamp_place(struct point_light *light, int light_number, struct object_datum const *object, real_point3d *center, real *radius)
{
	struct moving_lamp *p = &moving_lamps[moving_lamp_of[light_number]]; real_matrix4x3 const *m = object_get_node_matrices(light->object_index);

	if (moving_lamp_tags != port_tags_changed) { memset(moving_lamps, 0, sizeof moving_lamps); moving_lamp_tags = port_tags_changed; }
	if (!MOVING_LAMP_IS(p)) { p = moving_lamp_find(light, object); moving_lamp_of[light_number] = p - moving_lamps; }
	if (p->kind == MOVING_LAMP_OTHER) return 0;
	if (p->kind == MOVING_LAMP_MARKER && object->object.region_permutations[p->region] == p->permutation)
	{
		moving_v F, L, U; m += p->node; F = moving_read(&m->forward.i); L = moving_read(&m->left.i); U = moving_read(&m->up.i);
#define MOVING_ALONG(v) (F * moving_one(&(v)[0]) + L * moving_one(&(v)[1]) + U * moving_one(&(v)[2]))
		moving_write(&light->position.x, MOVING_ALONG(p->position) * moving_one(&m->scale) + moving_read(&m->position.x));
		moving_write(&light->forward.i, MOVING_ALONG(p->forward)); moving_write(&light->up.i, MOVING_ALONG(p->up));
	}
	else { light->position = m->position; light->forward = m->forward; light->up = m->up; }		/* as object_get_marker_by_name when there is none */
	*radius = p->radius;
	if (p->has_along) point_from_line3d(&light->position, &light->forward, p->along, center); else *center = light->position;
	return 1;
}
