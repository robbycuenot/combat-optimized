/* where the light of a moving object is: the game looks its marker up by name (the object's tag, its list of attachments, the text, the model, the marker, the instance), makes a matrix from the instance,
   multiplies whole matrices, and then reads the light's tag for the sphere it reaches. Everything but the bone's matrix is the same for every light in that place of that kind of object: kept here, 64 bytes
   each. The sums are those of matrix4x3_multiply and light_compute_bounding_sphere, in the same order. Included by object_lights.c */
enum { OBJ7_LAMPS = 64, OBJ7_LAMP_MARKER = 1, OBJ7_LAMP_ROOT, OBJ7_LAMP_OTHER };      /* on its marker; no such marker: on the first bone as it is; anything else: the long way */
static struct obj7_lamp { long definition_index, light_definition_index; short attachment; byte kind, node, region, permutation, has_along, pad; float forward[3], up[3], position[3], along, radius; long unused; } obj7_lamps[OBJ7_LAMPS] __attribute__((aligned(32)));
static byte obj7_lamp_of[MAXIMUM_LIGHTS_PER_MAP];		/* light -> the one it had last */
static int obj7_lamp_tags; extern int port_tags_changed; extern short model_find_marker(long model_index, char const *name);
typedef float obj7_v __attribute__((vector_size(16))); typedef float obj7_h __attribute__((vector_size(8), aligned(4), may_alias));
/* x, 0, y, z: in the pieces they were written in */
static __forceinline obj7_v obj7_read(float const *p) { obj7_v r; __asm__("movss %1, %0\n\tmovhps %2, %0" : "=&x"(r) : "m"(p[0]), "m"(*(obj7_h const *)(p + 1))); return r; }
static __forceinline void obj7_write(float *p, obj7_v v) { __asm__("movss %2, %0\n\tmovhps %2, %1" : "=m"(p[0]), "=m"(*(obj7_h *)(p + 1)) : "x"(v)); }
static __forceinline obj7_v obj7_one(float const *p) { obj7_v r; __asm__("movss %1, %0\n\tshufps $0, %0, %0" : "=x"(r) : "m"(*p)); return r; }

static __attribute__((noinline)) void obj7_lamp_new(struct obj7_lamp *p, struct point_light const *light, struct object_datum const *object)
{
	struct point_light_definition const *d = point_light_definition_get(light->definition_index); long const model_index = object_definition_get(object->definition_index)->object.model.index;
	char const *name = object_get_attachment_marker_name(light->object_index, light->object_attachment_index); float radius = d->geometry.radius_modifier_upper_bound * d->geometry.radius; short marker_index;

	memset(p, 0, sizeof *p); p->kind = OBJ7_LAMP_OTHER; p->definition_index = object->definition_index; p->light_definition_index = light->definition_index; p->attachment = light->object_attachment_index;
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
	if ((marker_index = model_find_marker(model_index, name)) == NONE) p->kind = OBJ7_LAMP_ROOT;
	else
	{
		struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model_definition_get(model_index)->markers, marker_index, struct model_marker);

		if (marker->instances.count == 1)
		{
			struct model_marker_instance const *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, 0, struct model_marker_instance); real_matrix4x3 matrix;

			matrix4x3_from_point_and_quaternion(&matrix, &instance->translation, &instance->rotation);
			p->region = instance->region_index; p->permutation = instance->permutation_index; p->node = instance->node_index; p->kind = OBJ7_LAMP_MARKER;
			memcpy(p->forward, &matrix.forward, 12); memcpy(p->up, &matrix.up, 12); memcpy(p->position, &matrix.position, 12);
		}
	}
}
#define OBJ7_LAMP_IS(p) ((p)->kind && (p)->definition_index == object->definition_index && (p)->light_definition_index == light->definition_index && (p)->attachment == light->object_attachment_index)
static __attribute__((noinline)) struct obj7_lamp *obj7_lamp_find(struct point_light const *light, struct object_datum const *object)
{
	static int next; struct obj7_lamp *p;

	for (p = obj7_lamps; p < obj7_lamps + OBJ7_LAMPS; p++) if (OBJ7_LAMP_IS(p)) return p;
	p = &obj7_lamps[next = (next + 1) % OBJ7_LAMPS]; obj7_lamp_new(p, light, object);
	return p;
}
/* sets position, forward and up of the light and the sphere it reaches. 0: do it the long way */
static __forceinline int obj7_lamp_place(struct point_light *light, int light_number, struct object_datum const *object, real_point3d *center, real *radius)
{
	struct obj7_lamp *p = &obj7_lamps[obj7_lamp_of[light_number]]; real_matrix4x3 const *m = object_get_node_matrices(light->object_index);

	if (obj7_lamp_tags != port_tags_changed) { memset(obj7_lamps, 0, sizeof obj7_lamps); obj7_lamp_tags = port_tags_changed; }
	if (!OBJ7_LAMP_IS(p)) { p = obj7_lamp_find(light, object); obj7_lamp_of[light_number] = p - obj7_lamps; }
	if (p->kind == OBJ7_LAMP_OTHER) return 0;
	if (p->kind == OBJ7_LAMP_MARKER && object->object.region_permutations[p->region] == p->permutation)
	{
		obj7_v F, L, U; m += p->node; F = obj7_read(&m->forward.i); L = obj7_read(&m->left.i); U = obj7_read(&m->up.i);
#define OBJ7_ALONG(v) (F * obj7_one(&(v)[0]) + L * obj7_one(&(v)[1]) + U * obj7_one(&(v)[2]))
		obj7_write(&light->position.x, OBJ7_ALONG(p->position) * obj7_one(&m->scale) + obj7_read(&m->position.x));
		obj7_write(&light->forward.i, OBJ7_ALONG(p->forward)); obj7_write(&light->up.i, OBJ7_ALONG(p->up));
	}
	else { light->position = m->position; light->forward = m->forward; light->up = m->up; }		/* as object_get_marker_by_name when there is none */
	*radius = p->radius;
	if (p->has_along) point_from_line3d(&light->position, &light->forward, p->along, center); else *center = light->position;
	return 1;
}
