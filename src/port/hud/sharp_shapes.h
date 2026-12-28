/* Sharp HUD at 540 and 720 lines: the shapes of the HUD's pictures redrawn at the size they have on the screen, on the console, from the
   pictures of the player's own maps. A picture's soft edges say where its outline runs. Between the least and the most of its 3x3
   neighbours the edge is made steep, looked at in 4x4 places of each new pixel, and averaged. */
enum { HUD_SHARP_SUB = 4, HUD_SHARP_WIDEST = 256, HUD_SHARP_KEPT = 8 };
struct hud_sharp_job {
	int w, h, channels; /* the source; bytes of a pixel: 1 shape and brightness in one, 2 brightness, shape */
	int meter; /* brightness is an order of filling: taken from one dot, never mixed */
	int x0, y0, x1, y1; /* what is not empty, and one more all around */
	int out_w, out_h;
	float scale;
	void (*line)(struct hud_sharp_job *, int y, unsigned char *to); /* w * channels bytes */
	void *from;
	int kept[HUD_SHARP_KEPT];
	unsigned char lines[HUD_SHARP_KEPT][HUD_SHARP_WIDEST * 2];
};
static void hud_sharp_begin(struct hud_sharp_job *j)
{
	int i;
	for (i = 0; i < HUD_SHARP_KEPT; i++) j->kept[i] = -9;
	j->out_w = (int)((j->x1 - j->x0) * j->scale + .999f);
	j->out_h = (int)((j->y1 - j->y0) * j->scale + .999f);
}
static unsigned char const *hud_sharp_line(struct hud_sharp_job *j, int y)
{
	int k;
	if (y < 0) y = 0;
	if (y >= j->h) y = j->h - 1;
	k = y & HUD_SHARP_KEPT - 1;
	if (j->kept[k] != y)
	{
		j->line(j, y, j->lines[k]);
		j->kept[k] = y;
	}
	return j->lines[k];
}
static void hud_sharp_cubic(float f, float *c)
{
	c[0] = ((-.5f * f + 1.f) * f - .5f) * f;
	c[1] = (1.5f * f - 2.5f) * f * f + 1.f;
	c[2] = ((-1.5f * f + 2.f) * f + .5f) * f;
	c[3] = (.5f * f - .5f) * f * f;
}
/* one new row; to: out_w * channels bytes */
static void hud_sharp_row(struct hud_sharp_job *j, int row, unsigned char *to)
{
	static float sum[HUD_SHARP_WIDEST * 3 / 2 + 2], v[HUD_SHARP_WIDEST + 4], lo[HUD_SHARP_WIDEST + 4],
		hi[HUD_SHARP_WIDEST + 4]; /* the edge runs four dots past the picture */
	float const step = 1.f / (j->scale * HUD_SHARP_SUB);
	int c, s, x, i, n = j->out_w, w = j->w, used = j->x1 - j->x0;

	for (c = 0; c < j->channels; c++)
	{
		if (c == 0 && j->channels == 2 && j->meter) continue;
		for (x = 0; x < n; x++) sum[x] = 0.f;
		for (s = 0; s < HUD_SHARP_SUB; s++)
		{
			float y = j->y0 + (row * HUD_SHARP_SUB + s + .5f) * step - .5f, fy, cy[4], u;
			int iy = (int)(y + 8.f) - 8, any = 0;
			unsigned char const *r[4];
			fy = y - iy;
			hud_sharp_cubic(fy, cy);
			for (i = 0; i < 4; i++) r[i] = hud_sharp_line(j, iy - 1 + i) + c;
			for (x = 0; x < used + 4; x++) /* columns x0 - 2 to x1 + 1 */
			{
				int at = j->x0 - 2 + x, l = at - 1, m = at, q = at + 1, a[2], b[2], k, d = j->channels;
				l = l < 0 ? 0 : l >= w ? w - 1 : l;
				m = m < 0 ? 0 : m >= w ? w - 1 : m;
				q = q < 0 ? 0 : q >= w ? w - 1 : q;
				l *= d;
				m *= d;
				q *= d;
				for (k = 0; k < 2; k++)
				{
					int least = 255, most = 0;
					for (i = k; i < k + 3; i++)
					{
						int e = r[i][l], f = r[i][m], g = r[i][q];
						if (e < least) least = e;
						if (e > most) most = e;
						if (f < least) least = f;
						if (f > most) most = f;
						if (g < least) least = g;
						if (g > most) most = g;
					}
					a[k] = least;
					b[k] = most;
				}
				v[x] = r[0][m] * cy[0] + r[1][m] * cy[1] + r[2][m] * cy[2] + r[3][m] * cy[3];
				lo[x] = a[0] + (a[1] - a[0]) * fy;
				hi[x] = b[0] + (b[1] - b[0]) * fy;
				any |= b[0] | b[1];
			}
			if (!any) continue;
			for (x = 0; x < n; x++)
				for (i = 0, u = (x * HUD_SHARP_SUB + .5f) * step - .5f + 2.f; i < HUD_SHARP_SUB; i++, u += step)
				{
					int k = (int)u;
					float f = u - k, cx[4], a, b, t;
					b = hi[k] + (hi[k + 1] - hi[k]) * f;
					if (b <= 0.f) continue;
					a = lo[k] + (lo[k + 1] - lo[k]) * f;
					hud_sharp_cubic(f, cx);
					t = v[k - 1] * cx[0] + v[k] * cx[1] + v[k + 1] * cx[2] + v[k + 2] * cx[3];
					if (b - a > 15.f)
					{
						t = ((t - a) / (b - a) - .5f) * 6.f + .5f;
						t = t < 0.f ? 0.f : t > 1.f ? 1.f : t;
						t = a + (b - a) * t;
					}
					sum[x] += t < 0.f ? 0.f : t > 255.f ? 255.f : t;
				}
		}
		for (x = 0; x < n; x++) to[x * j->channels + c] = (unsigned char)(sum[x] * (1.f / (HUD_SHARP_SUB * HUD_SHARP_SUB)) + .5f);
	}
	if (j->channels == 2 && j->meter) /* of the four dots around, the one that gives most of the shape */
	{
		float y = j->y0 + (row + .5f) / j->scale - .5f;
		int iy = (int)(y + 8.f) - 8;
		float fy = y - iy;
		unsigned char const *r[2];
		r[0] = hud_sharp_line(j, iy);
		r[1] = hud_sharp_line(j, iy + 1);
		for (x = 0; x < n; x++)
		{
			float u = j->x0 + (x + .5f) / j->scale - .5f, f, best = 0.f;
			int k = (int)(u + 8.f) - 8, order = 0, a, b;
			f = u - k;
			if (to[x * 2 + 1])
				for (a = 0; a < 2; a++)
					for (b = 0; b < 2; b++)
					{
						int at = k + b;
						float g;
						at = at < 0 ? 0 : at >= w ? w - 1 : at;
						g = r[a][at * 2 + 1] * (a ? fy : 1.f - fy) * (b ? f : 1.f - f);
						if (g > best)
						{
							best = g;
							order = r[a][at * 2];
						}
					}
			if (best == 0.f) to[x * 2 + 1] = 0;
			to[x * 2] = order;
		}
	}
}
