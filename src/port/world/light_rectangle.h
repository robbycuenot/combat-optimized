/* Light and shadow passes draw whole triangles of the level, of which only the part inside a box changes any pixel (outside it the alpha test
   rejects them). Tell the graphics chip the rectangle around that box, so that it does not shade the rest. Included by rasterizer_xbox.c. */
static int port_clipped; static long port_light_place[4]; int lamp_ready; float lamp_rect[4];		/* lamp_ready: port_left and lamp_rect hold the shape of the light or shadow that comes next (light_triangles.h); 2: may be cut into slices */
/* Film scenes have black bars at the top and the bottom, drawn last. What lies under them need not be drawn, except at the very sides: the bars leave the
   picture's last column free. So there are three rectangles: between the bars, and a strip at either side. port_band: first and last line between the bars */
static long port_band[2]; int port_band_on;
static void port_window_clip(long x0, long y0, long x1, long y1)
{
	if (port_band_on)
	{
		unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
		long top = MAX(y0, port_band[0] >> port_block), bottom = MIN(y1, port_band[1] >> port_block), side = port_block ? 0 : 1, right = (PORT_OUT_W >> port_block) - 1 - side;
		*p++ = 0xc02c0; *p++ = top <= bottom ? x0 | x1 << 16 : 0; *p++ = x0 <= side ? x0 | MIN(x1, side) << 16 : 0; *p++ = x1 >= right ? MAX(x0, right) | x1 << 16 : 0;
		*p++ = 0xc02e0; *p++ = top <= bottom ? top | bottom << 16 : 0; *p++ = x0 <= side ? y0 | y1 << 16 : 0; *p++ = x1 >= right ? y0 | y1 << 16 : 0;
		*d = (unsigned long)p;
		return;
	}
	unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
	*p++ = 0x402c0; *p++ = x0 | x1 << 16;                                        /* both ends included */
	*p++ = 0x402e0; *p++ = y0 | y1 << 16;
	*d = (unsigned long)p;
}
/* With the eye inside the box the rectangle around it is the whole picture. Then look at the triangles that are about to be drawn: what is left of each
   inside the box and in view. The corners come from structure_render.c, which sets these for as long as only those triangles are drawn. */
#define PORT_PIN(v, m) ((v) <= 0.f ? 0 : (v) >= (float)((m) - 1) ? (m) - 1 : (long)(v))
enum { PORT_LEFT = 768 };
float port_left[PORT_LEFT][2]; unsigned char port_left_last[PORT_LEFT]; int port_left_count;		/* what is left of the triangles: corners in the picture, last: the shape ends here */
int (*port_clip_corners)(long index, real_point3d *corner); long port_clip_count;
static int port_tight_clip(float const m[3][4], real_point3d const *centre, real_vector3d const *a, real_vector3d const *b, real_vector3d const *c, float r, float u0, float u1, float *rect)
{	/* m: world to x, y, w. FALSE: cannot say. rect: x0 y0 x1 y1, x0 > x1: nothing */
	/* the numbers kept for a corner: s t u x y w; the 11 sides: sign * number + k * w + constant >= 0 */
	static signed char const side[11][3] = { {0,1,0}, {0,-1,0}, {1,1,0}, {1,-1,0}, {2,1,0}, {2,-1,0}, {5,1,0}, {3,1,1}, {3,-1,1}, {4,1,1}, {4,-1,1} };
	float const add[11] = { r, r, r, r, -u0, u1, -.004f, 0.f, 0.f, 0.f, 0.f };
	long index;

	rect[0] = rect[1] = 1e9f; rect[2] = rect[3] = -1e9f; port_left_count = 0;
	for (index = 0; index < port_clip_count; index++)
	{
		real_point3d corner[3]; float v[2][16][6], d[16]; int i, j, count = 3, from = 0, p;
		if (!port_clip_corners(index, corner)) return 0;
		for (i = 0; i < 3; i++)
		{
			float x = corner[i].x - centre->x, y = corner[i].y - centre->y, z = corner[i].z - centre->z, *o = v[0][i];
			o[0] = x * a->i + y * a->j + z * a->k; o[1] = x * b->i + y * b->j + z * b->k; o[2] = x * c->i + y * c->j + z * c->k;
			for (j = 0; j < 3; j++) o[3 + j] = corner[i].x * m[j][0] + corner[i].y * m[j][1] + corner[i].z * m[j][2] + m[j][3];
		}
		for (p = 0; p < 11 && count; p++)
		{
			int in = 0, n = 0; float (*q)[6] = v[from], (*o)[6] = v[from ^ 1];
			for (i = 0; i < count; i++) { d[i] = side[p][1] * q[i][side[p][0]] + side[p][2] * q[i][5] + add[p]; in += d[i] >= 0.f; }
			if (in == count) continue;
			if (!in) { count = 0; break; }
			for (i = 0; i < count; i++)
			{
				int k = i + 1 == count ? 0 : i + 1;
				if (d[i] >= 0.f) { for (j = 0; j < 6; j++) o[n][j] = q[i][j]; n++; }
				if ((d[i] >= 0.f) != (d[k] >= 0.f)) { float f = d[i] / (d[i] - d[k]); for (j = 0; j < 6; j++) o[n][j] = q[i][j] + (q[k][j] - q[i][j]) * f; n++; }
			}
			count = n; from ^= 1;
		}
		if (port_left_count >= 0 && port_left_count + count > PORT_LEFT) port_left_count = -1;		/* too many: only the rectangle */
		for (i = 0; i < count; i++)
		{
			float x = v[from][i][3] / v[from][i][5], y = v[from][i][4] / v[from][i][5];
			if (x < rect[0]) rect[0] = x; if (y < rect[1]) rect[1] = y; if (x > rect[2]) rect[2] = x; if (y > rect[3]) rect[3] = y;
			if (port_left_count >= 0) { port_left[port_left_count][0] = x; port_left[port_left_count][1] = y; port_left_last[port_left_count++] = i == count - 1; }
		}
	}
	return 1;
}
static void port_window_slices_end(void)		/* the other seven back to what they normally are: one pixel in the corner */
{
	unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d); int k;
	*p++ = 0x1c02c4; for (k = 0; k < 7; k++) *p++ = 0;
	*p++ = 0x1c02e4; for (k = 0; k < 7; k++) *p++ = 0;
	*d = (unsigned long)p;
}
/* The chip has eight such rectangles and draws what is inside any of them: slices from top to bottom, each as wide as what is left there */
static int port_window_slices(long const *q, long w, long h)
{
	unsigned long *d, *p; long x0[8], x1[8], y[9], area = 0; int i, k, first = 0;
	if (port_band_on || port_left_count <= 0 || q[3] - q[1] < 63) return 0;
	for (k = 0; k < 9; k++) y[k] = q[1] + (q[3] + 1 - q[1]) * k / 8;
	{
		float top[8], bottom[8], a[8], b[8];
		for (k = 0; k < 8; k++) { top[k] = 1.f - 2.f * (y[k] - 3) / h; bottom[k] = 1.f - 2.f * (y[k + 1] + 3) / h; a[k] = 1e9f; b[k] = -1e9f; }
		for (i = 0; i < port_left_count; i++)
		{
			float const *s = port_left[i], *e = port_left[port_left_last[i] ? first : i + 1]; float low = MIN(s[1], e[1]), high = MAX(s[1], e[1]), t = high > low ? (e[0] - s[0]) / (e[1] - s[1]) : 0.f;
			if (port_left_last[i]) first = i + 1;
			for (k = 0; k < 8 && low <= top[k]; k++)
			{
				float u = s[0], v = e[0];
				if (high < bottom[k]) continue;
				if (s[1] > top[k]) u = s[0] + (top[k] - s[1]) * t; else if (s[1] < bottom[k]) u = s[0] + (bottom[k] - s[1]) * t;
				if (e[1] > top[k]) v = s[0] + (top[k] - s[1]) * t; else if (e[1] < bottom[k]) v = s[0] + (bottom[k] - s[1]) * t;
				if (u < a[k]) a[k] = u; if (v < a[k]) a[k] = v; if (u > b[k]) b[k] = u; if (v > b[k]) b[k] = v;
			}
		}
		for (k = 0; k < 8; k++)
		{
			x0[k] = x1[k] = -1;
			if (a[k] <= b[k]) { x0[k] = MAX(q[0], PORT_PIN((a[k] + 1.f) * .5f * w - 3.f, w)); x1[k] = MIN(q[2], PORT_PIN((b[k] + 1.f) * .5f * w + 4.f, w)); if (x1[k] < x0[k]) x0[k] = -1; else area += (x1[k] - x0[k] + 1) * (y[k + 1] - y[k]); }
		}
	}
	if (area * 10 > (q[2] - q[0] + 1) * (q[3] - q[1] + 1) * 9) return 0;
	d = *(unsigned long **)0x192390; p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
	*p++ = 0x2002c0; for (k = 0; k < 8; k++) *p++ = x0[k] < 0 ? 0 : x0[k] | x1[k] << 16;
	*p++ = 0x2002e0; for (k = 0; k < 8; k++) *p++ = x0[k] < 0 ? 0 : y[k] | (y[k + 1] - 1) << 16;
	*d = (unsigned long)p;
	return 1;
}
/* the first and last dot of this player's window, as in rasterizer_set_target */
static void port_window_place(long *q)
{
	rectangle2d const *b = &global_window_parameters.camera.viewport_bounds;
	q[0] = b->x0 * PORT_OUT_W / 640; q[1] = b->y0 * PORT_OUT_H / 480;
	q[2] = q[0] + (b->x1 - b->x0) * PORT_OUT_W / 640 - 1; q[3] = q[1] + (b->y1 - b->y0) * PORT_OUT_H / 480 - 1;
}
/* the box: centre + s * a + t * b + u * c with s, t from -r to r and u from u0 to u1 */
void port_box_clip(real_point3d const *centre, real_vector3d const *a, real_vector3d const *b, real_vector3d const *c, float r, float u0, float u1)
{
	float v[8][3], n[4], x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, near_w = .004f; long own[4]; int whole, i, j, k, any = 0, ready = lamp_ready; long w, h, q[4];

	lamp_ready = 0;

	if (!(whole = port_full_window()) && !(WINDOW_SAVING(32) && port_player_window())) return;
	for (i = 0; i < 8; i++)
	{
		float s = i & 1 ? r : -r, t = i & 2 ? r : -r, u = i & 4 ? u1 : u0, e[3]; static int const row[3] = { 0, 1, 3 };
		e[0] = centre->x + s * a->i + t * b->i + u * c->i; e[1] = centre->y + s * a->j + t * b->j + u * c->j; e[2] = centre->z + s * a->k + t * b->k + u * c->k;
		for (j = 0; j < 3; j++) n[j] = global_window_parameters.frustum.world_to_view.n[0][j] * e[0] + global_window_parameters.frustum.world_to_view.n[1][j] * e[1] +
			global_window_parameters.frustum.world_to_view.n[2][j] * e[2] + global_window_parameters.frustum.world_to_view.n[3][j];
		for (j = 0; j < 3; j++) { v[i][j] = global_window_parameters.frustum.projection_matrix[3][row[j]]; for (k = 0; k < 3; k++) v[i][j] += global_window_parameters.frustum.projection_matrix[k][row[j]] * n[k]; }
	}
	for (i = 0; i < 8; i++) for (j = 0; j < 4; j++)
	{	/* every corner in front of the eye, and where the edges come out from behind it */
		float *p = v[i], *o, x, y, f, g;
		if (j == 3) { if (p[2] < near_w) continue; x = p[0]; y = p[1]; g = p[2]; }
		else
		{
			if (i >> j & 1) continue;
			o = v[i | 1 << j];
			if ((p[2] < near_w) == (o[2] < near_w)) continue;
			f = (near_w - p[2]) / (o[2] - p[2]); x = p[0] + (o[0] - p[0]) * f; y = p[1] + (o[1] - p[1]) * f; g = near_w;
		}
		x /= g; y /= g; any = 1;
		if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
	}
	port_window_place(own); w = (own[2] + 1) >> port_block; h = (own[3] + 1) >> port_block; if (!ready) port_left_count = 0;		/* split screen has no blocks */
	w -= own[0]; h -= own[1];
	if (ready)
	{
		if (lamp_rect[0] > lamp_rect[2]) any = 0;
		else { x0 = MAX(x0, lamp_rect[0]); y0 = MAX(y0, lamp_rect[1]); x1 = MIN(x1, lamp_rect[2]); y1 = MIN(y1, lamp_rect[3]); }
	}
	else if (any && port_opt[O_tight_light_rectangles] && PORT_OUT_H > 540 && port_clip_corners && (PIN(x1, -1.f, 1.f) - PIN(x0, -1.f, 1.f)) * (PIN(y1, -1.f, 1.f) - PIN(y0, -1.f, 1.f)) > .8f)		/* a fifth of the picture */
	{
		float m[3][4], rect[4]; static int const row[3] = { 0, 1, 3 };
		for (j = 0; j < 3; j++) for (i = 0; i < 4; i++)
		{
			m[j][i] = i == 3 ? global_window_parameters.frustum.projection_matrix[3][row[j]] : 0.f;
			for (k = 0; k < 3; k++) m[j][i] += global_window_parameters.frustum.projection_matrix[k][row[j]] * global_window_parameters.frustum.world_to_view.n[i][k];
		}
		if (port_tight_clip(m, centre, a, b, c, r, u0, u1, rect))
		{
			if (rect[0] > rect[2]) any = 0;
			else { x0 = MAX(x0, rect[0]); y0 = MAX(y0, rect[1]); x1 = MIN(x1, rect[2]); y1 = MIN(y1, rect[3]); }
		}
	}
	if (!any) x0 = y0 = x1 = y1 = -2.f;
	/* two pixels to spare on every side */
	q[0] = PORT_PIN((x0 + 1.f) * .5f * w - 2.f, w); q[2] = PORT_PIN((x1 + 1.f) * .5f * w + 3.f, w);
	q[1] = PORT_PIN((1.f - y1) * .5f * h - 2.f, h); q[3] = PORT_PIN((1.f - y0) * .5f * h + 3.f, h);
	if (q[0] > q[2] || q[1] > q[3]) { any = 0; q[0] = q[1] = q[2] = q[3] = 0; }		/* the shape lies beside the box: nothing. Never send the chip a rectangle that ends before it begins */
	port_light_place[0] = q[0] + own[0]; port_light_place[1] = q[1] + own[1]; port_light_place[2] = q[2] + own[0]; port_light_place[3] = q[3] + own[1];
	if (!port_clipped && !q[0] && !q[1] && q[2] == w - 1 && q[3] == h - 1) return;
	if (whole && (ready ? ready == 2 : port_opt[O_tight_light_rectangles] >= 2) && any && port_window_slices(q, w, h)) { port_clipped = 2; return; }
	if (port_clipped == 2) port_window_slices_end();
	port_window_clip(q[0] + own[0], q[1] + own[1], q[2] + own[0], q[3] + own[1]); port_clipped = 1;
}
/* option light_parts: smaller rectangles inside the light's for one material. NULL: the light's again */
static int port_part_many;
static int port_part_place(float const *rect, long *q)
{
	long const *a = port_light_place; long w = PORT_OUT_W >> port_block, h = PORT_OUT_H >> port_block;

	q[0] = MAX(a[0], PORT_PIN((rect[0] + 1.f) * .5f * w - 2.f, w)); q[2] = MIN(a[2], PORT_PIN((rect[2] + 1.f) * .5f * w + 3.f, w));
	q[1] = MAX(a[1], PORT_PIN((1.f - rect[3]) * .5f * h - 2.f, h)); q[3] = MIN(a[3], PORT_PIN((1.f - rect[1]) * .5f * h + 3.f, h));
	if (q[0] <= q[2] && q[1] <= q[3]) return 1;
	q[0] = q[1] = q[2] = q[3] = 0; return 0;
}
__attribute__((noinline)) void port_part_clip(float (*rect)[4], int count)
{
	long q[8][4]; int i, j, n = 0;

	if (port_clipped == 2) return;
	if (!rect) memcpy(q[0], port_light_place, sizeof q[0]);
	else for (i = 0; i < count; i++) n += port_part_place(rect[i], q[n]);
	if (port_band_on) for (i = 1; i < n; i++) for (j = 0; j < 4; j++) q[0][j] = j < 2 ? MIN(q[0][j], q[i][j]) : MAX(q[0][j], q[i][j]);
	if (n > 1 && !port_band_on)
	{
		unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
		*p++ = 0x2002c0; for (i = 0; i < 8; i++) *p++ = i < n ? q[i][0] | q[i][2] << 16 : 0;
		*p++ = 0x2002e0; for (i = 0; i < 8; i++) *p++ = i < n ? q[i][1] | q[i][3] << 16 : 0;
		*d = (unsigned long)p; port_part_many = 1;
	}
	else
	{
		if (port_part_many) { port_window_slices_end(); port_part_many = 0; }
		port_window_clip(q[0][0], q[0][1], q[0][2], q[0][3]);
	}
	port_clipped = 1;
}
void port_box_clip_end(void)
{
	if (port_clipped == 2) port_window_slices_end();
	if (port_clipped) { long own[4]; port_window_place(own); port_window_clip(own[0], own[1], ((own[2] + 1) >> port_block) - 1, ((own[3] + 1) >> port_block) - 1); port_clipped = 0; }
}
void port_band_again(void) { if (port_band_on) port_window_clip(0, 0, (PORT_OUT_W >> port_block) - 1, (PORT_OUT_H >> port_block) - 1); }		/* a new viewport has set its own rectangle */
/* top, bottom: where the bars end and begin, in 480 lines */
void port_band_begin(long top, long bottom)
{
	if (port_band_on || !port_full_window() || top <= 1 || bottom >= 479 || top >= bottom) return;
	port_band[0] = MAX(0, top * PORT_OUT_H / 480 - 2); port_band[1] = MIN(PORT_OUT_H - 1, bottom * PORT_OUT_H / 480 + 2);
	port_band_on = 1; port_band_again();
}
void port_band_end(void)
{
	if (!port_band_on) return;
	port_band_on = 0; port_window_slices_end(); port_window_clip(0, 0, (PORT_OUT_W >> port_block) - 1, (PORT_OUT_H >> port_block) - 1);
}
/* The stand-ins for missing maps are pictures of one colour, so a constant can take their place. Make sure that they are what is expected. usage: 0 black, 1 white, 2 grey (detail), 3 straight up (bump) */
int port_plain_map(int usage)
{
	static unsigned long const colour[4] = { 0, 0xffffffff, 0xff808080, 0xff8080ff }; static signed char known[4] = { -1, -1, -1, -1 };

	{ extern int port_tags_changed; static int tags; if (tags != port_tags_changed) { tags = port_tags_changed; known[0] = known[1] = known[2] = known[3] = -1; } }
	if (known[usage] < 0)
	{
		struct bitmap_data *b = bitmap_group_try_and_get_bitmap(global_rasterizer_data->default_textures[_bitmap_type_2d].index, usage);
		unsigned long *h = b ? (unsigned long *)_texture_cache_bitmap_get_hardware_format(b, TRUE, TRUE) : 0, *d; int i;

		known[usage] = h && ((h[3] & 0xff00) == 0x0700 || (h[3] & 0xff00) == 0x0600);            /* X8R8G8B8, A8R8G8B8 */
		if (known[usage]) for (d = (unsigned long *)(0x80000000 | h[1]), i = b->width * b->height; i--; d++) if (*d != colour[usage]) known[usage] = 0;
	}
	return known[usage];
}
