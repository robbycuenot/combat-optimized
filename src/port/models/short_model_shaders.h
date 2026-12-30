/* Shorter pixel shaders for models. The game's one shader for all model parts has 8 combiner stages and 4 textures, whether a part has self illumination,
   a changed colour, a reflection and a detail map or not. The graphics chip does two stages and two textures per clock, so leave out the stages that would
   only multiply by one or add nothing. What is left is the same sums in the same order. Included by rasterizer_xbox_models.c. */
static int port_ps_part = -1;                                                       /* what the part lacks: 1 reflection, 2 multipurpose map, 4 detail map; -1: not told, use the game's shader */
static int port_ps_key = -1;                                                        /* the short shader that is set; -1: the game's */
static struct port_ps { unsigned long stage[8][4], c0[8], c1[8], end[4], modes, count; } port_ps_now;      /* what the chip has been told */
static unsigned char port_ps_stages, port_ps_c0, port_ps_c1, port_ps_end, port_ps_at[3];  /* stages told, constants told (a bit per stage; the last ones), where self illumination, changed colour, error of the fog and cc1 go */

extern int port_plain_map(int usage);
#define PI PS_COMBINERINPUTS
#define PO PS_COMBINEROUTPUTS
#define P_ONE (PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT)
#define P_INV PS_INPUTMAPPING_UNSIGNED_INVERT
#define P_SUM(r) PO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, r, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM)
/* detail: the function (0..2) on register r */
static unsigned long port_ps_detail(int function, unsigned long r, unsigned long t)
{
	return function == _shader_model_detail_function_double_biased_multiply ? PI(r, t, r, t) :
		function == _shader_model_detail_function_multiply ? PI(r, t, PS_REGISTER_ZERO, PS_REGISTER_ZERO) : PI(r, P_ONE, t | PS_INPUTMAPPING_EXPAND_NORMAL, P_ONE);
}
/* 0: the game's own shader is to be used */
static int port_ps_short(pixel32 si, int function, int mask, unsigned long mask_input, unsigned long mask_other, pixel32 cc, pixel32 cc0, pixel32 cc0_error, pixel32 cc1, int after, int fogged)
{
	struct port_ps p; int key, n, i, j, all, plain, map, refl, needs_si, needs_cc, err;

	if (port_ps_part < 0 || port_opt[O_test_no_textures] || port_opt[O_test_one_combiner]) return 0;
	plain = port_ps_part; if (plain & 2 && !port_plain_map(_bitmap_usage_multiplicative)) plain &= ~2; if (plain & 4 && !port_plain_map(_bitmap_usage_detail)) plain &= ~4;
	refl = !(plain & 1); map = !(plain & 2); needs_si = (si & 0xffffff) != 0; needs_cc = (cc & 0xffffff) != 0xffffff; err = !fogged && (cc0_error & 0xffffff) != 0;
	if (mask) map = 1;
	key = (port_opt[O_short_full_model_shader] & 3) << 14 | refl | map << 1 | (plain & 4) | needs_si << 3 | needs_cc << 4 | err << 5 | function << 6 | mask << 8 | !!after << 12 | !!fogged << 13;
	all = local_pixel_shader_dirty_flag || port_ps_key < 0;
	if (all) port_ps_stages = port_ps_c0 = port_ps_c1 = port_ps_end = 0;
	if (all || key != port_ps_key)
	{
		int g = needs_si && map || mask == _shader_model_detail_mask_self_illumination_mask || mask == _shader_model_detail_mask_self_illumination_mask_inverse;
		int r = refl && map || mask == _shader_model_detail_mask_reflection_mask || mask == _shader_model_detail_mask_reflection_mask_inverse;
		int b = needs_cc && map || mask == _shader_model_detail_mask_change_color_mask || mask == _shader_model_detail_mask_change_color_mask_inverse;
		int exact = port_opt[O_short_full_model_shader] & 2, tint = refl && !needs_cc && !exact, ra = refl && map, ready = -1; unsigned char c0 = 0, c1 = 0; unsigned long detail = plain & 4 ? PS_REGISTER_C0 : PS_REGISTER_T1;

		memset(&p, 0, sizeof p); memset(port_ps_at, 0xff, sizeof port_ps_at); n = 0;
#define AI p.stage[n][0]
#define AO p.stage[n][1]
#define RI p.stage[n][2]
#define RO p.stage[n][3]
#define NEXT n++;
#define GREY { p.c0[n] = 0x808080; c0 |= 1 << n; }
		if (b) { AI = PI(PS_REGISTER_T2, P_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO); AO = PO(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY); }   /* blue into R0's alpha */
#define DETAIL if (!mask && !after) { RI = port_ps_detail(function, PS_REGISTER_T0, detail); RO = P_SUM(PS_REGISTER_T0); if (plain & 4) GREY NEXT }
		if (g || r)
		{	/* green into R0, red into R1, or the reflection's tint instead of one of them */
			unsigned long second = PI(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3, PS_REGISTER_V1);
			if (g) { p.c1[n] = 0x00ff00; c1 |= 1 << n; } if (r) { p.c0[n] = 0xff0000; c0 |= 1 << n; }
			if (g && r) { RI = PI(PS_REGISTER_T2, PS_REGISTER_C1, PS_REGISTER_T2, PS_REGISTER_C0); RO = PO(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT); }
			else { RI = PI(PS_REGISTER_T2, g ? PS_REGISTER_C1 : PS_REGISTER_C0, 0, 0) | (tint ? second : 0); RO = PO(g ? PS_REGISTER_R0 : PS_REGISTER_R1, tint ? PS_REGISTER_T3 : PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT); tint = 0; }
			NEXT
			if (ra) { AI = PI(PS_REGISTER_R1, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO); AO = PO(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY); }
			ready = n; DETAIL
		}
		else { DETAIL else if (b) NEXT }
		if (needs_si) { RI = map ? PI(PS_REGISTER_V0, P_ONE, PS_REGISTER_R0, PS_REGISTER_C0) : PI(PS_REGISTER_V0, P_ONE, P_ONE, PS_REGISTER_C0); RO = P_SUM(PS_REGISTER_V0); port_ps_at[0] = n; NEXT }
		if (mask)
		{	/* the alpha that the game copies about is still where it began */
			unsigned long other = mask_other, in = mask_input;
			if (mask == _shader_model_detail_mask_change_color_mask || mask == _shader_model_detail_mask_change_color_mask_inverse) { other = other & ~15ul | PS_REGISTER_R0; in = in & ~15ul | PS_REGISTER_R0; }
			else if (mask == _shader_model_detail_mask_self_illumination_mask || mask == _shader_model_detail_mask_self_illumination_mask_inverse) { other &= ~(unsigned long)PS_CHANNEL_ALPHA; in &= ~(unsigned long)PS_CHANNEL_ALPHA; }
			RI = PI(other, function == _shader_model_detail_function_multiply ? P_ONE : PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE, in, detail); RO = P_SUM(PS_REGISTER_T1); if (plain & 4) GREY NEXT
		}
		if (needs_cc)
		{
			unsigned long colour_input = PS_REGISTER_R0;
			if (map) { RI = PI(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | P_INV, P_ONE, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0); RO = P_SUM(PS_REGISTER_R0); port_ps_at[1] = n; NEXT }
			else { colour_input = PS_REGISTER_C0; port_ps_at[1] = n; }
			RI = refl ? PI(PS_REGISTER_T3, PS_REGISTER_V1, PS_REGISTER_V0, colour_input) : PI(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0, colour_input);
			RO = PO(refl ? PS_REGISTER_T3 : PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY); NEXT
		}
		else if (exact && (refl || !needs_si))		/* the light from the corners is finer than what a stage puts out. The game's shader sends it through one before it is used: rounded there */
		{
			RI = refl ? PI(PS_REGISTER_T3, PS_REGISTER_V1, PS_REGISTER_V0, P_ONE) : PI(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0, P_ONE);
			RO = PO(refl ? PS_REGISTER_T3 : PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY); NEXT
		}
		else if (tint) { RI = PI(PS_REGISTER_T3, PS_REGISTER_V1, PS_REGISTER_ZERO, PS_REGISTER_ZERO); RO = PO(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY); NEXT }
		if (mask && !after) { RI = port_ps_detail(function, PS_REGISTER_T0, PS_REGISTER_T1); RO = P_SUM(PS_REGISTER_T0); NEXT }
		if (err) { RI = PI(PS_REGISTER_C1, P_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_NEGATE); RO = P_SUM(PS_REGISTER_R1); port_ps_at[2] = n; NEXT }
		if (ra && ready == n) NEXT                                                          /* R1's alpha is worked out in this stage: use it in the next */
		RI = refl ? PI(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_T3, (map ? PS_REGISTER_R1 : PS_REGISTER_V1) | PS_CHANNEL_ALPHA) : PI(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO); RO = P_SUM(PS_REGISTER_R0);
		NEXT
		if (after) { RI = port_ps_detail(function, PS_REGISTER_R0, mask ? PS_REGISTER_T1 : detail); RO = P_SUM(PS_REGISTER_R0); if (!mask && plain & 4) GREY NEXT }
		p.count = PS_COMBINERCOUNT(n, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		p.modes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, plain & 4 ? PS_TEXTUREMODES_NONE : PS_TEXTUREMODES_PROJECT2D,
			b || g || r || mask ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE, refl ? PS_TEXTUREMODES_CUBEMAP : PS_TEXTUREMODES_NONE);
#define TELL(old, now, unknown, state) if ((unknown) || (old) != (now)) { (old) = (now); D3DDevice_SetRenderStateNotInline(state, now); }
		if (all || port_ps_now.modes != p.modes) { port_ps_now.modes = p.modes; IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, p.modes); }
		if (all || port_ps_now.count != p.count) { port_ps_now.count = p.count; IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSCOMBINERCOUNT, p.count); }
		if (all)
		{
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSINPUTTEXTURE, 0);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSDOTMAPPING, 0);
		}
		for (i = 0; i < n; i++)
		{
			j = i >= port_ps_stages;
			TELL(port_ps_now.stage[i][0], p.stage[i][0], j, D3DRS_PSALPHAINPUTS0 + i)
			TELL(port_ps_now.stage[i][1], p.stage[i][1], j, D3DRS_PSALPHAOUTPUTS0 + i)
			TELL(port_ps_now.stage[i][2], p.stage[i][2], j, D3DRS_PSRGBINPUTS0 + i)
			TELL(port_ps_now.stage[i][3], p.stage[i][3], j, D3DRS_PSRGBOUTPUTS0 + i)
			if (c0 >> i & 1) { TELL(port_ps_now.c0[i], p.c0[i], !(port_ps_c0 >> i & 1), D3DRS_PSCONSTANT0_0 + i) port_ps_c0 |= 1 << i; }
			if (c1 >> i & 1) { TELL(port_ps_now.c1[i], p.c1[i], !(port_ps_c1 >> i & 1), D3DRS_PSCONSTANT1_0 + i) port_ps_c1 |= 1 << i; }
		}
		if (n > port_ps_stages) port_ps_stages = n;
		port_ps_key = key; local_pixel_shader_dirty_flag = FALSE;
	}
#define CONST0(i, v) { TELL(port_ps_now.c0[i], v, !(port_ps_c0 >> (i) & 1), D3DRS_PSCONSTANT0_0 + (i)) port_ps_c0 |= 1 << (i); }
	if ((i = port_ps_at[0]) != 0xff) CONST0(i, si)
	if ((i = port_ps_at[1]) != 0xff) CONST0(i, cc)
	if ((i = port_ps_at[2]) != 0xff) { CONST0(i, cc0_error) TELL(port_ps_now.c1[i], cc1, !(port_ps_c1 >> i & 1), D3DRS_PSCONSTANT1_0 + i) port_ps_c1 |= 1 << i; }
	if (fogged)
	{
		p.end[0] = PI(PS_REGISTER_FOG | PS_CHANNEL_ALPHA | P_INV, PS_REGISTER_R0, PS_REGISTER_FOG, PS_REGISTER_ZERO);
		p.end[1] = PI(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	}
	else
	{	/* without an error to take off, R1 is cc1 */
		p.end[0] = PI(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | P_INV, PS_REGISTER_EF_PROD, PS_REGISTER_C0, err ? PS_REGISTER_R1 : PS_REGISTER_C1);
		p.end[1] = PI(PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		TELL(port_ps_now.end[2], cc0, !port_ps_end, D3DRS_PSFINALCOMBINERCONSTANT0)
		TELL(port_ps_now.end[3], cc1, !port_ps_end, D3DRS_PSFINALCOMBINERCONSTANT1) port_ps_end = 1;
	}
	TELL(port_ps_now.end[0], p.end[0], all, D3DRS_PSFINALCOMBINERINPUTSABCD)
	TELL(port_ps_now.end[1], p.end[1], all, D3DRS_PSFINALCOMBINERINPUTSEFG)
	return 1;
}
