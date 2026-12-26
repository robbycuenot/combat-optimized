/* port_texture_animation_evaluate for a shader's record */
#pragma once
static inline void model4_texture_evaluate(struct model4_look const *look, struct render_animation const *animation, real u_scale, real v_scale, real_vector4d *u, real_vector4d *v)
{
	if (look->still)
	{
		u->i = look->cosine * u_scale; u->j = -(v_scale * look->sine); u->k = 0.0f; u->l = look->u;
		v->i = u_scale * look->sine; v->j = look->cosine * v_scale; v->k = 0.0f; v->l = look->v;
	}
	else port_texture_animation_evaluate(&((struct shader_model const *)look->shader)->model.animation, animation, u_scale, v_scale, u, v);
}
