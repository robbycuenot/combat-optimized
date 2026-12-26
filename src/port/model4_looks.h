/* the making of model4_look.h's records; included once, by rasterizer_xbox_models.c */
#pragma once
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
struct model4_look *model4_looks;
unsigned char model4_look_heads[MODEL4_LOOK_HEADS];
int model4_look_tags = -1;
static int model4_look_count;

static void model4_look_make(struct model4_look *l, struct shader const *shader)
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

__attribute__((noinline)) struct model4_look const *model4_look_find(struct shader const *shader)
{
	static struct model4_look other; unsigned long k = MODEL4_LOOK_HEAD(shader); int i;

#if PORT_OFFCHECK	/* the frozen game cannot give memory */
	{ static struct model4_look looks[MODEL4_LOOKS] __attribute__((aligned(32))); model4_looks = looks; }
#endif
	if (!model4_looks && !(model4_looks = MmAllocateContiguousMemoryEx(sizeof(struct model4_look)*MODEL4_LOOKS, 0, 0x3ffb000, 0x1000, 4))) { model4_look_make(&other, shader); return &other; }
	if (model4_look_tags!=port_tags_changed || model4_look_count>=MODEL4_LOOKS - 1)
	{
		memset(model4_look_heads, 0, sizeof model4_look_heads);
		model4_looks[0].shader = NULL;
		model4_look_count = 0; model4_look_tags = port_tags_changed;
	}
	/* another shader had this head: look through them all (rare), and give it to this one */
	for (i = 1; i<=model4_look_count; i++) if (model4_looks[i].shader==shader) break;
	if (i>model4_look_count) { model4_look_make(&model4_looks[i], shader); model4_look_count = i; }
	model4_look_heads[k] = i;
	return &model4_looks[i];
}
