/* The menu's coloured pictures (logo, words, headers) redrawn at the size they have on the screen, as sharp_shapes.h does with the HUD's
   shapes. From the pictures of the player's own maps, on the console. A new pixel is looked at in 2x2 places, with a cubic filter; where
   the least and the most of the 3x3 neighbours are far apart the edge between them is made steep, where they are near (a glow, a shade) it
   is left alone. Colours are taken times their alpha. In strips of 128 dots; one register holds the four parts of a colour. */
typedef float menu_sharp_v4 __attribute__((vector_size(16)));
enum { MENU_SHARP_STRIP = 128, MENU_SHARP_EDGE = 3, MENU_SHARP_COLUMNS = MENU_SHARP_STRIP + 2 * MENU_SHARP_EDGE };
struct menu_sharp_job {
	unsigned char const *data;
	int w, h, five; /* DXT3, or DXT5 */
	int x0, y0, x1, y1; /* what is not empty; x0 and y0 are multiples of 8 */
	int num, den; /* the scale: 3/2 or 9/8 */
	int out_w, out_h, strip, row;
};
static menu_sharp_v4 menu_sharp_lines[4][MENU_SHARP_COLUMNS], menu_sharp_v[MENU_SHARP_COLUMNS], menu_sharp_lo[MENU_SHARP_COLUMNS],
	menu_sharp_hi[MENU_SHARP_COLUMNS], menu_sharp_sum[MENU_SHARP_STRIP * 3 / 2];
static int menu_sharp_kept[4];
#define MENU_SHARP_MIN __builtin_ia32_minps
#define MENU_SHARP_MAX __builtin_ia32_maxps
#define MENU_SHARP_ALL(f) ((menu_sharp_v4){ f, f, f, f })
static int menu_sharp_block_empty(struct menu_sharp_job const *j, unsigned char const *b)
{
	int i;
	if (!j->five)
	{
		for (i = 0; i < 8; i++)
			if (b[i]) return 0;
		return 1;
	}
	{
		int nothing = (b[0] == 0) | (b[1] == 0) << 1, half;
		if (b[0] <= b[1]) nothing |= 1 << 6 | (b[0] == 0 && b[1] == 0 ? 0x3c : 0); /* the codes that mean alpha 0 */
		if (!nothing) return 0;
		for (half = 0; half < 2; half++)
		{
			unsigned n = b[2 + half * 3] | b[3 + half * 3] << 8 | b[4 + half * 3] << 16;
			for (i = 0; i < 8; i++, n >>= 3)
				if (!(nothing >> (n & 7) & 1)) return 0;
		}
	}
	return 1;
}
/* FALSE: an empty picture */
static int menu_sharp_begin(struct menu_sharp_job *j)
{
	int x, y, bw = j->w / 4, bh = j->h / 4, a = bw, b = 0, c = bh, d = 0;
	for (y = 0; y < bh; y++)
		for (x = 0; x < bw; x++)
			if (!menu_sharp_block_empty(j, j->data + (y * bw + x) * 16))
			{
				if (x < a) a = x;
				if (x >= b) b = x + 1;
				if (y < c) c = y;
				if (y >= d) d = y + 1;
			}
	if (b <= a) return 0;
	j->x0 = (a * 4 - 1 < 0 ? 0 : a * 4 - 1) & ~7;
	j->y0 = (c * 4 - 1 < 0 ? 0 : c * 4 - 1) & ~7;
	j->x1 = b * 4 + 1 + 7 & ~7;
	j->y1 = d * 4 + 1 + 7 & ~7;
	if (j->x1 > j->w) j->x1 = j->w;
	if (j->y1 > j->h) j->y1 = j->h;
	j->out_w = ((j->x1 - j->x0) * j->num + j->den - 1) / j->den;
	j->out_h = ((j->y1 - j->y0) * j->num + j->den - 1) / j->den;
	j->strip = j->row = 0;
	for (y = 0; y < 4; y++) menu_sharp_kept[y] = -9;
	return 1;
}
static menu_sharp_v4 const *menu_sharp_line(struct menu_sharp_job const *j, int left, int y)
{
	int k = y & 3, i, last = -1, c;
	menu_sharp_v4 *to = menu_sharp_lines[k];
	int alpha[4];
	unsigned color[4];
	if (menu_sharp_kept[k] == y) return to;
	menu_sharp_kept[k] = y;
	if (y < 0) y = 0;
	if (y >= j->h) y = j->h - 1;
	for (i = 0; i < MENU_SHARP_COLUMNS; i++)
	{
		int x = left + i, a;
		float f;
		x = x < 0 ? 0 : x >= j->w ? j->w - 1 : x;
		if (x >> 2 != last)
		{
			unsigned char const *b = j->data + ((y >> 2) * (j->w >> 2) + (x >> 2)) * 16;
			int c0 = b[8] | b[9] << 8, c1 = b[10] | b[11] << 8, r0, g0, b0, r1, g1, b1, bits = b[12 + (y & 3)];
			unsigned p[4];
			last = x >> 2;
			if (!j->five)
				for (c = 0; c < 4; c++) alpha[c] = (b[(y & 3) * 2 + (c >> 1)] >> (c & 1) * 4 & 15) * 17;
			else
			{
				int at = (y & 3) * 12, a0 = b[0], a1 = b[1];
				unsigned n = (at < 24 ? b[2] | b[3] << 8 | b[4] << 16 : b[5] | b[6] << 8 | b[7] << 16) >> at % 24;
				for (c = 0; c < 4; c++, n >>= 3)
				{
					int q = n & 7;
					alpha[c] = q == 0 ? a0
						: q == 1      ? a1
						: a0 > a1     ? ((8 - q) * a0 + (q - 1) * a1) / 7
						: q == 6      ? 0
						: q == 7      ? 255
									  : ((6 - q) * a0 + (q - 1) * a1) / 5;
				}
			}
			r0 = c0 >> 11;
			r0 = r0 << 3 | r0 >> 2;
			g0 = c0 >> 5 & 63;
			g0 = g0 << 2 | g0 >> 4;
			b0 = c0 & 31;
			b0 = b0 << 3 | b0 >> 2;
			r1 = c1 >> 11;
			r1 = r1 << 3 | r1 >> 2;
			g1 = c1 >> 5 & 63;
			g1 = g1 << 2 | g1 >> 4;
			b1 = c1 & 31;
			b1 = b1 << 3 | b1 >> 2;
			p[0] = r0 << 16 | g0 << 8 | b0;
			p[1] = r1 << 16 | g1 << 8 | b1;
			p[2] = (2 * r0 + r1) / 3 << 16 | (2 * g0 + g1) / 3 << 8 | (2 * b0 + b1) / 3;
			p[3] = (r0 + 2 * r1) / 3 << 16 | (g0 + 2 * g1) / 3 << 8 | (b0 + 2 * b1) / 3;
			for (c = 0; c < 4; c++) color[c] = p[bits >> c * 2 & 3];
		}
		a = alpha[x & 3];
		f = a * (1.f / 255.f);
		to[i] = (menu_sharp_v4){ (color[x & 3] & 255) * f, (color[x & 3] >> 8 & 255) * f, (color[x & 3] >> 16) * f, (float)a };
	}
	return to;
}
static void menu_sharp_cubic(float f, float *c)
{
	c[0] = ((-.5f * f + 1.f) * f - .5f) * f;
	c[1] = (1.5f * f - 2.5f) * f * f + 1.f;
	c[2] = ((-1.5f * f + 2.f) * f + .5f) * f;
	c[3] = (.5f * f - .5f) * f * f;
}
/* one row of one strip; to: B G R A; returns how many pixels from *x on. *x < 0 afterwards: that was the last */
static int menu_sharp_row(struct menu_sharp_job *j, int *x, int *y, unsigned char *to)
{
	int left = j->x0 + j->strip * MENU_SHARP_STRIP, used = j->x1 - left > MENU_SHARP_STRIP ? MENU_SHARP_STRIP : j->x1 - left,
		n = (used * j->num + j->den - 1) / j->den, i, s, c, phases = j->num == 3 ? 3 : 9;
	float const step = .5f * j->den / j->num;
	static menu_sharp_v4 cx[9][4], at[9];
	static int phase_of;
	menu_sharp_v4 zero = MENU_SHARP_ALL(0.f), most = MENU_SHARP_ALL(255.f), one = MENU_SHARP_ALL(1.f), half = MENU_SHARP_ALL(.5f);

	if (phase_of != phases)
		for (phase_of = phases, i = 0; i < phases; i++)
		{
			float u = (i + .5f) * step - .5f + MENU_SHARP_EDGE, f = u - (int)u, q[4];
			menu_sharp_cubic(f, q);
			for (c = 0; c < 4; c++) cx[i][c] = MENU_SHARP_ALL(q[c]);
			at[i] = MENU_SHARP_ALL(f);
		}
	*x = j->strip * (MENU_SHARP_STRIP * j->num / j->den);
	*y = j->row;
	for (i = 0; i < n; i++) menu_sharp_sum[i] = zero;
	for (s = 0; s < 2; s++)
	{
		float v = j->y0 + (j->row * 2 + s + .5f) * step - .5f, q[4];
		int iy = (int)(v + 8.f) - 8, phase = 0;
		menu_sharp_v4 const *r[4];
		menu_sharp_v4 fy = MENU_SHARP_ALL(v - iy), c0, c1, c2, c3;
		menu_sharp_cubic(v - iy, q);
		c0 = MENU_SHARP_ALL(q[0]);
		c1 = MENU_SHARP_ALL(q[1]);
		c2 = MENU_SHARP_ALL(q[2]);
		c3 = MENU_SHARP_ALL(q[3]);
		for (i = 0; i < 4; i++) r[i] = menu_sharp_line(j, left - MENU_SHARP_EDGE, iy - 1 + i);
		{
			menu_sharp_v4 a0, b0, a1, b1, a2, b2, d0, e0, d1, e1, d2,
				e2; /* least and most of a column of three, for the upper and the lower dot */
#define MENU_SHARP_COLUMN(i, a, b, d, e) \
	{ \
		menu_sharp_v4 l = MENU_SHARP_MIN(r[1][i], r[2][i]), m = MENU_SHARP_MAX(r[1][i], r[2][i]); \
		a = MENU_SHARP_MIN(l, r[0][i]); \
		b = MENU_SHARP_MAX(m, r[0][i]); \
		d = MENU_SHARP_MIN(l, r[3][i]); \
		e = MENU_SHARP_MAX(m, r[3][i]); \
	}
			MENU_SHARP_COLUMN(0, a0, b0, d0, e0) MENU_SHARP_COLUMN(1, a1, b1, d1, e1) for (i = 1; i < used + 2 * MENU_SHARP_EDGE - 1; i++)
			{
				menu_sharp_v4 l, m, k;
				MENU_SHARP_COLUMN(i + 1, a2, b2, d2, e2)
				l = MENU_SHARP_MIN(MENU_SHARP_MIN(a0, a1), a2);
				k = MENU_SHARP_MIN(MENU_SHARP_MIN(d0, d1), d2);
				menu_sharp_lo[i] = l + (k - l) * fy;
				m = MENU_SHARP_MAX(MENU_SHARP_MAX(b0, b1), b2);
				k = MENU_SHARP_MAX(MENU_SHARP_MAX(e0, e1), e2);
				menu_sharp_hi[i] = m + (k - m) * fy;
				menu_sharp_v[i] = r[0][i] * c0 + r[1][i] * c1 + r[2][i] * c2 + r[3][i] * c3;
				a0 = a1;
				a1 = a2;
				b0 = b1;
				b1 = b2;
				d0 = d1;
				d1 = d2;
				e0 = e1;
				e1 = e2;
			}
		}
		{
			menu_sharp_v4 *sum = menu_sharp_sum;
			int turn = phases * j->den / (2 * j->num) /* dots on after all phases: 1 or 4 */, k, from = 0, base[9];
			for (k = 0; k < phases; k++) base[k] = (int)((k + .5f) * step - .5f + MENU_SHARP_EDGE);
			for (i = 0; i < n * 2; i++)
			{
				int k = from + base[phase];
				menu_sharp_v4 *w = cx[phase], f = at[phase], a, b, t, g;
				a = menu_sharp_lo[k] + (menu_sharp_lo[k + 1] - menu_sharp_lo[k]) * f;
				b = menu_sharp_hi[k] + (menu_sharp_hi[k + 1] - menu_sharp_hi[k]) * f - a;
				t = menu_sharp_v[k - 1] * w[0] + menu_sharp_v[k] * w[1] + menu_sharp_v[k + 1] * w[2] + menu_sharp_v[k + 2] * w[3];
				/* from the middle of least and most, 1 to 2.5 times as far: 1 to a difference of 24, 2.5 from 72 on */
				g = one +
					MENU_SHARP_MIN(MENU_SHARP_MAX((b - MENU_SHARP_ALL(24.f)) * MENU_SHARP_ALL(1.f / 48.f), zero), one) *
						MENU_SHARP_ALL(1.5f);
				f = b * half;
				t = (t - a - f) * g + f;
				t = a + MENU_SHARP_MIN(MENU_SHARP_MAX(t, zero), b);
				sum[i >> 1] += t;
				if (++phase == phases)
				{
					phase = 0;
					from += turn;
				}
			}
		}
	}
	for (i = 0; i < n; i++, to += 4)
	{
		menu_sharp_v4 t = MENU_SHARP_MIN(MENU_SHARP_MAX(menu_sharp_sum[i] * MENU_SHARP_ALL(.25f), zero), most);
		float a = t[3];
		if (a < .5f)
		{
			to[0] = to[1] = to[2] = to[3] = 0;
			continue;
		}
		t = MENU_SHARP_MIN(t * MENU_SHARP_ALL(255.f / a), most);
		to[0] = (int)(t[0] + .5f);
		to[1] = (int)(t[1] + .5f);
		to[2] = (int)(t[2] + .5f);
		to[3] = (int)(a + .5f);
	}
	if (++j->row == j->out_h)
	{
		j->row = 0;
		j->strip++;
		for (i = 0; i < 4; i++) menu_sharp_kept[i] = -9;
	}
	return n;
}
static int menu_sharp_done(struct menu_sharp_job const *j) { return j->x0 + j->strip * MENU_SHARP_STRIP >= j->x1; }
