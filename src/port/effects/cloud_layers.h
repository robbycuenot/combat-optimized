/* Clouds of dust, smoke and fire are a few small pictures drawn very large, many on top of each other: a grenade in front of the player covers the screen some twenty times. Drawn that
   large they hold no detail finer than several pixels. A run of such effects is therefore gathered in a small picture (the game's own 320 x 240 one, which only mirrors and camouflage
   use) and laid over the scene once. Every layer is gathered in the form colour * opacity, opacity; with ONE, INVSRCALPHA that adds up to the same as drawing each of them on the scene.
   No depth is compared: only squares of the screen count where smoke_depth.h has found that the scene lies behind all of the run. In the others every group is drawn as smoke_depth.h
   would: with windows of its own, the depth replaced only where that group needs it, nothing where it is hidden.
   What it costs: a fixed time per run (the change of target and back), the laying, and the layers once more in the small picture. A run is gathered only where that is clearly less.
   Option cloud_layers: how many pixels of the screen a point of the effect's picture has to cover at least (0: off). Included by rasterizer_xbox_transparent_geometry.c */
enum { CLOUD_W = 320, CLOUD_H = 240, CLOUD_HALF = 4 /* pixels per point from which on a quarter of the small picture is enough */, CLOUD_RUN = 64, CLOUD_ROWS = 768,
	/* chip time in nanoseconds, from the console (854 x 480, squares of 32 x 32): a square of one layer on the scene (.35 to 1.1 ms for all 405, a careful .53), laying one, a run. MORE: a run that is not gathered yet has to save so much more */
	CLOUD_LAYER_NS = 1300, CLOUD_LAY_NS = 2200, CLOUD_RUN_NS = 1200000, CLOUD_MORE_NS = 400000 };
#ifdef PORT_PLAYER
#define CLOUD_LEAST port_opt[O_cloud_layers]
#define CLOUD_SKIP 0
#else		/* hundreds: parts left out, to see what each costs (1: into the small picture, 2: laying it over, 4: the other squares, 8: clearing it), 16: never only a quarter of it, 32: count cloud_rest (.4 ms), 64: gather whatever it costs, 128: a quarter from 6 pixels per point on, 256: always, 512: no look for fire under smoke */
#define CLOUD_LEAST (port_opt[O_cloud_layers] % 100)
#define CLOUD_SKIP (port_opt[O_cloud_layers] / 100)
#endif
#define CLOUD_FIRE (!(CLOUD_SKIP & 512))
int cloud_drawing;		/* 1: into the small picture, 2: in two parts, smoke_rect[0] with the depth replaced and [1] plainly, 3: plainly in the windows that are set */
int cloud_secondary_used = -1;		/* the picture in which something else has used the small one */
__attribute__((used)) volatile int cloud_said[12];		/* runs gathered, groups in them, squares laid over, squares drawn as ever; from 4 on: why not (CLOUD_NO) */
#define CLOUD_NO(n) (cloud_said[4 + (n)]++, 0)
#ifndef PORT_PLAYER
__attribute__((used)) volatile int cloud_rest[2][2][3];
#endif
static int cloud_w, cloud_h;		/* what is used of it now */
static int cloud_next, cloud_last, cloud_picture;		/* groups before this one have been looked at; the one asked for last */

#ifndef PORT_PLAYER		/* for a tool: every group of the picture, and why it was not gathered */
__attribute__((used)) volatile struct { void const *shader; short triangles, why, squares, least, run, blend; } cloud_list[200]; __attribute__((used)) volatile int cloud_list_count;
#define CLOUD_WHY(n) (cloud_why = (n), 0)
static int cloud_why;
#else
#define CLOUD_WHY(n) 0
#endif
static int cloud_fits(struct transparent_geometry_group const *g)
{
	struct shader_effect const *e = (struct shader_effect const *)g->shader; struct smoke_run const *run; int blend;
	if (!e || g->shader->base.type != _shader_type_effect || g->triangle_buffer || g->vertex_buffers || g->dynamic_triangle_buffer_index != -4 || (unsigned long)g->dynamic_vertex_buffer_index >= SMOKE_BUFFERS) return CLOUD_WHY(1);
	if (g->geometry_flags & (FLAG(_rasterizer_geometry_first_person_bit) | FLAG(_rasterizer_geometry_no_zbuffer_bit) | FLAG(_rasterizer_geometry_sky_bit))) return CLOUD_WHY(2);
	if (g->effect.type == _render_model_effect_type_transparent_zbuffered || g->effect.type == _render_model_effect_type_active_camouflage || g->active_camouflage_transparent_source_object_index || g->node_matrices || g->lighting ||
		g->prev_group_presorted_index != NONE || g->next_group_presorted_index != NONE || !g->lightmap || !rasterizer_transparent_geometry_get_group_pending_status(g)) return CLOUD_WHY(3);
	blend = e->effect.framebuffer_blend_function;
	if (blend != _shader_framebuffer_blend_function_alpha_blend && blend != _shader_framebuffer_blend_function_add && blend != _shader_framebuffer_blend_function_alpha_multiply_add) return CLOUD_WHY(4);
	run = &smoke_runs[g->dynamic_vertex_buffer_index];
	if (run->count <= 0 || run->count * 2 != g->triangle_count || run->last >= smoke_count) return CLOUD_WHY(5);
	return 1;
}
/* A group with too many sharp sprites ends a run, unless what the run has so far bears them: their squares are drawn as ever. Else one such spark in the middle of an explosion made
   two runs of it that were both too small. Option sharp_in_clouds: at most so many hundredths of a run */
static int cloud_bears(struct transparent_geometry_group const *g, int squares, int small)
{
	struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index];
	return run->small <= 24 || run->small * 4 <= run->squares || (port_opt[O_sharp_in_clouds] && (small + run->small) * 100 <= squares * port_opt[O_sharp_in_clouds]) || CLOUD_WHY(6);
}
/* the last word on how a layer is written into the small picture; called when all else is set */
static void cloud_states(int blend)
{
	if (blend == _shader_framebuffer_blend_function_alpha_blend) pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	else if (blend == _shader_framebuffer_blend_function_add) pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	rasterizer_set_framebuffer_blend_function(_shader_framebuffer_blend_function_alpha_multiply_add);
	SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
	SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
}
static void cloud_lay(long const (*r)[4], int count)		/* the small picture over these rectangles of the screen (both ends included) */
{
	real const constants[VSH_CONSTANTS__SCREENPROJ_COUNT][4] = { { 2.f / PORT_OUT_W, 0.f, 0.f, -1.f }, { 0.f, -2.f / PORT_OUT_H, 0.f, 1.f }, { 0.f, 0.f, 0.f, .5f }, { 0.f, 0.f, 0.f, 1.f }, { cloud_w / 16.f / PORT_OUT_W, cloud_h / 16.f / PORT_OUT_H, 0.f, 1.f } };
	int const ax = 8 * PORT_OUT_W / cloud_w, ay = 8 * PORT_OUT_H / cloud_h; int k;		/* half a point of the small picture: both ways of counting begin with the middle of the first */

	extern int port_secondary_part;
	port_secondary_part = cloud_w < CLOUD_W ? (cloud_h - 1) << 12 | (cloud_w - 1) : 0;		/* so that it ends where the used part does */
	rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);
	port_secondary_part = 0;
	SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP); SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR); SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR); SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
	SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE); SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE); SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE); SetRenderStateSmart(D3DRS_ZENABLE, FALSE); SetRenderStateSmart(D3DRS_ZBIAS, 0);
	SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_set_framebuffer_blend_function(_shader_framebuffer_blend_function_alpha_multiply_add);
	rasterizer_set_vertex_shader_permutation(_vertex_shader_screen, _rasterizer_vertex_type_dynamic_screen, _screen_vertex_shader_permutation_screen);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, constants, VSH_CONSTANTS__SCREENPROJ_COUNT);
	port_clear_pixel_shader();
	pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	rasterizer_set_pixel_shader(&pixel_shader);
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (k = 0; k < count; k++)
	{
		int const x0 = r[k][0], y0 = r[k][1], x1 = r[k][2] + 1, y1 = r[k][3] + 1;
#define CLOUD_CORNER(x, y) IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_SPECULAR, (x) * 16 + ax, (y) * 16 + ay); IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, x, y);
		CLOUD_CORNER(x0, y0) CLOUD_CORNER(x1, y0) CLOUD_CORNER(x1, y1) CLOUD_CORNER(x0, y1)
	}
	IDirect3DDevice8_End(global_d3d_device);
}
/* rectangles that cover all squares of `own` and none of `other`; 0: too many */
static int cloud_rects(int kind, unsigned long const *own, unsigned long const *other, int y0, int y1)
{
	unsigned long left[SMOKE_H]; int x, y, i;
	for (y = y0; y <= y1; y++) left[y] = own[y];
	smoke_rects[kind] = 0;
	for (y = y0; y <= y1; y++) while (left[y])
	{
		unsigned long bits, end; int d = y;
		x = __builtin_ctzl(left[y]); end = ~(left[y] >> x); i = end ? MIN(__builtin_ctzl(end), 32 - x) : 32;
		bits = (i == 32 ? 0xffffffff : (1ul << i) - 1) << x; left[y] &= ~bits;
		while (d < y1 && !((other[d + 1] | (own[d + 1] & ~left[d + 1])) & bits)) left[++d] &= ~bits;
		if (smoke_rects[kind] == SMOKE_RECTS) return 0;
		smoke_add(kind, x, y, x + i - 1, d);
	}
	return 1;
}
/* bits that are set */
static __inline int cloud_bits(unsigned long v)
{
	v -= v >> 1 & 0x55555555; v = (v & 0x33333333) + (v >> 2 & 0x33333333);
	return (int)(((v + (v >> 4)) & 0x0f0f0f0f) * 0x01010101 >> 24);
}
/* What each group of the run covers, a bit per square, rows y0 to y1 from `row` on. under: something of it can be seen there, deep: with the depth replaced */
static struct cloud_row { unsigned long under, deep; } cloud_rows[CLOUD_ROWS];
static struct cloud_group { short row; signed char y0, y1; } cloud_groups[CLOUD_RUN];
/* A run's groups are drawn up to twice, and nearly everything that is set for one of them is what the one before has set: all have effect shaders, no bones, no lights (cloud_fits). The first
   of every kind goes the long way; its pixel program is kept, and from then on only the pictures, how they repeat, the blending and that program are looked at. */
enum { CLOUD_KINDS = 6 };
static struct
{
	struct transparent_geometry_group const *group; struct shader_effect const *soft; unsigned long flags; short effect_type, vertex_type, permutation, blend, map, soft_index; int valid;
	int kinds; unsigned long kind[CLOUD_KINDS]; D3DPIXELSHADERDEF program[CLOUD_KINDS];
} cloud_kept;
static void cloud_put(struct transparent_geometry_group const *g)
{
	struct shader_effect const *e = (struct shader_effect const *)g->shader; int const second = e->effect.secondary_map.index != NONE, soft = second && e->effect.secondary_map_anchor == _shader_effect_secondary_map_zsprite, blend = e->effect.framebuffer_blend_function;
	unsigned long const kind = blend | (TEST_FLAG(e->effect.flags, _shader_effect_uses_nonlinear_tint_bit) ? 16 : 0) | (soft ? 32 : 0) | (soft && cloud_drawing == 2 ? 64 : 0) | (cloud_drawing == 1 ? 128 : 0) | (g->geometry_flags & FLAG(_rasterizer_geometry_no_fog_bit) ? 256 : 0);
	int k; struct layer_pair const *const pair = layer_pair_get(g);
	if (pair)		/* leaves its own states behind */
	{
		if (!layer_pair_again(g, pair)) { rasterizer_transparent_geometry_set_group_pending_status(g, TRUE); rasterizer_transparent_geometry_group_draw(g, FALSE); }
		cloud_kept.valid = 0; cloud_kept.soft = 0;
		return;
	}
	for (k = 0; k < cloud_kept.kinds && cloud_kept.kind[k] != kind; k++) ;
#ifndef CLOUD_LONG_WAY		/* for checks: every state is set for every group */
	if (cloud_kept.valid && k < cloud_kept.kinds && g->geometry_flags == cloud_kept.flags && g->effect.type == cloud_kept.effect_type && (!second || (soft && cloud_kept.soft)) &&
		rasterizer_transparent_geometry_get_primary_vertex_type(g) == cloud_kept.vertex_type)
	{
		short const permutation = shader_get_vertex_shader_permutation(g->shader);
		pair_last.valid = 0;
		if (g != cloud_kept.group) rasterizer_set_texture_bitmap_data(0, g->lightmap);
		if (e->effect.primary_map_flags != cloud_kept.map)
		{
			unsigned long const f = e->effect.primary_map_flags, filter = TEST_FLAG(f, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR;
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, TEST_FLAG(f, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, TEST_FLAG(f, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
			SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, filter); SetTextureStageStateSmart(0, D3DTSS_MINFILTER, filter); SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, filter);
			cloud_kept.map = e->effect.primary_map_flags;
		}
		if (soft && (e != cloud_kept.soft || g->shader_permutation_index != cloud_kept.soft_index))
		{
			struct render_camera const *camera = &global_window_parameters.camera; real const near_z = camera->z_near, far_z = camera->z_far, scale = far_z * (rasterizer_globals.use_floating_point_zbuffer ? 1.0e30f : 16777215.f) / (far_z - near_z);
			real const constants[VSH_CONSTANTS__ZSPRITE_COUNT][4] = { { scale, -(scale * near_z), (e->effect.zsprite_radius_scale != 0.f ? e->effect.zsprite_radius_scale : 1.f) * e->effect.secondary_map_radius, near_z + 0.01f },
				{ camera->forward.i, camera->forward.j, camera->forward.k, -dot_product3d(&camera->forward, (real_vector3d const *)&camera->position) } };
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__ZSPRITE_OFFSET, constants, VSH_CONSTANTS__ZSPRITE_COUNT);
			rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_additive, e->effect.secondary_map.index, g->shader_permutation_index);
			cloud_kept.soft = e; cloud_kept.soft_index = g->shader_permutation_index;
		}
		if (blend != cloud_kept.blend)
		{
			if (port_opt[O_effect_alpha_cut] && blend == _shader_framebuffer_blend_function_alpha_blend) { SetRenderStateSmart(D3DRS_ALPHAREF, port_level ? 5 : port_opt[O_effect_alpha_cut] - 1); SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TRUE); }
			else SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			if (cloud_drawing != 1) rasterizer_set_framebuffer_blend_function(blend);
			cloud_kept.blend = blend;
		}
		if (permutation != cloud_kept.permutation) { rasterizer_set_vertex_shader_permutation(_vertex_shader_effect, cloud_kept.vertex_type, permutation); cloud_kept.permutation = permutation; }
		if (cloud_kept.valid != k + 1) { rasterizer_set_pixel_shader(&cloud_kept.program[k]); cloud_kept.valid = k + 1; }
		cloud_kept.group = g; port_effects_seen[blend & 7] += g->triangle_count; local_last_source_object_index = g->source_object_index;
		if (cloud_drawing == 2) { if (soft) smoke_draw(g); else rasterizer_transparent_geometry_group_draw__internal(g, FALSE); }
		else rasterizer_transparent_geometry_group_draw__internal(g, FALSE);
		return;
	}
#endif
	rasterizer_transparent_geometry_set_group_pending_status(g, TRUE);
	rasterizer_transparent_geometry_group_draw(g, FALSE);
	cloud_kept.valid = 0;
	if (second && !soft) { cloud_kept.soft = 0; return; }		/* its second picture moves: other constants and states */
	if (k == cloud_kept.kinds)
	{
		if (k == CLOUD_KINDS) return;
		cloud_kept.kind[k] = kind; cloud_kept.program[k] = pixel_shader; cloud_kept.kinds++;
	}
	if (soft) { cloud_kept.soft = e; cloud_kept.soft_index = g->shader_permutation_index; }
	cloud_kept.group = g; cloud_kept.flags = g->geometry_flags; cloud_kept.effect_type = g->effect.type; cloud_kept.vertex_type = rasterizer_transparent_geometry_get_primary_vertex_type(g); cloud_kept.permutation = shader_get_vertex_shader_permutation(g->shader);
	cloud_kept.blend = blend; cloud_kept.map = e->effect.primary_map_flags; cloud_kept.valid = k + 1;
}
/* another target or other windows: what has been set does not hold any more */
static void cloud_forget(void) { cloud_kept.valid = 0; pair_last.valid = 0; cloud_kept.soft = 0; }
/* On the scene fire that lies over fire ends at full brightness, and smoke over it darkens that. In the small picture nothing is cut off until all of it is laid over the scene: too bright, next to a square that is
   drawn as ever. So squares are left out where smoke lies over fire */
static float cloud_fire[SMOKE_H][SMOKE_W] __attribute__((aligned(16)));
static __attribute__((noinline)) void cloud_fire_look(struct transparent_geometry_group const *g, int fire, int smoke, unsigned long *bad)
{
	struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index]; __m128 const one = _mm_set1_ps(1.f), most = _mm_set1_ps(.5f); int i, x, y;
	for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == g->dynamic_vertex_buffer_index)
	{
		struct smoke_sprite const *s = &smoke_sprites[i]; unsigned long under;
		if (s->x1 < s->x0 || s->y1 < s->y0) continue;
		under = (0xffffffff >> (31 - s->x1)) & (0xffffffff << s->x0);
		for (y = s->y0; y <= s->y1; y++)
		{
			float *f = cloud_fire[y]; unsigned long bright = 0;
			if (smoke) { for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) bright |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(most, _mm_load_ps(f + x * 4))) << x * 4; bad[y] |= bright & under; }
			if (fire) for (x = s->x0; x <= s->x1; x++) f[x] += 1.f;
		}
	}
}
/* how many groups from here on have been drawn; 0: this one has to be drawn as ever */
int cloud_run(struct transparent_geometry_group const *groups, short const *sorted, int from, int count)
{
	/* a bit per square. seen: something of the run is seen there, bad: not all of it lies in front of the scene, or it is too sharp, gather: gathered. layers: how many sprites lie over each other in a square */
	unsigned long seen[SMOKE_H], bad[SMOKE_H], gather[SMOKE_H], other[SMOKE_H], own[SMOKE_H]; static float layers[SMOKE_H + 1][SMOKE_W + 4] __attribute__((aligned(16))); int n, i, k, x, y, y0 = SMOKE_H, y1 = -1, squares = 0, small = 0, rows = 0, some = 0, rest = 0, sum = 0, least = 127, windows, must; float solid = 0.f; __m128 const one = _mm_set1_ps(1.f);
	static int cloud_before;		/* the last picture in which something was gathered */

	if (from <= cloud_last || cloud_picture != rasterizer_globals.frame_index) cloud_next = 0;		/* another window or picture */
	cloud_picture = rasterizer_globals.frame_index;
	cloud_last = from;
#ifndef PORT_PLAYER
	{
		struct transparent_geometry_group const *g = &groups[sorted[from]]; struct smoke_run const *run = (unsigned long)g->dynamic_vertex_buffer_index < SMOKE_BUFFERS ? &smoke_runs[g->dynamic_vertex_buffer_index] : 0;
		if (from < 200) { cloud_why = 0; cloud_list[from].shader = g->shader; cloud_list[from].triangles = g->triangle_count; if (cloud_fits(g)) cloud_bears(g, 0, 0); cloud_list[from].why = cloud_why; cloud_list[from].squares = run ? run->squares : -1; cloud_list[from].least = run ? run->small : -1; cloud_list[from].run = 0; cloud_list[from].blend = g->shader && g->shader->base.type == _shader_type_effect ? ((struct shader_effect const *)g->shader)->effect.framebuffer_blend_function : -1; }
		cloud_list_count = count;
	}
#endif
	if (from < cloud_next) return 0;
	if (!smoke_on || !smoke_count || smoke_ready < 0) return CLOUD_NO(0);
	if (port_block || port_band_on || cloud_secondary_used == rasterizer_globals.frame_index || !port_full_window() ||
		global_window_parameters.rasterizer_target != _rasterizer_target_render_primary) return CLOUD_NO(1);
	for (n = 0; n < CLOUD_RUN && from + n < count && cloud_fits(&groups[sorted[from + n]]) && cloud_bears(&groups[sorted[from + n]], squares, small); n++)
	{
		struct smoke_run const *run = &smoke_runs[groups[sorted[from + n]].dynamic_vertex_buffer_index];
		squares += run->squares; small += run->small;
	}
	if (!n || !smoke_runs[groups[sorted[from]].dynamic_vertex_buffer_index].squares) return CLOUD_NO(2);
	while (!smoke_runs[groups[sorted[from + n - 1]].dynamic_vertex_buffer_index].squares) n--;
	if (port_camouflage_seen())		/* its copy of the scene lies in the small picture; made anew for every object, but not for further parts of the same one */
		for (k = from + n; k < count; k++) { struct transparent_geometry_group const *g = &groups[sorted[k]]; if (g->effect.type == _render_model_effect_type_active_camouflage && g->source_object_index == local_last_source_object_index) return CLOUD_NO(1); }
	cloud_next = from + n;
	/* what a run has to save. Even if all of it could be gathered: too little? */
	must = CLOUD_SKIP & 64 ? -0x40000000 : CLOUD_RUN_NS + ((unsigned long)(rasterizer_globals.frame_index - cloud_before) <= 1 ? 0 : CLOUD_MORE_NS);
	if (squares * (CLOUD_LAYER_NS / 10) < must / 10) return CLOUD_NO(3);
	if (!smoke_ready) smoke_look();
	if (smoke_ready < 0) return CLOUD_NO(4);
	memset(seen, 0, sizeof seen); memset(bad, 0, sizeof bad); memset(layers, 0, sizeof layers);
	for (y = 0; y < smoke_ny; y++) solid = MAX(solid, smoke_solid_most[y]);
	if (CLOUD_FIRE) memset(cloud_fire, 0, sizeof cloud_fire);
	for (k = 0; k < n; k++)
	{
		struct transparent_geometry_group const *g = &groups[sorted[from + k]]; struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index]; int const soft = ((struct shader_effect const *)g->shader)->effect.secondary_map.index != NONE;
		struct cloud_group *to = &cloud_groups[k]; struct cloud_row *row; int top = SMOKE_H, bottom = -1;
		for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == g->dynamic_vertex_buffer_index)
		{
			struct smoke_sprite const *s = &smoke_sprites[i];
			if (s->pixel >= CLOUD_LEAST) least = MIN(least, s->pixel);
			if (s->x1 < s->x0 || s->y1 < s->y0) continue;
			top = MIN(top, s->y0); bottom = MAX(bottom, s->y1);
		}
		to->y0 = top; to->y1 = bottom; to->row = rows; if (bottom < 0) continue;
		if (CLOUD_FIRE) { int const blend = ((struct shader_effect const *)g->shader)->effect.framebuffer_blend_function; cloud_fire_look(g, blend != _shader_framebuffer_blend_function_alpha_blend, blend != _shader_framebuffer_blend_function_add, bad); }
		if (rows + bottom - top + 1 > CLOUD_ROWS) return CLOUD_NO(6);
		row = cloud_rows + rows - top; rows += bottom - top + 1; y0 = MIN(y0, top); y1 = MAX(y1, bottom);
		for (y = top; y <= bottom; y++) row[y].under = row[y].deep = 0;
		for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == g->dynamic_vertex_buffer_index)
		{
			struct smoke_sprite const *s = &smoke_sprites[i]; float const w = s->w * 1.01f + .02f, hide = smoke_covers(s, g); __m128 const far_w = _mm_set1_ps(w); unsigned long under;
			int const small = s->pixel < CLOUD_LEAST, known = run->squares >= SMOKE_SQUARES && s->w <= smoke_far && w < smoke_reach;		/* smoke_look has only searched the scene for these */
			if (s->x1 < s->x0 || s->y1 < s->y0) continue;
			under = (0xffffffff >> (31 - s->x1)) & (0xffffffff << s->x0);
			/* one more from its first corner on, one less behind its ends; added up below. Where a part of a sprite is hidden nothing is gathered, so that does not matter here */
			layers[s->y0][s->x0] += 1.f; layers[s->y0][s->x1 + 1] -= 1.f; layers[s->y1 + 1][s->x0] -= 1.f; layers[s->y1 + 1][s->x1 + 1] += 1.f;
			if (hide > 0.f && hide * solid > 1.f)
			{
				for (y = s->y0; y <= s->y1; y++)
				{
					unsigned long behind = 0, hidden = 0;
					if (smoke_solid_most[y] * hide > 1.f) hidden = smoke_hidden(s, y, hide) & under;
					if (known) for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) behind |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(_mm_load_ps(smoke_near[y] + x * 4), far_w), one)) << x * 4;
					bad[y] |= small ? under : under & ~behind; hidden = under & ~(hidden & ~behind); row[y].under |= hidden;
					if (soft) row[y].deep |= hidden & ~behind;
				}
				continue;
			}
			for (y = s->y0; y <= s->y1; y++) row[y].under |= under;
			if (small || !known) for (y = s->y0; y <= s->y1; y++) bad[y] |= under;
			if (!known) { if (soft) for (y = s->y0; y <= s->y1; y++) row[y].deep |= under; }
			else if (soft || !small) for (y = s->y0; y <= s->y1; y++) if (!(smoke_near_most[y] * w < 1.f) && (under & ~(soft ? row[y].deep : bad[y])))		/* only where the answer can change anything */
			{
				unsigned long behind = 0;
				for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) behind |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(_mm_load_ps(smoke_near[y] + x * 4), far_w), one)) << x * 4;
				bad[y] |= behind = under & ~behind; if (soft) row[y].deep |= behind;
			}
		}
		for (y = top; y <= bottom; y++) seen[y] |= row[y].under;
	}
	if (y1 < 0) return 0;
	cloud_w = CLOUD_W >> (least >= (CLOUD_SKIP & 128 ? 6 : CLOUD_SKIP & 256 ? 1 : CLOUD_HALF) && !(CLOUD_SKIP & 16)); cloud_h = cloud_w * CLOUD_H / CLOUD_W;
	/* where fewer than three lie over each other the laying costs more than it saves */
	for (y = y0; y <= y1; y++)
	{
		unsigned long enough = 0; float *l = layers[y], across = 0.f; __m128 const two = _mm_set1_ps(2.f);
		for (x = 0; x < SMOKE_W; x += 4) _mm_store_ps(l + SMOKE_W + 4 + x, _mm_add_ps(_mm_load_ps(l + SMOKE_W + 4 + x), _mm_load_ps(l + x)));		/* the next row begins with this one */
		if (!(gather[y] = seen[y] & ~bad[y])) continue;
		for (x = 0; x < SMOKE_W; x++) l[x] = across += l[x];
		for (x = 0; x < SMOKE_W; x += 4) enough |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(two, _mm_load_ps(l + x))) << x;
		if (!(CLOUD_SKIP & 64)) gather[y] &= enough;
	}
	for (i = 0;; i++)		/* fewer and larger rectangles until they are few enough: any square may be drawn on the scene */
	{
		some = rest = sum = 0;
		for (y = y0; y <= y1; y++)
		{
			some += cloud_bits(gather[y]); own[y] = seen[y] & ~gather[y]; rest |= own[y] != 0; other[y] = ~gather[y];
			{ unsigned long bits; for (bits = gather[y]; bits; bits &= bits - 1) sum += (int)layers[y][__builtin_ctzl(bits)]; }
		}
		/* sum: layers in the squares that are gathered; the small picture has so much fewer pixels */
		if (some < 24 || sum * (CLOUD_LAYER_NS - CLOUD_LAYER_NS * cloud_w / PORT_OUT_W * cloud_h / PORT_OUT_H) - some * CLOUD_LAY_NS < must) return CLOUD_NO(5);
		if (cloud_rects(1, gather, other, y0, y1) && (!rest || (cloud_rects(2, own, gather, y0, y1) && smoke_rects[2] <= 16))) break;
		if (i == 2) return CLOUD_NO(6);
		for (y = y0 & ~((2 << i) - 1); y <= y1; y += 2 << i)
		{
			unsigned long a = 0; int const e = MIN(y + (2 << i), y1 + 1);
			for (k = MAX(y, y0); k < e; k++) a |= own[k];
			a |= a >> 1 & 0x55555555; a |= a << 1 & 0xaaaaaaaa; if (i) { a |= a >> 2 & 0x33333333; a |= a << 2 & 0xcccccccc; }
			for (k = MAX(y, y0); k < e; k++) gather[k] &= ~a;
		}
	}
	if (!rest) smoke_rects[2] = 0;
	cloud_before = rasterizer_globals.frame_index;
#ifndef PORT_PLAYER
	for (k = 0; k < n && from + k < 200; k++) { struct transparent_geometry_group const *g = &groups[sorted[from + k]]; struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index]; cloud_list[from + k].shader = g->shader; cloud_list[from + k].triangles = g->triangle_count; cloud_list[from + k].why = 0; cloud_list[from + k].squares = run->squares; cloud_list[from + k].least = run->small; cloud_list[from + k].run = from + 1; cloud_list[from + k].blend = ((struct shader_effect const *)g->shader)->effect.framebuffer_blend_function; }
	if (CLOUD_SKIP & 32) for (k = 0; k < n; k++)		/* what lies in the squares that are left, by sprites: soft or not; hidden, free, across the scene */
	{
		struct transparent_geometry_group const *g = &groups[sorted[from + k]]; struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index]; int const soft = ((struct shader_effect const *)g->shader)->effect.secondary_map.index != NONE;
		for (i = run->first; i <= run->last; i++) if (smoke_sprites[i].buffer == g->dynamic_vertex_buffer_index)
		{
			struct smoke_sprite const *s = &smoke_sprites[i]; float w = s->w * 1.01f + .02f, hide = smoke_covers(s, g); __m128 far_w = _mm_set1_ps(w);
			if (s->x1 < s->x0 || s->y1 < s->y0) continue;
			for (y = s->y0; y <= s->y1; y++)
			{
				unsigned long const under = (0xffffffff >> (31 - s->x1)) & (0xffffffff << s->x0) & own[y]; unsigned long behind = 0, hidden = 0;
				if (w < smoke_reach) for (x = s->x0 >> 2; x <= s->x1 >> 2; x++) behind |= (unsigned long)_mm_movemask_ps(_mm_sub_ps(_mm_mul_ps(_mm_load_ps(smoke_near[y] + x * 4), far_w), one)) << x * 4;
				if (hide > 0.f) hidden = smoke_hidden(s, y, hide) & ~behind;
				cloud_rest[0][soft][0] += __builtin_popcountl(under & hidden); cloud_rest[0][soft][1] += __builtin_popcountl(under & behind); cloud_rest[0][soft][2] += __builtin_popcountl(under & ~behind & ~hidden);
			}
		}
	}
#endif
	cloud_said[0]++; cloud_said[1] += n; cloud_said[10] += cloud_w < CLOUD_W; cloud_said[2] += some; cloud_said[3] += sum; smoke_saved += sum;
	cloud_kept.kinds = 0; cloud_forget();

	rasterizer_set_target(_rasterizer_target_render_secondary, 0, 0, FALSE, FALSE);
	{ D3DVIEWPORT8 const v = { 0, 0, cloud_w, cloud_h, 0.f, 1.f }; IDirect3DDevice8_SetViewport(global_d3d_device, &v); }
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	{
		/* only what is laid over the scene later, and two points around it, which the smoothing reads */
		D3DRECT r = { cloud_w, cloud_h, 0, 0 }; long part[8][4], all[4];
		for (i = 0; i < smoke_rects[1]; i++)
		{
			long const *q = smoke_rect[1][i]; long *p = smoke_rects[1] <= 8 ? part[i] : all;
			p[0] = MAX(q[0] * cloud_w / PORT_OUT_W - 2, 0); p[1] = MAX(q[1] * cloud_h / PORT_OUT_H - 2, 0); p[2] = MIN((q[2] + 1) * cloud_w / PORT_OUT_W + 2, cloud_w - 1); p[3] = MIN((q[3] + 1) * cloud_h / PORT_OUT_H + 2, cloud_h - 1);
			r.x1 = MIN(r.x1, p[0]); r.y1 = MIN(r.y1, p[1]); r.x2 = MAX(r.x2, p[2] + 1); r.y2 = MAX(r.y2, p[3] + 1);
		}
		all[0] = r.x1; all[1] = r.y1; all[2] = r.x2 - 1; all[3] = r.y2 - 1;
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
		if (!(CLOUD_SKIP & 8)) IDirect3DDevice8_Clear(global_d3d_device, 1, &r, D3DCLEAR_TARGET, 0, 1.f, 0);
		if (smoke_rects[1] <= 8) smoke_windows(part, smoke_rects[1], 0); else smoke_windows(&all, 1, 0);
	}
	cloud_drawing = 1;
	if (!(CLOUD_SKIP & 1)) for (k = 0; k < n; k++)
	{
		struct cloud_group const *c = &cloud_groups[k]; struct cloud_row const *row = cloud_rows + c->row - c->y0;
		for (y = c->y0; y <= c->y1 && !(row[y].under & gather[y]); y++) ;
		if (y <= c->y1) cloud_put(&groups[sorted[from + k]]);
	}
	cloud_drawing = 0;
	smoke_windows_whole();
	rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, FALSE, TRUE);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_reject);
	if (!(CLOUD_SKIP & 2)) cloud_lay(smoke_rect[1], smoke_rects[1]);
	cloud_forget(); windows = 0;
	memset(own, 0, sizeof own); for (i = 8; i < smoke_rects[2]; i++) { long const *r = smoke_rect[2][i]; for (y = r[1] / smoke_tile; y <= r[3] / smoke_tile; y++) own[y] |= (0xffffffff >> (31 - r[2] / smoke_tile)) & (0xffffffff << r[0] / smoke_tile); }		/* what lies in the second eight windows */
	if (rest && !(CLOUD_SKIP & 4)) for (k = 0; k < n; k++)
	{
		struct cloud_group const *c = &cloud_groups[k]; struct cloud_row const *row = cloud_rows + c->row - c->y0; unsigned long deep[SMOKE_H], plain[SMOKE_H], some_deep = 0, some_plain = 0; struct transparent_geometry_group const *g = &groups[sorted[from + k]];
		for (y = c->y0; y <= c->y1; y++) { unsigned long const open = row[y].under & ~gather[y]; some_deep |= deep[y] = row[y].deep & open; some_plain |= plain[y] = open & ~row[y].deep; }
		if (!(some_deep | some_plain)) continue;
		part_plan.group = 0;
		if (some_deep && SPRITE_DEPTHS)
		{
			struct smoke_run const *run = &smoke_runs[g->dynamic_vertex_buffer_index]; unsigned long open[SMOKE_H];
			for (y = c->y0; y <= c->y1; y++) open[y] = ~gather[y];
			if (run->squares >= SMOKE_SQUARES) part_make(g, run, deep, open, c->y0, c->y1);
		}
		if (some_deep && part_plan.group) { cloud_drawing = 2; cloud_put(g); windows = 0; }
		else if (some_deep)
		{
			int fits = 1;
			for (y = c->y0; y <= c->y1; y++) other[y] = plain[y] | gather[y];
			fits = cloud_rects(0, deep, other, c->y0, c->y1);
			if (fits && some_plain) { for (y = c->y0; y <= c->y1; y++) other[y] = deep[y] | gather[y]; fits = cloud_rects(1, plain, other, c->y0, c->y1); } else smoke_rects[1] = 0;
			if (!fits) { memcpy(smoke_rect[0], smoke_rect[2], sizeof smoke_rect[0]); smoke_rects[0] = smoke_rects[2]; smoke_rects[1] = 0; }		/* too many: with the depth replaced in all of them */
			cloud_drawing = 2; cloud_put(g); windows = 0;		/* smoke_draw leaves the whole picture open */
		}
		else
		{
			unsigned long first = 0, second = 0;
			for (y = c->y0; y <= c->y1; y++) { first |= plain[y] & ~own[y]; second |= plain[y] & own[y]; }
			cloud_drawing = 3;
			for (i = 1; i <= 2; i++) if (i == 1 ? first : second)
			{
				long const (*r)[4] = smoke_rect[2] + (i - 1) * 8; int const m = MIN(smoke_rects[2] - (i - 1) * 8, 8);
				if (windows != i) smoke_windows(r, m, 0);
				windows = i; cloud_put(g);
			}
		}
	}
	cloud_drawing = 0;
	if (windows) smoke_windows_whole();
	for (k = 0; k < n; k++) rasterizer_transparent_geometry_set_group_pending_status(&groups[sorted[from + k]], FALSE);
	effect_run_valid = 0;
	return n;
}
