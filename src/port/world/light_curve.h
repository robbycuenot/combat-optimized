/* Moving lights on walls with fewer pictures for each dot. Included by rasterizer_xbox_environment.c. Option O_light_curve.
   A dot of these passes costs about the same again for every picture that is read, and little else counts.
   1: the picture that fades a light out with the distance (32 x 32 x 32 points) is a curve of the squared distance only. The pixel stages work it out from the place itself, which the corner program
      hands over already, so nothing is read. NOT IDENTICAL: the fading is off by 1 of 255 on average, by up to 4 at worst, before the light is multiplied by colour, slope and wall. Highlights are multiplied by
      two or four after that: up to 12 of 255 in very few dots.
   2: highlights on a wall without a bump map: a level one is not read. The same picture. */
#define CURVE_4 167		/* fading = (CURVE_4 * u^4 - CURVE_2 * u^2 + CURVE_1 * u - CURVE_0) / 255, u = 1 - squared distance (radius: 1) */
#define CURVE_2 26
#define CURVE_1 120
#define CURVE_0 6
#define CURVE_NEAR 4.f		/* so many steps of 255 may the picture be away from it */
#define CI PS_COMBINERINPUTS
#define CO PS_COMBINEROUTPUTS
#define C_NOT PS_INPUTMAPPING_UNSIGNED_INVERT
#define C_SIGN PS_INPUTMAPPING_SIGNED_IDENTITY
#define C_WIDE PS_INPUTMAPPING_EXPAND_NORMAL
#define C_A PS_CHANNEL_ALPHA
#define C_SUM PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM
#define C_LEVEL 0xff8080ff

void *_texture_cache_bitmap_get_hardware_format(struct bitmap_data const *bitmap, boolean block, boolean load);
/* Is the picture that curve? Looked at once for each map, one eighth of it: the other seven are its mirror images in the original, and that is looked at too */
__attribute__((noinline)) boolean light_curve_known(void)
{
	extern int port_tags_changed; static int tags; static boolean known, asked; struct bitmap_data *b; unsigned long *h; unsigned char const *d; long i; int k;

	if (asked && tags == port_tags_changed) return known;
	b = bitmap_group_try_and_get_bitmap(global_rasterizer_data->distance_attenuation.index, 0);
	h = b ? (unsigned long *)_texture_cache_bitmap_get_hardware_format(b, TRUE, TRUE) : 0;
	if (!h) return FALSE;		/* not there yet: ask again */
	asked = TRUE; tags = port_tags_changed; known = FALSE;
	if ((h[3] & 0xfff0ff00) != 0x55500100) return FALSE;		/* 32 x 32 x 32, one byte for a point */
	d = (unsigned char const *)(0x80000000 | h[1]);
	for (i = 0; i < 4096; i += 4)
	{	/* the bits of the three places take turns; in the last eighth all three are in the upper half. Four points are read at a time: this memory can be slow */
		unsigned long four = *(unsigned long const *)(d + 0x7000 + i), mirror = *(unsigned long const *)(d + 0xffc - i); int n;
		if (__builtin_bswap32(mirror) != four) return FALSE;
		for (n = 0; n < 4; n++, four >>= 8)
		{
			int x = 0, y = 0, z = 0; float u, v;
			for (k = 0; k < 4; k++) { x |= ((i + n) >> (3 * k) & 1) << k; y |= ((i + n) >> (3 * k + 1) & 1) << k; z |= ((i + n) >> (3 * k + 2) & 1) << k; }
			u = 1.f - ((x + .5f) * (x + .5f) + (y + .5f) * (y + .5f) + (z + .5f) * (z + .5f)) * (1.f / 256.f); if (u < 0.f) u = 0.f;
			v = ((CURVE_4 * u * u - CURVE_2) * u + CURVE_1) * u - CURVE_0; if (v < 0.f) v = 0.f;
			v -= (float)(four & 255); if (v > CURVE_NEAR || v < -CURVE_NEAR) return FALSE;
		}
	}
	return known = TRUE;
}
/* the light: 5 stages. bump map, gel, place, direction. kind as in port_light_reads */
static __attribute__((noinline)) void light_curve_diffuse(int kind)
{
	pixel_shader.PSTextureModes = PS_TEXTUREMODES(kind & 2 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE, kind & 1 ? PS_TEXTUREMODES_CUBEMAP : PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PASSTHRU, PS_TEXTUREMODES_CUBEMAP);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.PSConstant1[0] = C_LEVEL;
	pixel_shader.PSConstant0[1] = (unsigned long)CURVE_1 << 24; pixel_shader.PSConstant1[1] = (unsigned long)CURVE_0 << 24;
	pixel_shader.PSConstant0[2] = (pixel_shader.PSConstant0[2] & 0xffffff) | (unsigned long)CURVE_4 << 24; pixel_shader.PSConstant1[2] = (unsigned long)CURVE_2 << 24;
	/* slope, squared distance; the alpha is the original's: light from behind the wall */
	pixel_shader.PSRGBInputs[0] = CI((kind & 2 ? PS_REGISTER_T0 : PS_REGISTER_C1) | C_WIDE, PS_REGISTER_T3 | C_WIDE, PS_REGISTER_T2 | C_WIDE, PS_REGISTER_T2 | C_WIDE);
	pixel_shader.PSRGBOutputs[0] = CO(PS_REGISTER_R1, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
	/* slope * alpha, u * u; first half of the curve */
	pixel_shader.PSRGBInputs[1] = CI(PS_REGISTER_R1, PS_REGISTER_R0 | C_A, PS_REGISTER_V0 | C_NOT, PS_REGISTER_V0 | C_NOT);
	pixel_shader.PSRGBOutputs[1] = CO(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.PSAlphaInputs[1] = CI(PS_REGISTER_V0 | C_NOT, PS_REGISTER_C0 | C_A, PS_REGISTER_C1 | C_A, PS_REGISTER_NEGATIVE_ONE);
	pixel_shader.PSAlphaOutputs[1] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, C_SUM);
	/* colour; second half */
	pixel_shader.PSRGBInputs[2] = CI(PS_REGISTER_R1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[2] = CO(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.PSAlphaInputs[2] = CI(PS_REGISTER_V1, PS_REGISTER_C0 | C_A, PS_REGISTER_C1 | C_A, PS_REGISTER_NEGATIVE_ONE);
	pixel_shader.PSAlphaOutputs[2] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, C_SUM);
	/* gel; the fading */
	pixel_shader.PSRGBInputs[3] = CI(PS_REGISTER_R1, kind & 1 ? PS_REGISTER_T1 : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[3] = CO(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.PSAlphaInputs[3] = CI(PS_REGISTER_R0 | C_A | C_SIGN, PS_REGISTER_V1, PS_REGISTER_V0 | C_A | C_SIGN, PS_REGISTER_ONE);
	pixel_shader.PSAlphaOutputs[3] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, C_SUM);
	/* both together; the sum of the three colours for the alpha test, as in the original */
	pixel_shader.PSRGBInputs[4] = CI(PS_REGISTER_R1, PS_REGISTER_V1 | C_A, PS_REGISTER_R1, PS_REGISTER_V1 | C_A);
	pixel_shader.PSRGBOutputs[4] = CO(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
	rasterizer_set_pixel_shader(&pixel_shader);
}
/* The highlight of a light without a cone. The game has filled in its own shader for this wall; this is a changed copy of it. curve: without the fading picture, level: without the bump map */
static __attribute__((noinline)) void light_curve_specular(boolean mask, boolean shiny, boolean overbright, boolean curve, boolean level)
{
	D3DPIXELSHADERDEF p = pixel_shader;

	p.PSTextureModes = PS_TEXTUREMODES(level ? PS_TEXTUREMODES_NONE : PS_TEXTUREMODES_PROJECT2D, curve ? PS_TEXTUREMODES_PASSTHRU : PS_TEXTUREMODES_PROJECT3D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
	if (level)
	{
		p.PSConstant1[0] = p.PSConstant1[1] = C_LEVEL;
		p.PSRGBInputs[0] = CI(PS_REGISTER_C1 | C_WIDE, PS_REGISTER_T2 | C_WIDE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		p.PSRGBInputs[1] = CI(PS_REGISTER_C1 | C_WIDE, PS_REGISTER_R0 | C_SIGN, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
		if (!curve) p.PSRGBInputs[2] = CI(PS_REGISTER_R1 | C_SIGN, PS_REGISTER_T3 | C_WIDE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	}
	if (curve)
	{
		p.PSCombinerCount = PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		/* 0: and the squared distance */
		p.PSRGBInputs[0] = (p.PSRGBInputs[0] & 0xffff0000) | (CI(0, 0, PS_REGISTER_T1 | C_WIDE, PS_REGISTER_T1 | C_WIDE));
		p.PSRGBOutputs[0] = CO(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		/* 2: u * u; first half of the curve. The original's alpha here is the brightness, twice the same number mixed: stage 4 takes it from its constant */
		p.PSRGBInputs[2] = CI(PS_REGISTER_R1 | C_SIGN, PS_REGISTER_T3 | C_WIDE, PS_REGISTER_T1 | C_NOT, PS_REGISTER_T1 | C_NOT);
		p.PSRGBOutputs[2] = CO(PS_REGISTER_R1, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		p.PSConstant0[4] = (p.PSConstant0[2] & 0xff000000) | CURVE_4 * 0x10101ul; p.PSConstant1[4] = CURVE_2 * 0x10101ul;
		p.PSConstant0[2] = (unsigned long)CURVE_1 << 24; p.PSConstant1[2] = (unsigned long)CURVE_0 << 24;
		p.PSAlphaInputs[2] = CI(PS_REGISTER_T1 | C_NOT, PS_REGISTER_C0 | C_A, PS_REGISTER_C1 | C_A, PS_REGISTER_NEGATIVE_ONE);
		p.PSAlphaOutputs[2] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, C_SUM);
		/* 4: second half */
		p.PSRGBInputs[4] = CI(PS_REGISTER_V0, PS_REGISTER_C0, PS_REGISTER_C1, PS_REGISTER_NEGATIVE_ONE);
		p.PSRGBOutputs[4] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T2, C_SUM);
		p.PSAlphaInputs[4] = CI(PS_REGISTER_R1 | C_A, PS_REGISTER_R1 | C_A, PS_REGISTER_V1 | C_A, PS_REGISTER_C0 | C_A);
		/* 5: the fading */
		p.PSRGBInputs[5] = CI(PS_REGISTER_T2 | C_SIGN, PS_REGISTER_V0, PS_REGISTER_T1 | C_A | C_SIGN, PS_REGISTER_ONE);
		p.PSRGBOutputs[5] = CO(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T2, C_SUM);
		/* 6: the wall's mask */
		p.PSRGBInputs[6] = CI(PS_REGISTER_T2, mask ? PS_REGISTER_T0 : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		p.PSRGBOutputs[6] = CO(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		/* 7: the colour as stage 4 of the original; is there anything? */
		p.PSRGBInputs[7] = CI(PS_REGISTER_R0, PS_REGISTER_T2, PS_REGISTER_T2, PS_REGISTER_R1 | C_A);
		p.PSRGBOutputs[7] = CO(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, (overbright ? PS_COMBINEROUTPUT_SHIFTLEFT_2 : PS_COMBINEROUTPUT_SHIFTLEFT_1) | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		if (!shiny) p.PSAlphaInputs[6] = p.PSAlphaInputs[7] = p.PSAlphaOutputs[6] = p.PSAlphaOutputs[7] = 0;
		p.PSFinalCombinerInputsEFG = CI(PS_REGISTER_R1 | C_A, PS_REGISTER_V1 | C_A, PS_REGISTER_R1, PS_REGISTER_ZERO);
	}
	rasterizer_set_pixel_shader(&p);
}
#undef CI
#undef CO
#undef C_NOT
#undef C_SIGN
#undef C_WIDE
#undef C_A
#undef C_SUM
