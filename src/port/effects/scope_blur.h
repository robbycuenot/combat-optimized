/* The picture around a scope is blurred and darkened (included by rasterizer_xbox_screen_effect.c, option O_scope_blur).

   The game draws the whole picture twice for it, with four texture reads a dot: 23 ms at 1920x1080. The chip's time is dots times reads; the
   order of the dots, the filter, the offsets and the number of stages change nothing. A mask says for every dot how much of the blur is used
   (alpha) and how dark it becomes (colour). Skipping where the mask is 0 is worth nothing: that is 4 % of it, the blur fades in inside the window.

   Bit 1: where the game has no blur (split screen) the dots are darkened in place, not copied to other memory and back. With night vision they
          are read and written in place.
   Bit 2: above 540 lines the blur is worked out smaller, both passes, and laid over the picture: at half the size each way in and near the
          window, where it is narrow, at a quarter around the mask (two thirds of the picture), where it is wide and dark. There the mask's edge
          goes on, one value, so the blur alone is drawn, without mask and without reading the picture. Not exactly the same picture: a blurred
          dot comes from more dots than before. What the mask leaves sharp is not touched.
   Bit 4: the same up to 540 lines, but at half the size everywhere. */

#include "port/system/library.h"

/* the value along the edge of the mask, if there is one; else false */
static boolean scope_edge(struct bitmap_data const *bitmap, unsigned short *value)
{
	static void *known_at;
	static short known_width;
	static unsigned short known;
	struct bitmap_data room, *mask = (struct bitmap_data *)bitmap;
	unsigned short const *dots;
	int i, k, bits;

	if (!port_texture_readable(&mask, &room) || mask->format != _bitmap_format_a8y8 || !TEST_FLAG(mask->flags, _bitmap_swizzled_bit)) return FALSE;
	dots = (unsigned short const *)mask->base_address;
	*value = dots[0];
	if (known_at == dots && known_width == mask->width && known == dots[0]) return TRUE;
	/* a bit of x, a bit of y, and so on; when one has no more, only the other */
	for (i = 0; i < MAX(mask->width, mask->height); i++)
	{
		unsigned long x = 0, y = 0, right = 0, low = 0;

		for (bits = k = 0; 1 << k < mask->width || 1 << k < mask->height; k++)
		{
			if (1 << k < mask->width) x |= (unsigned long)(i >> k & 1) << bits, right |= 1ul << bits, bits++;
			if (1 << k < mask->height) y |= (unsigned long)(i >> k & 1) << bits, low |= 1ul << bits, bits++;
		}
		if (i < mask->width && (dots[x] != dots[0] || dots[x | low] != dots[0])) return FALSE;
		if (i < mask->height && (dots[y] != dots[0] || dots[y | right] != dots[0])) return FALSE;
	}
	known_at = (void *)dots;
	known_width = mask->width;
	known = dots[0];
	return TRUE;
}

/* a rectangle of the game's 640x480 */
static void scope_draw(int x0, int y0, int x1, int y1)
{
	int i;

	if (x0 >= x1 || y0 >= y1) return;
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (i = 0; i < 4; i++)
	{
		int const x = i == 1 || i == 2 ? x1 : x0, y = i < 2 ? y1 : y0;

		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, x, y);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, x / 320.f - 1.f, 1.f - y / 240.f);
	}
	IDirect3DDevice8_End(global_d3d_device);
}

static void scope_stage(int stage, IDirect3DTexture8 *texture)
{
	if (texture) IDirect3DDevice8_SetTexture(global_d3d_device, stage, (IDirect3DBaseTexture8 *)texture);
	SetTextureStageStateSmart(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	SetTextureStageStateSmart(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	SetTextureStageStateSmart(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	SetTextureStageStateSmart(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	SetTextureStageStateSmart(stage, D3DTSS_MIPFILTER, D3DTEXF_POINT);
}

/* where a stage reads: size_x, size_y dots for one of the game's, first: the place of the first dot's middle, warp: as the game has it */
static void scope_place(float (*c)[4], int stage, float size_x, float size_y, float first, float warp)
{
	memset(c[2 * stage], 0, 2 * sizeof(c[0]));
	c[2 * stage][0] = (1.f - warp / 640.f) * size_x;
	c[2 * stage][3] = warp * .5f * size_x + first;
	c[2 * stage + 1][1] = (1.f - warp / 480.f) * size_y;
	c[2 * stage + 1][3] = warp * .5f * size_y + first;
}

static void scope_place_mask(float (*c)[4], struct bitmap_data const *mask)
{
	c[0][0] = PORT_WIDE / mask->width;
	c[0][3] = ((mask->width + 1 - 640) * .5f + 320.f * (1.f - PORT_WIDE)) / mask->width;
	c[1][1] = 1.f / mask->height;
	c[1][3] = (mask->height + 1 - 480) * .5f / mask->height;
}

/* everything but the middle */
static void scope_draw_around(int x, int y)
{
	scope_draw(0, 0, 640, y);
	scope_draw(0, y, x, 480 - y);
	scope_draw(640 - x, y, 640, 480 - y);
	scope_draw(0, 480 - y, 640, 480);
}

/* The game's filters (light enhancement, desaturation), after combiner stage n - 1 left the blurred picture in R0, with the mask in T0. The same
   arithmetic as in _rasterizer_screen_effect, which needs one stage more. Returns the number of stages */
static int scope_filters(struct rasterizer_screen_effect_parameters const *parameters, int n)
{
	unsigned long const plain = PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM;
	real const light = parameters->filter_light_enhancement_intensity, gray = parameters->filter_desaturation_intensity;

	/* how much of each: the mask is black in the window */
	pixel_shader.PSConstant0[n] = real_alpha_to_pixel32(light);
	pixel_shader.PSConstant1[n] = real_alpha_to_pixel32(gray);
	pixel_shader.PSAlphaInputs[n] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA,
		parameters->filter_light_enhancement_uses_convolution_mask ? PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NEGATE : PS_REGISTER_ONE, PS_REGISTER_C1 | PS_CHANNEL_ALPHA,
		parameters->filter_desaturation_uses_convolution_mask ? PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NEGATE : PS_REGISTER_ONE);
	pixel_shader.PSAlphaOutputs[n] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, plain);
	/* light: 1 - (1 - picture) to the fourth */
	pixel_shader.PSRGBInputs[n] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[n++] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, plain);
	pixel_shader.PSRGBInputs[n] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[n++] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, plain);
	pixel_shader.PSRGBInputs[n] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT);
	pixel_shader.PSRGBOutputs[n++] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, plain);
	/* tint * brightness, added or instead */
	pixel_shader.PSConstant0[n] = 0x555555;
	pixel_shader.PSRGBInputs[n] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[n++] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
	pixel_shader.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&parameters->filter_desaturation_tint);
	pixel_shader.PSFinalCombinerInputsABCD = parameters->filter_desaturation_is_additive ?
		PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_R0) :
		PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_EF_PROD, PS_REGISTER_R0, PS_REGISTER_ZERO);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_T0, PS_REGISTER_ZERO);
	return n;
}

/* bit 2 */
static void scope_small(struct rasterizer_screen_effect_parameters const *parameters)
{
	enum { EDGE = 4, REACH = 12 };					 /* drawn past the border: for the filter at the edge; and for the second pass, which reads that far away */
	static IDirect3DSurface8 small[2][2];			 /* half size, a quarter; first and second pass */
	static IDirect3DTexture8 small_read[2][2];
	struct bitmap_data const *mask = parameters->convolution_mask;
	IDirect3DSurface8 *whole;
	float c[VSH_CONSTANTS__TEXANIM_COUNT][4];
	int quarter, pass, i, x0 = 0, y0 = 0; /* the part with the mask: from here to as far from the other side */
	unsigned short edge;
	boolean const filters = parameters->filter_light_enhancement_intensity > 0.f || parameters->filter_desaturation_intensity > 0.f;
	int const small_by = PORT_OUT_H > 540 ? 4 : 2; /* for what is around the mask */

	/* the depth buffer's memory, as the game uses it here (rasterizer_get_target does not know it) */
	rasterizer_set_target(_rasterizer_target_z, 0, 0, FALSE, FALSE);
	whole = *(IDirect3DSurface8 **)((char *)global_d3d_device + D3D_RENDER_TARGET);
	rasterizer_set_texture_bitmap_data(0, mask);
	if (scope_edge(mask, &edge) && edge >> 8 == 0xff)
	{
		x0 = MAX((int)(320.f - (mask->width / 2 + 4) / PORT_WIDE), 0);
		y0 = MAX(240 - (mask->height / 2 + 4), 0);
	}

	SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
	SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
	SetRenderStateSmart(D3DRS_ZBIAS, 0);
	memset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.PSConstant0[0] = pixel_shader.PSFinalCombinerConstant0 = 0x55555555; /* a third */
	pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C0);
	pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_R0);
	rasterizer_set_pixel_shader(&pixel_shader);
	memset(c, 0, sizeof(c));
	for (pass = 0; pass < 2; pass++)
		for (quarter = 0; quarter < (x0 || y0 ? 2 : 1); quarter++)
		{
			int const by = quarter ? small_by : 2, from = pass ? by : 1, w = PORT_OUT_W / by, h = PORT_OUT_H / by, more = pass ? EDGE : REACH;
			D3DVIEWPORT8 v = { 0, 0, w, h, 0.f, 1.f };
			IDirect3DSurface8 *to = &small[quarter][pass];
			IDirect3DTexture8 *read = &small_read[quarter][pass];

			/* the first pass in the upper half of the memory, the second in the lower; the quarters beside the halves */
			memset(to, 0, sizeof(*to));
			to->Common = 0x1050000 | 0x100; /* never released */
			to->Format = whole->Format;
			to->Data = whole->Data + pass * PORT_DEPTH_PITCH * (PORT_OUT_H / 2 + 15 & ~15) + quarter * (PORT_OUT_W * 2 + 255 & ~255); /* at 27 * 64 the chip drew elsewhere */
			to->Size = (w - 1) | (h - 1) << 12 | (PORT_DEPTH_PITCH / 64 - 1) << 24;
			read->Common = D3DCOMMON_TYPE_TEXTURE | 1;
			read->Data = to->Data;
			read->Format = to->Format;
			read->Size = to->Size;
			for (i = 0; i < 3; i++)
			{
				if (!pass) rasterizer_set_target_as_texture(i, _rasterizer_target_render_primary, 0);
				scope_stage(i, pass ? &small_read[quarter][0] : NULL);
				/* the middle of the dots that become one */
				scope_place(c, i, port_sx / from, port_sy / from, pass ? .5f : by * .5f, i == 0 ? 0.f : i == 1 ? parameters->convolution_radius : -parameters->convolution_radius);
			}
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, c, VSH_CONSTANTS__TEXANIM_COUNT);
			port_block_end();
			IDirect3DDevice8_SetRenderTarget(global_d3d_device, to, NULL);
			port_surface_again();
			IDirect3DDevice8_SetViewport(global_d3d_device, &v);
			if (quarter) scope_draw_around(x0 + more, y0 + more);
			else scope_draw(MAX(x0 - more, 0), MAX(y0 - more, 0), MIN(640 - x0 + more, 640), MIN(480 - y0 + more, 480));
		}

	rasterizer_set_target(_rasterizer_target_render_primary, 0, 0, FALSE, FALSE);
	IDirect3DDevice8_SetTexture(global_d3d_device, 2, NULL);
	/* around the mask: blur * (1 - colour) */
	if (x0 || y0)
	{
		IDirect3DDevice8_SetTexture(global_d3d_device, 0, NULL);
		scope_stage(1, &small_read[1][1]);
		memset(c, 0, sizeof(c));
		scope_place(c, 1, port_sx / small_by, port_sy / small_by, .5f / small_by, 0.f);
		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, c, VSH_CONSTANTS__TEXANIM_COUNT);
		memset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.PSConstant0[0] = pixel_shader.PSFinalCombinerConstant0 = (255 - (edge & 255)) * 0x10101;
		pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		if (filters)
		{	/* these depend on the mask's colour, which goes on: the mask is read here too, and what it darkens is up to the blending, as below */
			int n;

			rasterizer_set_texture_bitmap_data(0, mask);
			scope_stage(0, NULL);
			scope_place_mask(c, mask);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, c, VSH_CONSTANTS__TEXANIM_COUNT);
			memset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY);
			n = scope_filters(parameters, 1);
			pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(n, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ZERO);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		}
		rasterizer_set_pixel_shader(&pixel_shader);
		scope_draw_around(x0, y0);
	}
	/* the mask: ((1 - alpha) * picture + alpha * blur) * (1 - colour) */
	rasterizer_set_texture_bitmap_data(0, mask);
	scope_stage(0, NULL);
	scope_stage(1, &small_read[0][1]);
	IDirect3DDevice8_SetTexture(global_d3d_device, 2, NULL);
	memset(c, 0, sizeof(c));
	scope_place_mask(c, mask);
	scope_place(c, 1, port_sx * .5f, port_sy * .5f, .25f, 0.f);
	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, c, VSH_CONSTANTS__TEXANIM_COUNT);
	memset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY);
	pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY);
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_R0, PS_REGISTER_ZERO);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
	SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
	SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA); /* alpha is what is left of the picture */
	if (filters)
	{	/* Night vision is no mixture of the two pictures, the chip must read the sharp one. It reads and writes the same picture here: every dot
		   only itself, once, before it is written. ((1 - alpha) * picture + alpha * blur), the filters, * (1 - colour) */
		int n;

		rasterizer_set_target_as_texture(2, _rasterizer_target_render_primary, 0);
		scope_stage(2, NULL);
		SetTextureStageStateSmart(2, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		SetTextureStageStateSmart(2, D3DTSS_MINFILTER, D3DTEXF_POINT);
		scope_place(c, 2, port_sx, port_sy, .5f, 0.f);
		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, c, VSH_CONSTANTS__TEXANIM_COUNT);
		memset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE);
		pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		n = scope_filters(parameters, 1);
		pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(n, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ZERO);
	}
	rasterizer_set_pixel_shader(&pixel_shader);
	SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	scope_draw(x0, y0, 640 - x0, 480 - y0);
	IDirect3DDevice8_SetTexture(global_d3d_device, 1, NULL);
	IDirect3DDevice8_SetTexture(global_d3d_device, 2, NULL);
}
