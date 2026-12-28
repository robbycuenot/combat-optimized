/* see unseen_dots.h. Included by rasterizer_xbox_dynavobgeom.c: what a picture of the HUD does not change need not be drawn */
#include "port/world/unseen_dots.h"
#include "port/system/library.h"
static void unseen_window(long x0, long y0, long x1, long y1) /* both ends included */
{
	unsigned long *d = D3D_DEVICE, *p = D3D_START_PUSH(d);
	*p++ = CHIP_COMMAND(CHIP_WINDOW_HORIZONTAL, 1);
	*p++ = x0 | x1 << 16;
	*p++ = CHIP_COMMAND(CHIP_WINDOW_VERTICAL, 1);
	*p++ = y0 | y1 << 16;
	*d = (unsigned long)p;
}
/* to: corners to the picture, x * to[0] + to[1], y * to[2] + to[3], -1 to 1. Returns 0: draw as always, 1: draw and call unseen_window_end,
   2: nothing to draw */
static int unseen_quad(
	struct rasterizer_dynamic_screen_geometry_parameters const *parameters, struct dynamic_screen_vertex const *v, real const *to)
{
	struct unseen_picture const *k;
	real x0, x1, y0, y1, u, w, a, b;
	long q[4];
	int i;

	if (!UNSEEN(1 | 2) || parameters->meter_parameters || parameters->map[1] || port_quad_opaque || parameters->map_wrapped[0] ||
		parameters->map_anchor_screen[0] || parameters->map_offset[0] ||
		parameters->framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_multiply_add)
		return 0;
	if (UNSEEN(2) && !(v[0].color | v[1].color | v[2].color | v[3].color))
		return 2; /* black, alpha 0: adds nothing and takes nothing away */
	k = unseen_picture(parameters->map[0]);
	if (!k || !k->pure) return 0;
	if (UNSEEN(2) && k->x1 <= k->x0) return 2;
	if (UNSEEN(1) && k->pure == 2) SetTextureStageStateSmart(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE);
	if (!UNSEEN(2)) return 0;
	if (port_band_on || !port_full_window() || parameters->map_texture_scale[0].i != 1.f || parameters->map_texture_scale[0].j != 1.f ||
		parameters->map_scale[0].i != 1.f || parameters->map_scale[0].j != 1.f || v[0].position.x != v[3].position.x ||
		v[1].position.x != v[2].position.x || v[0].position.y != v[1].position.y || v[2].position.y != v[3].position.y ||
		v[0].texcoord.x != v[3].texcoord.x || v[1].texcoord.x != v[2].texcoord.x || v[0].texcoord.y != v[1].texcoord.y ||
		v[2].texcoord.y != v[3].texcoord.y || v[0].texcoord.x == v[1].texcoord.x || v[0].texcoord.y == v[2].texcoord.y)
		return 0;
	/* where the box is in the picture, a pixel of the texture more on each side for the filter, and two of the screen */
	u = (v[1].position.x - v[0].position.x) / (v[1].texcoord.x - v[0].texcoord.x);
	w = (v[2].position.y - v[0].position.y) / (v[2].texcoord.y - v[0].texcoord.y);
	/* clamped textures: beyond their edge the last pixels go on */
	a = k->x0 ? (k->x0 - 1.f) / parameters->map[0]->width : -1e3f;
	b = k->x1 < parameters->map[0]->width ? (k->x1 + 1.f) / parameters->map[0]->width : 1e3f;
	a = v[0].position.x + (a - v[0].texcoord.x) * u;
	b = v[0].position.x + (b - v[0].texcoord.x) * u;
	x0 = MIN(a, b);
	x1 = MAX(a, b);
	a = k->y0 ? (k->y0 - 1.f) / parameters->map[0]->height : -1e3f;
	b = k->y1 < parameters->map[0]->height ? (k->y1 + 1.f) / parameters->map[0]->height : 1e3f;
	a = v[0].position.y + (a - v[0].texcoord.y) * w;
	b = v[0].position.y + (b - v[0].texcoord.y) * w;
	y0 = MIN(a, b);
	y1 = MAX(a, b);
	x0 = MAX(x0, MIN(v[0].position.x, v[1].position.x));
	x1 = MIN(x1, MAX(v[0].position.x, v[1].position.x));
	y0 = MAX(y0, MIN(v[0].position.y, v[2].position.y));
	y1 = MIN(y1, MAX(v[0].position.y, v[2].position.y));
	if ((x1 - x0) * (y1 - y0) > .8f * (real)fabs((v[1].position.x - v[0].position.x) * (v[2].position.y - v[0].position.y)))
		return 0; /* not worth it */
	a = (x0 * to[0] + to[1] + 1.f) * .5f * PORT_OUT_W - 2.f;
	b = (x1 * to[0] + to[1] + 1.f) * .5f * PORT_OUT_W + 3.f;
	q[0] = (long)PIN(a, 0.f, PORT_OUT_W - 1.f);
	q[2] = (long)PIN(b, 0.f, PORT_OUT_W - 1.f);
	a = (1.f - (y0 * to[2] + to[3])) * .5f * PORT_OUT_H - 2.f;
	b = (1.f - (y1 * to[2] + to[3])) * .5f * PORT_OUT_H + 3.f;
	q[1] = (long)PIN(a, 0.f, PORT_OUT_H - 1.f);
	q[3] = (long)PIN(b, 0.f, PORT_OUT_H - 1.f);
	for (i = 0; i < 2; i++)
		if (q[i] > q[i + 2]) return 0;
	unseen_window(q[0], q[1], q[2], q[3]);
	return 1;
}
