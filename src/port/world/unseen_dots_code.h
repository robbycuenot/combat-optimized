/* see unseen_dots.h. Included by rasterizer_xbox_decals.c */
#include "port/world/unseen_dots.h"

static struct unseen_picture unseen_pictures[64];
static real unseen_radius[MAXIMUM_DECALS_PER_MAP];			/* around decal->position; 0: not known yet */
static long unseen_frame, unseen_work;
void unseen_forget(void) { memset(unseen_pictures, 0, sizeof unseen_pictures); memset(unseen_radius, 0, sizeof unseen_radius); }

/* Looks once at every pixel. NULL: cannot say */
struct unseen_picture const *unseen_picture(struct bitmap_data const *bitmap)
{
	struct unseen_picture *k; static int next; int i, first = ((unsigned long)bitmap >> 4) % NUMBEROF(unseen_pictures);

	for (i = 0; i < 8; i++)
	{
		k = unseen_pictures + (first + i) % NUMBEROF(unseen_pictures);
		if (!k->known || (k->bitmap == bitmap && k->pixels == bitmap->pixels_offset)) break;
	}
	if (i == 8) { k = unseen_pictures + (first + (next++ & 7)) % NUMBEROF(unseen_pictures); k->known = 0; }
	if (!k->known)
	{
		unsigned long const *h = (unsigned long const *)_texture_cache_bitmap_get_hardware_format((struct bitmap_data *)bitmap, TRUE, TRUE);
		unsigned long format, kind, column[256]; byte const *data; int w, h_, x, y, bit; unsigned long at;

		if (!h) return NULL;
		format = h[3]; kind = format >> 8 & 0xff; w = 1 << (format >> 20 & 15); h_ = 1 << (format >> 24 & 15);
		if (unseen_frame != render.frame_index) { unseen_frame = render.frame_index; unseen_work = 0; }
		if (unseen_work > 32768) return NULL;                       /* not too many in one picture */
		k->bitmap = bitmap; k->pixels = bitmap->pixels_offset; k->known = 1; k->pure = 0;
		/* alpha and brightness in one byte (AY8), a byte each (A8Y8), A8R8G8B8; flat, one size, both sides at most 256 */
		if ((kind != 0x01 && kind != 0x1a && kind != 0x06) || (format & 0xf0) != 0x20 || (format & 4) || (format >> 16 & 15) != 1 || w > 256 || h_ > 256) return k;
		unseen_work += w * h_; data = (byte const *)(0x80000000 | h[1]);
		/* the place of a pixel: the bits of x and y in turn, x first, and when one has no more, only the other's */
		{
			unsigned long row[256], b = 1, m, bx[8], by[8]; int nx = 0, ny = 0, empty_x0 = w, empty_x1 = 0, empty_y0 = h_, empty_y1 = 0, pure = 1;
			for (m = 1; m < (unsigned long)w || m < (unsigned long)h_; m <<= 1) { if (m < (unsigned long)w) { bx[nx++] = b; b <<= 1; } if (m < (unsigned long)h_) { by[ny++] = b; b <<= 1; } }
			for (x = 0; x < w; x++) for (column[x] = 0, bit = 0; bit < nx; bit++) if (x >> bit & 1) column[x] |= bx[bit];
			for (y = 0; y < h_; y++) for (row[y] = 0, bit = 0; bit < ny; bit++) if (y >> bit & 1) row[y] |= by[bit];
			for (y = 0; y < h_; y++) for (x = 0; x < w; x++)
			{
				at = row[y] | column[x];
				if (kind == 0x01) { if (!data[at]) continue; }
				else if (kind == 0x1a) { unsigned long v = ((unsigned short const *)data)[at]; if (!v) continue; if ((v & 0xff) > v >> 8) pure = 0; }
				else { unsigned long v = ((unsigned long const *)data)[at], a = v >> 24; if (!v) continue; if ((v & 0xff) > a || (v >> 8 & 0xff) > a || (v >> 16 & 0xff) > a) pure = 0; }
				if (x < empty_x0) empty_x0 = x; if (x >= empty_x1) empty_x1 = x + 1; if (y < empty_y0) empty_y0 = y; empty_y1 = y + 1;
			}
			k->x0 = empty_x0; k->x1 = empty_x1; k->y0 = empty_y0; k->y1 = empty_y1; k->pure = pure ? 2 : 1;		/* 1: only the box is known */
		}
	}
	return k;
}

/* Small textures only, so that they can be looked at every time: nothing is kept that could become wrong */
int unseen_solid(int stage)
{
	unsigned long const *h = *(unsigned long const **)(*(char **)0x192390 + 0xba0 + 4 * stage); unsigned long format, kind; int w, h_, levels, size = 0, i;

	if (!h) return FALSE;
	format = h[3]; kind = format >> 8 & 0xff;
	if (kind == 0x05 || kind == 0x07 || kind == 0x03) return TRUE;			/* no alpha at all */
	if (kind != 0x0c || (format & 0xf0) != 0x20 || (format & 4)) return FALSE;
	w = 1 << (format >> 20 & 15); h_ = 1 << (format >> 24 & 15); levels = format >> 16 & 15;
	for (i = 0; i < levels; i++) { size += (((w >> i) + 3) / 4 > 0 ? ((w >> i) + 3) / 4 : 1) * (((h_ >> i) + 3) / 4 > 0 ? ((h_ >> i) + 3) / 4 : 1); }
	if (size > 256) return FALSE;
	{	/* DXT1: a block can have empty pixels only if its first colour is not the greater one */
		unsigned long const *d = (unsigned long const *)(0x80000000 | h[1]);
		for (i = 0; i < size; i++, d += 2) if ((d[0] & 0xffff) <= d[0] >> 16) return FALSE;
	}
	return TRUE;
}

int unseen_sky(D3DPIXELSHADERDEF const *ps, int tested)
{
	int i, n = ps->PSCombinerCount & 15;

	if (UNSEEN(8) && !tested && ps->PSAlphaInputs[0] == 0x18200000 && (ps->PSAlphaOutputs[0] == 0xc00 || ps->PSAlphaOutputs[0] == 0xc0) && (ps->PSFinalCombinerInputsEFG >> 8 & 0xff) == 0x1c)
	{	/* alpha is that of the first texture, only passed on */
		for (i = 1; i < n; i++) if (!((ps->PSAlphaInputs[i] == 0x1c200000 && (ps->PSAlphaOutputs[i] == 0xc00 || ps->PSAlphaOutputs[i] == 0xc0)) || (!ps->PSAlphaInputs[i] && !ps->PSAlphaOutputs[i]))) break;
		if (i >= n && unseen_solid(0)) { SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE); return 1; }
	}
	if (UNSEEN(4) && !tested) { SetRenderStateSmart(D3DRS_ALPHAREF, 0); SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TRUE); return 2; }
	return 0;
}

/* Left, right, bottom, top and behind the eye: the view in the world */
static real unseen_side[5][4]; static boolean unseen_sides;
static void unseen_view(void)
{
	real m[3][4]; int i, j, k; static int const row[3] = { 0, 1, 3 };

	unseen_sides = UNSEEN(16) && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary;
	if (!unseen_sides) return;
	for (j = 0; j < 3; j++) for (i = 0; i < 4; i++)
	{
		m[j][i] = i == 3 ? global_window_parameters.frustum.projection_matrix[3][row[j]] : 0.f;
		for (k = 0; k < 3; k++) m[j][i] += global_window_parameters.frustum.projection_matrix[k][row[j]] * global_window_parameters.frustum.world_to_view.n[i][k];
	}
	for (i = 0; i < 5; i++)
	{
		real length;
		for (k = 0; k < 4; k++) unseen_side[i][k] = m[2][k] + (i == 4 ? 0.f : i & 1 ? -m[i >> 1][k] : m[i >> 1][k]);
		length = square_root(unseen_side[i][0] * unseen_side[i][0] + unseen_side[i][1] * unseen_side[i][1] + unseen_side[i][2] * unseen_side[i][2]);
		if (!(length > 1e-6f)) { unseen_sides = FALSE; return; }
		for (k = 0; k < 4; k++) unseen_side[i][k] /= length;
	}
}
static __inline boolean unseen_out_of_view(struct decal_datum const *decal, long decal_index, unsigned long offset)
{
	real *radius = unseen_radius + DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index), r; int i;

	if (!unseen_sides) return FALSE;
	if (*radius == 0.f)
	{
		struct decal_vertex const *v = (struct decal_vertex const *)((local_d3d_vertex_buffer->Data | 0x80000000) + offset); real most = 0.f;
		for (i = decal->quad_count * 4; i > 0; i--, v++)
		{
			real x = v->position.x - decal->position.x, y = v->position.y - decal->position.y, z = v->position.z - decal->position.z, d = x * x + y * y + z * z;
			if (!(d <= most)) most = d;
		}
		*radius = square_root(most) + .02f;							/* the rest is for rounding */
	}
	r = -*radius;
	for (i = 0; i < 5; i++) if (unseen_side[i][0] * decal->position.x + unseen_side[i][1] * decal->position.y + unseen_side[i][2] * decal->position.z + unseen_side[i][3] < r) return TRUE;
	return FALSE;
}
