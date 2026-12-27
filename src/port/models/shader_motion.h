/* shared by the drawing of models (rasterizer_xbox_models.c) and of their shadows (rasterizer_xbox_shadows.c) */
#pragma once
/* shader_texture_animation_evaluate (shaders.c) without working out what is multiplied by nothing, or the same angle again: most models' textures stand still. The same steps, so the same bits */
static inline real port_animation_value(struct render_animation const *animation, short source, short function, real period, real phase, real scale, real time)
{
	real value = source == _object_function_reference_none ? 1.0f : animation->values[source - 1];

	/* the function is never negative, so 1 in its place leaves a zero its sign too */
	value *= (function == _periodic_function_one || scale == 0.0f ? 1.0f : periodic_function_evaluate(function, (time + phase) / (period == 0.0f ? 1.0f : period))) * scale;
	return value;
}

static inline void port_texture_animation_evaluate(struct shader_texture_animation const *t, struct render_animation const *animation, real u_scale, real v_scale, real_vector4d *u, real_vector4d *v)
{
	real const time = global_frame_parameters.game_time_sec;
	real u_value, v_value, r_value, cosine_angle = 1.0f, sine_angle = 0.0f;

	r_value = port_animation_value(animation, t->r_source, t->r_function, t->r_period, t->r_phase, t->r_scale, time);
	if (r_value != 0.0f)
	{	/* nearly always the same angle again */
		static real last_value = 0.0f, last_cosine = 1.0f, last_sine = 0.0f;

		if (r_value != last_value)
		{
			last_cosine = cosine(r_value * (_pi / 180.f));
			last_sine = sine(r_value * (_pi / 180.f));
			last_value = r_value;
		}
		cosine_angle = last_cosine;
		sine_angle = last_sine;
	}
	u_value = 0.f - t->r_center.x + port_animation_value(animation, t->u_source, t->u_function, t->u_period, t->u_phase, t->u_scale, time);
	v_value = 0.f - t->r_center.y + port_animation_value(animation, t->v_source, t->v_function, t->v_period, t->v_phase, t->v_scale, time);
	u->k = 0.0f;
	u->i = cosine_angle * u_scale;
	u->j = -(v_scale * sine_angle);
	u->l = cosine_angle * u_value - sine_angle * v_value + t->r_center.x;
	v->k = 0.0f;
	v->i = u_scale * sine_angle;
	v->j = cosine_angle * v_scale;
	v->l = cosine_angle * v_value + sine_angle * u_value + t->r_center.y;
}

static inline int port_differ(void const *a, void const *b, int words)
{
	unsigned long const *p = a, *q = b;

	while (*p++ == *q++) if (!--words) return FALSE;
	return TRUE;
}
