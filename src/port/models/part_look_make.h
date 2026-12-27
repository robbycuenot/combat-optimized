/* the making of part_look.h's records; included once, by rasterizer_xbox_models.c */
#pragma once
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
struct part_look *part_looks;
unsigned char part_look_heads[PART_LOOK_HEADS];
int part_look_tags = -1;
static int part_look_count;

static void part_look_make(struct part_look *l, struct shader const *shader)
{
	struct _shader_model const *m = &((struct shader_model const *)shader)->model; struct shader_texture_animation const *t = &m->animation; real_vector3d gradient;

	memset(l, 0, sizeof *l);
	l->shader = shader; l->type = shader->base.type;
	if (l->type==_shader_type_environment) return;
	l->flags = m->flags; l->translucency = m->translucency;
	/* sources that are none of 1 to 4 count as none */
	l->diffuse_change_color_source = m->diffuse_change_color_source>0 && m->diffuse_change_color_source<5 ? m->diffuse_change_color_source : 0;
	l->self_illumination_color_source = m->self_illumination_color_source>0 && m->self_illumination_color_source<5 ? m->self_illumination_color_source : 0;
	l->base_map = m->base_map.index; l->detail_map = m->detail_map.index; l->multipurpose_map = m->multipurpose_map.index; l->reflection_map = m->reflection_map.index;
	l->detail_u = m->detail_map_scale; l->detail_v = m->detail_map_scale * m->detail_map_v_scale; l->map_scale = m->map_scale;
	l->detail_function = (signed char)m->detail_function; l->detail_mask = (signed char)m->detail_mask;
	l->perpendicular = m->reflection_view_perpendicular_color; l->parallel = m->reflection_view_parallel_color;
	l->reflection_falloff_distance = m->reflection_falloff_distance; l->reflection_cutoff_distance = m->reflection_cutoff_distance;
	/* between two equal colours it does not matter where */
	subtract_vectors3d((real_vector3d *)&m->self_illumination_animation_color_upper_bound, (real_vector3d *)&m->self_illumination_animation_color_lower_bound, &gradient);
	l->blinks = m->self_illumination_animation_function != _periodic_function_one && (gradient.i != 0.f || gradient.j != 0.f || gradient.k != 0.f);
	vector_from_line3d((real_point3d *)&m->self_illumination_animation_color_lower_bound, &gradient, 1.f, (real_point3d *)&l->glow);
#define STILL(c) (t->c##_source == _object_function_reference_none && (t->c##_function == _periodic_function_one || t->c##_scale == 0.f))
	l->still = STILL(u) && STILL(v) && STILL(r);
#undef STILL
	if (l->still)
	{
		real_vector4d u, v;

		port_texture_animation_evaluate(t, NULL, 1.f, 1.f, &u, &v);
		l->cosine = u.i; l->sine = v.i; l->u = u.l; l->v = v.l;
	}
}

__attribute__((noinline)) struct part_look const *part_look_find(struct shader const *shader)
{
	static struct part_look other; unsigned long k = PART_LOOK_HEAD(shader); int i;

#if PORT_OFFCHECK	/* the frozen game cannot give memory */
	{ static struct part_look looks[PART_LOOKS] __attribute__((aligned(32))); part_looks = looks; }
#endif
	if (!part_looks && !(part_looks = MmAllocateContiguousMemoryEx(sizeof(struct part_look)*PART_LOOKS, 0, 0x3ffb000, 0x1000, 4))) { part_look_make(&other, shader); return &other; }
	if (part_look_tags!=port_tags_changed || part_look_count>=PART_LOOKS - 1)
	{
		memset(part_look_heads, 0, sizeof part_look_heads);
		part_looks[0].shader = NULL;
		part_look_count = 0; part_look_tags = port_tags_changed;
	}
	/* another shader had this head: look through them all (rare), and give it to this one */
	for (i = 1; i<=part_look_count; i++) if (part_looks[i].shader==shader) break;
	if (i>part_look_count) { part_look_make(&part_looks[i], shader); part_look_count = i; }
	part_look_heads[k] = i;
	return &part_looks[i];
}
