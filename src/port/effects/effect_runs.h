/* effect_runs, bit 1: in a fight about a hundred see-through groups per picture are small effects (sparks, blood, dust: effect shaders with one map), one after the other, and nearly all
   of what is set for one of them is what the one before has just set. Such a group that directly follows another one is drawn from here: only its picture, how that repeats and
   how it is blended are looked at. What is not sent again is what the chip already has; nothing else may draw in between (every other way of drawing a group forgets it).
   Included by rasterizer_xbox_transparent_geometry.c; called by the loop in rasterizer_transparent_geometry.c. */
#include "port/effects/effect_run_options.h"
#include "port/effects/black_dots.h"
int effect_run_loop;		/* 1: inside of that loop */
int effect_run_valid;		/* 1: effect_run_last is what the chip has now, 2: pair_last (layer_pairs.h) */
static struct { unsigned long flags; short effect_type, vertex_type, blend; word tint, map_flags; short fog_stage /* NONE: no fog */; } effect_run_last;

static __inline boolean effect_run_plain(struct transparent_geometry_group const *g, struct shader_effect const *e)
{
	return e->effect.secondary_map.index == NONE && !(g->geometry_flags & (FLAG(_rasterizer_geometry_first_person_bit) | FLAG(_rasterizer_geometry_no_zbuffer_bit))) &&
		g->effect.type != _render_model_effect_type_transparent_zbuffered && g->effect.type != _render_model_effect_type_active_camouflage &&
		!g->active_camouflage_transparent_source_object_index && !g->node_matrices && !g->lighting && !port_block;
}
/* a group with an effect shader has just been drawn in the long way */
static void effect_run_keep(struct transparent_geometry_group const *g, struct shader_effect const *e, short vertex_type, short stages)
{
	if (!effect_run_loop || !effect_run_plain(g, e)) return;
	effect_run_last.flags = g->geometry_flags; effect_run_last.effect_type = g->effect.type; effect_run_last.vertex_type = vertex_type; effect_run_last.blend = e->effect.framebuffer_blend_function;
	effect_run_last.tint = e->effect.flags & FLAG(_shader_effect_uses_nonlinear_tint_bit); effect_run_last.map_flags = e->effect.primary_map_flags;
	effect_run_last.fog_stage = rasterizer_debug_options.draw_environment_fog && !TEST_FLAG(g->geometry_flags, _rasterizer_geometry_no_fog_bit) ? stages - 1 : NONE;
	effect_run_valid = 1;
}
/* the last stage of the pixel program, which thins an effect by the fog, for each way of blending: alpha in, out, color in, out. As in the long way */
#define EFFECT_RUN_OUT PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM)
#define EFFECT_RUN_ALPHA PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO), EFFECT_RUN_OUT
static unsigned long const effect_run_fog[8][4] =
{
	[_shader_framebuffer_blend_function_alpha_blend] = { EFFECT_RUN_ALPHA, 0, 0 },
	[_shader_framebuffer_blend_function_multiply] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_min] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_double_multiply] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_add] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_reverse_subtract] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_max] = { 0, 0, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO), EFFECT_RUN_OUT },
	[_shader_framebuffer_blend_function_alpha_multiply_add] = { EFFECT_RUN_ALPHA, PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO), EFFECT_RUN_OUT },
};
static void effect_run_blend(short blend)
{
	if (port_opt[O_effect_alpha_cut] && blend == _shader_framebuffer_blend_function_alpha_blend)
	{
		SetRenderStateSmart(D3DRS_ALPHAREF, port_level ? 5 : port_opt[O_effect_alpha_cut] - 1);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TRUE);
	}
	else if (black_dots(blend, effect_run_last.fog_stage != NONE))
	{
		SetRenderStateSmart(D3DRS_ALPHAREF, 0);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TRUE);
	}
	else SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_set_framebuffer_blend_function(blend);
	if (effect_run_last.fog_stage != NONE)
	{
		short const s = effect_run_last.fog_stage; unsigned long const *f = effect_run_fog[blend];
#define EFFECT_RUN_TELL(mine, state, v) if (mine[s] != (v)) { mine[s] = (v); D3DDevice_SetRenderStateNotInline(state + s, v); }
		EFFECT_RUN_TELL(pixel_shader.PSAlphaInputs, D3DRS_PSALPHAINPUTS0, f[0]) EFFECT_RUN_TELL(pixel_shader.PSAlphaOutputs, D3DRS_PSALPHAOUTPUTS0, f[1])
		if (port_opt[O_black_dots])
		{
			boolean const black = black_dots(blend, TRUE); unsigned long const in = black ? BLACK_DOTS_IN : f[2], out = black ? BLACK_DOTS_OUT : f[3], alpha = black ? BLACK_DOTS_ALPHA : BLACK_DOTS_PLAIN;
			EFFECT_RUN_TELL(pixel_shader.PSRGBInputs, D3DRS_PSRGBINPUTS0, in) EFFECT_RUN_TELL(pixel_shader.PSRGBOutputs, D3DRS_PSRGBOUTPUTS0, out)
			if (pixel_shader.PSFinalCombinerInputsEFG != alpha) { pixel_shader.PSFinalCombinerInputsEFG = alpha; D3DDevice_SetRenderStateNotInline(D3DRS_PSFINALCOMBINERINPUTSEFG, alpha); }
		}
		else
		{
			EFFECT_RUN_TELL(pixel_shader.PSRGBInputs, D3DRS_PSRGBINPUTS0, f[2]) EFFECT_RUN_TELL(pixel_shader.PSRGBOutputs, D3DRS_PSRGBOUTPUTS0, f[3])
		}
	}
	effect_run_last.blend = blend;
}
/* draws the group if it follows one of the same kind; 0: the long way has to */
boolean effect_run_again(struct transparent_geometry_group const *g)
{
	struct shader_effect const *e = (struct shader_effect const *)g->shader; struct layer_pair const *const pair = layer_pair_get(g);
	if (pair) return layer_pair_again(g, pair);
	if (effect_run_valid != 1 || !e || g->shader->base.type != _shader_type_effect || g->geometry_flags != effect_run_last.flags || g->effect.type != effect_run_last.effect_type || g->triangle_buffer ||
		g->prev_group_presorted_index != NONE || g->next_group_presorted_index != NONE || !effect_run_plain(g, e) || !g->lightmap || (!g->vertex_buffers && g->dynamic_vertex_buffer_index == NONE) ||
		(e->effect.flags & FLAG(_shader_effect_uses_nonlinear_tint_bit)) != effect_run_last.tint || (effect_run_last.tint && port_opt[O_short_tint] && e->effect.framebuffer_blend_function != effect_run_last.blend) /* its last stage is another one */ || (unsigned short)e->effect.framebuffer_blend_function > 7 ||
		rasterizer_transparent_geometry_get_primary_vertex_type(g) != effect_run_last.vertex_type) return FALSE;
	rasterizer_set_texture_bitmap_data(0, g->lightmap);
	if (e->effect.primary_map_flags != effect_run_last.map_flags)
	{
		unsigned long const f = e->effect.primary_map_flags, filter = TEST_FLAG(f, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR;
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, TEST_FLAG(f, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, TEST_FLAG(f, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, filter); SetTextureStageStateSmart(0, D3DTSS_MINFILTER, filter); SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, filter);
		effect_run_last.map_flags = f;
	}
	if (e->effect.framebuffer_blend_function != effect_run_last.blend) effect_run_blend(e->effect.framebuffer_blend_function);
	port_effects_seen[e->effect.framebuffer_blend_function & 7] += g->triangle_count;
	rasterizer_transparent_geometry_group_draw__internal(g, FALSE);
	local_last_source_object_index = g->source_object_index;
	return TRUE;
}
