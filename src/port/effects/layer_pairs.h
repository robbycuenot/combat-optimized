/* The dust of a grenade begins as fire and ends as smoke: for a while the game draws every puff twice, the picture of one state added and that of the next blended over it, both on
   the same square. Where the corners of both agree they are drawn in one pass with two pictures, which costs the chip about as much as one of them:
       fire added, smoke over it:  (screen + fire) * (1 - a) + smoke * a  =  screen * (1 - a) + fire * (1 - a) + smoke * a
   Not exact: the sum of screen and fire is not cut off at white before the smoke comes, and the screen is rounded once instead of twice.
   Option layer_pairs. render_sprite.c finds the pairs (PAIR_BUILD), rasterizer_xbox_transparent_geometry.c draws them (PAIR_DRAW). */
#ifndef LAYER_PAIRS_H
#define LAYER_PAIRS_H
enum { PAIRS = 128, PAIR_BUFFERS = 1024 };
struct layer_pair { struct bitmap_data const *fire; unsigned long tint; real across, along, u, v; };	/* the picture that is added, its color and strength (alpha), and where in it a corner of the other lies */
extern struct layer_pair layer_pairs[PAIRS]; extern int layer_pair_count; extern unsigned char layer_pair_of[PAIR_BUFFERS];	/* of each vertex buffer, 0: none, else the number of its pair + 1 */
extern volatile int layer_pair_said[8];		/* pairs built, not: other blending or flags, corners differ, invisible or not loaded, no room; drawn the long way, the short way */
#endif
#ifdef PAIR_BUILD
struct layer_pair layer_pairs[PAIRS]; int layer_pair_count; unsigned char layer_pair_of[PAIR_BUFFERS]; __attribute__((used)) volatile int layer_pair_said[8];
static struct pair_plan { struct layer_pair pair; real_rectangle2d box; } pair_plans[2], *pair_waiting;		/* waiting: what the next call of build_sprite takes along */
/* one view of a puff: can its two pictures be drawn as one? */
static boolean layer_pair_view(struct pair_plan *to, long const tag[2], short const sequence[2], short const sprite[2], real_argb_color const *color, real_argb_color const *lit, real fire_weight, real smoke_weight)
{
	struct bitmap_group_sprite *s[2]; struct bitmap_data *b[2]; int i; real ratio, fire_u, fire_v, smoke_u, smoke_v, x0, x1, y0, y1, w, color_alpha; byte alpha;
	for (i = 0; i < 2; i++)
	{
		struct bitmap_group *const g = bitmap_group_get(tag[i]); struct bitmap_group_sequence *q;
		if (sequence[i] < 0 || sequence[i] >= g->sequences.count) return FALSE;
		q = TAG_BLOCK_GET_ELEMENT(&g->sequences, sequence[i], struct bitmap_group_sequence);
		if (q->first_bitmap_index == NONE || sprite[i] < 0 || sprite[i] >= q->sprites.count) return FALSE;
		s[i] = TAG_BLOCK_GET_ELEMENT(&q->sprites, sprite[i], struct bitmap_group_sprite); b[i] = TAG_BLOCK_GET_ELEMENT(&g->bitmaps, s[i]->bitmap_index, struct bitmap_data);
	}
	/* a point of either picture is as large in the world, and both turn around their middles: from a place in the one follows the place in the other, whatever their sizes. The square has to hold both; one that
	   ends more than two points before the other would show what lies beside it in its bitmap */
	w = b[1]->width; ratio = w / b[0]->width;
	fire_u = s[0]->bounds.x0 + s[0]->registration_point.x; fire_v = s[0]->bounds.y0 + s[0]->registration_point.y; smoke_u = s[1]->bounds.x0 + s[1]->registration_point.x; smoke_v = s[1]->bounds.y0 + s[1]->registration_point.y;
	to->pair.across = to->pair.along = ratio; to->pair.u = fire_u - smoke_u * ratio; to->pair.v = fire_v - smoke_v * ratio;
	x0 = (s[0]->bounds.x0 - to->pair.u) / ratio; x1 = (s[0]->bounds.x1 - to->pair.u) / ratio; y0 = (s[0]->bounds.y0 - to->pair.v) / ratio; y1 = (s[0]->bounds.y1 - to->pair.v) / ratio;
	if (fabsf(x0 - s[1]->bounds.x0) * w > 2.1f || fabsf(x1 - s[1]->bounds.x1) * w > 2.1f || fabsf(y0 - s[1]->bounds.y0) * w > 2.1f || fabsf(y1 - s[1]->bounds.y1) * w > 2.1f) { layer_pair_said[2]++; return FALSE; }
	to->box.x0 = MIN(x0, s[1]->bounds.x0); to->box.x1 = MAX(x1, s[1]->bounds.x1); to->box.y0 = MIN(y0, s[1]->bounds.y0); to->box.y1 = MAX(y1, s[1]->bounds.y1);
	port_color(lit, &color_alpha); to->pair.tint = port_color(color, &w); alpha = (byte)(fire_weight * UNSIGNED_CHAR_MAX);
	if (!alpha || !(byte)(color_alpha * smoke_weight) || !_texture_cache_bitmap_get_hardware_format(b[0], FALSE, TRUE) || !_texture_cache_bitmap_get_hardware_format(b[1], FALSE, TRUE)) { layer_pair_said[3]++; return FALSE; }
	to->pair.tint = to->pair.tint & 0x00ffffff | (unsigned long)alpha << 24; to->pair.fire = b[0];
	return TRUE;
}
/* a puff that changes from one state into the next, both pictures of it; FALSE: nothing has been built. Bits of the option: 1 puffs that show one view, 2 also those that fade between two (build_sprite_rotational).
   There the game adds the fire of both views and then blends the smoke of both; here each view is drawn with its own fire, so that of the second is not thinned by the smoke of the first. */
boolean layer_pair_puff(struct shader_effect const *fire, long fire_bitmaps, short fire_sequence, struct shader_effect const *smoke, long smoke_bitmaps, short smoke_sequence, short sprite, short mode, boolean rotational, boolean sideways,
	real_point3d const *origin, real_vector3d const *axis, real rotation, real scale, real_argb_color const *color, real_argb_color const *lit, real fire_weight, real smoke_weight)
{
	long const tag[2] = { fire_bitmaps, smoke_bitmaps }; struct { short sequence[2], sprite[2]; real rotation, weight; unsigned long flags; } view[2]; int views = 0, i, k; real_point3d at = *origin;
	if (fire->effect.framebuffer_blend_function != _shader_framebuffer_blend_function_add || smoke->effect.framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_blend ||
		fire->effect.secondary_map.index != NONE || smoke->effect.secondary_map.index != NONE || ((fire->effect.flags | smoke->effect.flags) & FLAG(_shader_effect_uses_nonlinear_tint_bit)) ||
		fire->effect.framebuffer_fade_mode != _shader_framebuffer_fade_mode_none || smoke->effect.framebuffer_fade_mode != _shader_framebuffer_fade_mode_none || fire->effect.primary_map_flags != smoke->effect.primary_map_flags) { layer_pair_said[1]++; return FALSE; }
	if (!rotational)
	{
		view[0].sequence[0] = fire_sequence; view[0].sequence[1] = smoke_sequence; view[0].sprite[0] = view[0].sprite[1] = sprite; view[0].rotation = rotation; view[0].weight = 1.f; view[0].flags = FLAG(_build_sprite_viewer_space_bit); views = 1;
	}
	else
	{
		real const pitch = angle_between_vectors3d((real_vector3d const *)origin, axis) - _pi2, blend = PIN(pitch * pitch * (1.f / (_pi2 * _pi2)), 0.f, 1.f);
		mode = _build_sprite_normal;
		for (k = 1; k >= 0; k--)
		{
			real const weight = k ? blend : 1.f - blend;
			if (!(weight > MINIMUM_ROTATIONAL_SPRITE_BLEND)) continue;
			view[views].weight = weight; view[views].flags = FLAG(_build_sprite_viewer_space_bit); view[views].rotation = k ? sideways ? 0.f : rotation : arctangent(axis->j, axis->i);
			if (k && !sideways && pitch < 0.f) SET_FLAG(view[views].flags, _build_sprite_u_mirror_bit, TRUE);
			for (i = 0; i < 2; i++)
			{
				struct bitmap_group *const g = bitmap_group_get(tag[i]); short const q = (i ? smoke_sequence : fire_sequence) + k; short count;
				if (q < 0 || q >= g->sequences.count) return FALSE;
				count = TAG_BLOCK_GET_ELEMENT(&g->sequences, q, struct bitmap_group_sequence)->sprites.count;
				view[views].sequence[i] = q;
				view[views].sprite[i] = k && !sideways ? sprite : k && pitch < 0.f ? count - sprite : (short)((k ? sprite : 0) + fmod(count * one_over_full_circle * rotation + 0.5f, count));
			}
			views++;
		}
	}
	if (views == 2 && !(port_opt[O_layer_pairs] & 2)) { layer_pair_said[7]++; return FALSE; }
	if (!views || layer_pair_count + views > PAIRS) { layer_pair_said[4]++; return FALSE; }
	for (k = 0; k < views; k++) if (!layer_pair_view(&pair_plans[k], tag, view[k].sequence, view[k].sprite, color, lit, fire_weight * view[k].weight, smoke_weight * view[k].weight)) return FALSE;
	at.z += 0.001f;		/* as the game does for the second state */
	for (k = 0; k < views; k++)
	{
		struct build_sprite_data data;
		build_sprites_begin(&data, 2, smoke_bitmaps, smoke, 0);
		pair_waiting = &pair_plans[k];
		build_sprite(&data, mode, view[k].sequence[1], view[k].sprite[1], &at, axis, view[k].rotation, scale, lit, smoke_weight * view[k].weight, view[k].flags);
		pair_waiting = 0;
		build_sprites_end(&data);
		layer_pair_said[0]++;
	}
	return TRUE;
}
static __inline void layer_pair_put(long buffer)
{
	if ((unsigned long)buffer < PAIR_BUFFERS) { layer_pairs[layer_pair_count] = pair_waiting->pair; layer_pair_of[buffer] = ++layer_pair_count; }
}
#endif
#ifdef PAIR_DRAW
static struct { int valid, drawing; unsigned long flags, map; short vertex_type; } pair_last;		/* the chip has everything for a pair like this one; whatever else is drawn forgets it */
static __inline struct layer_pair const *layer_pair_get(struct transparent_geometry_group const *g)
{
	return port_opt[O_layer_pairs] && layer_pair_count && !g->vertex_buffers && (unsigned long)g->dynamic_vertex_buffer_index < PAIR_BUFFERS && layer_pair_of[g->dynamic_vertex_buffer_index] ? &layer_pairs[layer_pair_of[g->dynamic_vertex_buffer_index] - 1] : 0;
}
static void layer_pair_place(struct layer_pair const *p)
{
	real const c[2][4] = { { p->across, 0.f, 0.f, p->u }, { 0.f, p->along, 0.f, p->v } };
	rasterizer_set_texture_bitmap_data(1, p->fire);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET + 2, c, 2);
}
/* everything is set for the smoke alone: what is different for both. fog: the corners' alpha thins with it */
static void layer_pair_states(struct transparent_geometry_group const *g, struct layer_pair const *p, short vertex_type, boolean fog)
{
	unsigned long const f = ((struct shader_effect const *)g->shader)->effect.primary_map_flags, filter = TEST_FLAG(f, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR;
	SetTextureStageStateSmart(1, D3DTSS_ADDRESSU, TEST_FLAG(f, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
	SetTextureStageStateSmart(1, D3DTSS_ADDRESSV, TEST_FLAG(f, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
	SetTextureStageStateSmart(1, D3DTSS_MAGFILTER, filter); SetTextureStageStateSmart(1, D3DTSS_MINFILTER, filter); SetTextureStageStateSmart(1, D3DTSS_MIPFILTER, filter);
	SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_set_framebuffer_blend_function(_shader_framebuffer_blend_function_alpha_multiply_add);
	rasterizer_set_vertex_shader_permutation(_vertex_shader_effect, vertex_type, 1);
	layer_pair_place(p);
	port_clear_pixel_shader();
	pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.PSConstant0[0] = p->tint;
	/* r0: smoke, r1: fire; their alphas: strength * fog. Then the smoke's own opacity, and the fire thinned */
#define PAIR_BOTH(a, b) PS_COMBINEROUTPUTS(a, b, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM)
	pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V1, PS_REGISTER_T1, PS_REGISTER_C0); pixel_shader.PSRGBOutputs[0] = PAIR_BOTH(PS_REGISTER_R0, PS_REGISTER_R1);
	pixel_shader.PSAlphaInputs[0] = fog ? PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA) :
		PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
	pixel_shader.PSAlphaOutputs[0] = PAIR_BOTH(PS_REGISTER_R0, PS_REGISTER_R1);
	pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO); pixel_shader.PSRGBOutputs[1] = PAIR_BOTH(PS_REGISTER_R1, PS_REGISTER_DISCARD);
	pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO); pixel_shader.PSAlphaOutputs[1] = PAIR_BOTH(PS_REGISTER_R0, PS_REGISTER_DISCARD);
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	pair_last.valid = 1; pair_last.drawing = cloud_drawing; pair_last.flags = g->geometry_flags; pair_last.map = f; pair_last.vertex_type = vertex_type;
	layer_pair_said[5]++;
}
/* a pair right after a pair */
static boolean layer_pair_again(struct transparent_geometry_group const *g, struct layer_pair const *p)
{
	struct shader_effect const *e = (struct shader_effect const *)g->shader;
	if (!pair_last.valid || (!cloud_drawing && effect_run_valid != 2) || !e || g->shader->base.type != _shader_type_effect || pair_last.drawing != cloud_drawing || pair_last.flags != g->geometry_flags || pair_last.map != e->effect.primary_map_flags || !g->lightmap || g->triangle_buffer ||
		g->prev_group_presorted_index != NONE || g->next_group_presorted_index != NONE || g->active_camouflage_transparent_source_object_index || rasterizer_transparent_geometry_get_primary_vertex_type(g) != pair_last.vertex_type) return FALSE;
	rasterizer_set_texture_bitmap_data(0, g->lightmap);
	layer_pair_place(p);
	if (pixel_shader.PSConstant0[0] != p->tint) { pixel_shader.PSConstant0[0] = p->tint; D3DDevice_SetRenderStateNotInline(D3DRS_PSCONSTANT0_0, p->tint); }
	port_effects_seen[0] += g->triangle_count;
	rasterizer_transparent_geometry_group_draw__internal(g, FALSE);
	local_last_source_object_index = g->source_object_index; layer_pair_said[6]++;
	return TRUE;
}
#endif
