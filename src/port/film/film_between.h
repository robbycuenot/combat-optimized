/* The intro film's pictures between two others, from a motion table made beforehand (tools/film): the drawing over the film (lines,
   symbols, time code) is taken off, both neighbours are moved half the way and mixed, and the drawing goes back on, moved by its own
   amount. Pictures are RGB24, 640x480. Included by film_make.c */
#include <xmmintrin.h>
#define W 640
#define H 480
typedef unsigned char u8;
enum { PST = 5 };
static inline int fl(float v)
{
	int i = (int)v;
	return i - (v < i);
}
#define floorf(v) ((float)fl(v))
#define ceilf(v) (-(float)fl(-(v)))
static inline float rt(float v) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(v))); }
#define sqrtf rt
#define fabsf(v) __builtin_fabsf(v)
#define abs(v) __builtin_abs(v)
static float *R; /* text and symbols of two pictures: how much light is left, columns 0..RW */
static float *RL; /* the same for the lines */
static u8 const *FP[2], *BP[2];
static u8 *BG; /* two pictures, and the same without the drawing over them */
static u8 *pan; /* the brightness of every column's lines */
static float *OV;
static u8 *MID, *SC; /* the drawing for the picture between; that picture; room for the work, used by one step at a time */
static int ty[2], sy[2], sb[2]; /* row of the time code, first and last row of the symbols */
enum { RW = 200 };
#define CL(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))

// ---------- overlay ----------
static int nrun;
static short run[520];
static inline void lumar(const u8 *f, float *y, int n)
{
	for (int i = 0; i < n; i++) y[i] = (f[i * 3] * .35f + f[i * 3 + 1] * .45f + f[i * 3 + 2] * .2f) + 1;
}
static void seg(const float *s, float *d, int n, int st, int a, int e)
{ // closing, only a..e
	float t_[W + 64], *t = t_ + 8;
	int a0 = a - 3 < 0 ? 0 : a - 3, e0 = e + 3 > n ? n : e + 3;
	for (int i = a0; i < e0; i++)
	{
		float m = 0;
		for (int k = -3; k <= 3; k++)
		{
			int j = CL(i + k, 0, n - 1);
			if (s[j * st] > m) m = s[j * st];
		}
		t[i - a0] = m;
	}
	for (int i = a; i < e; i++)
	{
		float m = 1e9f;
		for (int k = -3; k <= 3; k++)
		{
			int j = CL(i + k, 0, n - 1);
			if (t[j - a0] < m) m = t[j - a0];
		}
		d[i * st] = m;
	}
}
static void overlay(int f)
{
	float *y = (float *)SC, *ch = y + W * H, *cv = ch + W * H, *r = OV;
	const u8 *s = FP[f];
	u8 *b = BG + (size_t)f * W * H * 3;
	memcpy(b, s, W * H * 3);
	for (int i = 0; i < W * H; i++) r[i] = 1;
	for (int q = -1; q < nrun; q++)
	{
		int a = q < 0 ? 0 : run[q * 2] - 10, e = q < 0 ? 210 : run[q * 2 + 1] + 10;
		if (a < 0) a = 0;
		if (e > W) e = W;
		for (int j = 0; j < H; j++) lumar(s + (j * W + a) * 3, y + j * W + a, e - a);
	}
	int bx = ty[f] >= 0 || sy[f] >= 0, b0 = H, b1 = 0;
	if (ty[f] >= 0)
	{
		b0 = ty[f] - 1;
		b1 = ty[f] + 14;
	}
	if (sy[f] >= 0)
	{
		if (sy[f] - 20 < b0) b0 = sy[f] - 20;
		if (sb[f] + 40 > b1) b1 = sb[f] + 40;
	}
	b0 = CL(b0, 0, H);
	b1 = CL(b1, 0, H);
	for (int q = 0; q < nrun; q++)
	{
		int a = run[q * 2], e = run[q * 2 + 1];
		for (int j = 0; j < H; j++) seg(y + j * W, ch + j * W, W, 1, a, e);
	}
	if (bx)
		for (int j = b0; j < b1; j++) seg(y + j * W, ch + j * W, W, 1, 66, 192);
// upright lines: middle value of the darkening over 91 rows
#define HW 45
	for (int q_ = 0; q_ < nrun; q_++)
		for (int x = run[q_ * 2]; x < run[q_ * 2 + 1]; x++)
		{
			int h[128] = { 0 };
			int n = 0;
#define Q(j) ((int)(CL(y[(j) * W + x] / ch[(j) * W + x], 0, 1) * 127))
			for (int j = 0; j < HW; j++)
			{
				h[Q(j)]++;
				n++;
			}
			for (int j = 0; j < H; j++)
			{
				if (j + HW < H)
				{
					h[Q(j + HW)]++;
					n++;
				}
				if (j - HW - 1 >= 0)
				{
					h[Q(j - HW - 1)]--;
					n--;
				}
				int c = 0, q = 0;
				while ((c += h[q]) < n * .55f) q++;
				if (q <= 124) r[j * W + x] = q / 127.f;
			}
		}
	memcpy(RL + (size_t)f * W * H, r, W * H * 4);
	// text and symbols
	u8 *tx = MID, *mk = MID + W * H;
	memset(tx, 0, W * H * 2);
	if (ty[f] >= 0 || sy[f] >= 0)
	{
		for (int x = 66; x < 192; x++) seg(y + x, cv + x, H, W, b0, b1);
		for (int k = 0; k < 2; k++)
		{
			int y0 = k ? sy[f] - 20 : ty[f] - 1, y1 = k ? sb[f] + 40 : ty[f] + 14, x0 = k ? 66 : 97, x1 = k ? 119 : 192;
			if ((k ? sy[f] : ty[f]) < 0) continue;
			for (int j = CL(y0, 0, H); j < CL(y1, 0, H); j++)
				for (int x = x0; x < x1; x++)
				{
					int i = j * W + x;
					float m = ch[i] > cv[i] ? ch[i] : cv[i], q = y[i] / m;
					if (q < .965f && q < r[i] - .01f)
					{
						r[i] = q;
						if (!k || x < 112 || r[i] < .9f) tx[i] = 1;
					}
				}
		}
	}
	// picture without it: from the nearest free dots on both sides

	for (int j = 0; j < H; j++)
		for (int x = 0; x < W; x++)
			if (r[j * W + x] < .985f)
				for (int k = -1; k <= 1; k++)
					if (x + k >= 0 && x + k < W) mk[j * W + x + k] = 1;
	for (int j = 0; j < H; j++)
		for (int x = 0; x < W; x++)
			if (mk[j * W + x])
			{
				int a = x;
				while (x < W && mk[j * W + x]) x++;
				int l = CL(a - 1, 0, W - 1), e = CL(x, 0, W - 1);
				for (int k = a; k < x; k++)
					for (int c = 0; c < 3; c++)
					{
						float t = (float)(k - l) / (e - l ? e - l : 1);
						int up = (j * W + l) * 3 + c, uq = (j * W + e) * 3 + c;
						b[(j * W + k) * 3 + c] = (u8)(s[up] * (1 - t) + s[uq] * t + .5f);
					}
			}
	// under text: from the free dots in all four directions
	for (int j = 0; j < H; j++)
		for (int x = 0; x < 200; x++)
		{
			int near = 0;
			for (int k = -1; k <= 1; k++)
				for (int l = -1; l <= 1; l++)
					if (j + k >= 0 && j + k < H && x + l >= 0 && tx[(j + k) * W + x + l]) near = 1;
			if (near) mk[j * W + x] |= 2;
		}
	for (int j = 0; j < H; j++)
		for (int x = 0; x < 200; x++)
			if (mk[j * W + x] & 2)
			{
				float S[3] = { 0 }, w = 0;
				static const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
				for (int k = 0; k < 8; k++)
					for (int d = 1; d < 16; d++)
					{
						int X = x + dx[k] * d, Y = j + dy[k] * d;
						if (X < 0 || Y < 0 || X >= W || Y >= H) break;
						if (mk[Y * W + X]) continue;
						float g = 1.f / (d * d * (k > 3 ? 2 : 1));
						for (int c = 0; c < 3; c++) S[c] += g * s[(Y * W + X) * 3 + c];
						w += g;
						break;
					}
				if (w > 0)
					for (int c = 0; c < 3; c++) b[(j * W + x) * 3 + c] = (u8)(S[c] / w + .5f);
			}
	// panels: lines dark over the whole height
	int p = 0;
	for (int x = 0; x < W; x++)
	{
		float m = 0;
		for (int j = 0; j < H; j += 8) m += r[j * W + x];
		m /= H / 8;
		static int z;
		(void)z;
		float ml = 1;
		if (x > 0)
		{
			ml = 0;
			for (int j = 0; j < H; j += 8) ml += r[j * W + x - 1];
			ml /= H / 8;
		}
		(void)p;
		pan[f * W + x] = (u8)(m * 200);
	}
	// exact dark amount again from the lifted picture
	float *yb = ch;
	for (int i = 0; i < W * H; i++)
	{
		float *rl_ = RL + (size_t)f * W * H;
		if (!mk[i])
		{
			r[i] = 1;
			rl_[i] = 1;
			continue;
		}
		lumar(b + i * 3, yb + i, 1);
		float e = mk[i] ? CL(y[i] / yb[i], 0, 1.1f) : 1;
		float *rl = RL + (size_t)f * W * H;
		if (mk[i] & 2 && (tx[i] || !(mk[i] & 1) || rl[i] >= .985f)) { r[i] = e; }
		else
		{
			r[i] = 1;
			if (mk[i])
				rl[i] = e;
			else
				rl[i] = 1;
		}
		if (mk[i] & 2 && rl[i] > .985f) rl[i] = 1;
	}
	// even out the lines along their length
	{
		float *rl = RL + (size_t)f * W * H, t[H];
		for (int q_ = -1; q_ < nrun; q_++)
			for (int x = q_ < 0 ? 0 : run[q_ * 2] - 2; x < (q_ < 0 ? 202 : run[q_ * 2 + 1] + 2); x++)
			{
				if (x < 0 || x >= W || (q_ >= 0 && x < 202) || (q_ > 0 && x < run[q_ * 2 - 1] + 2)) continue;
				for (int j = 0; j < H; j++)
				{
					float c = rl[j * W + x], S = 0, n = 0;
					for (int k = -8; k <= 8; k++)
					{
						if (j + k < 0 || j + k >= H) continue;
						float e = rl[(j + k) * W + x];
						if (e < .985f)
						{
							S += e;
							n++;
						}
					}
					t[j] = n >= 9 ? S / n : c;
				}
				for (int j = 0; j < H; j++) rl[j * W + x] = t[j];
			}
	}
	for (int j = 0; j < H; j++) memcpy(R + (f * H + j) * RW, r + j * W, RW * 4);
}
static inline void cub(const u8 *p, float x, float y, float *o)
{ // sharp sampling
	int ix = (int)floorf(x), iy = (int)floorf(y);
	float fx = x - ix, fy = y - iy, wx[4], wy[4];
#define WT(w, f) \
	w[0] = ((-.5f * f + 1) * f - .5f) * f; \
	w[1] = (1.5f * f - 2.5f) * f * f + 1; \
	w[2] = ((-1.5f * f + 2) * f + .5f) * f; \
	w[3] = (.5f * f - .5f) * f * f;
	WT(wx, fx) WT(wy, fy) o[0] = o[1] = o[2] = 0;
	for (int j = 0; j < 4; j++)
	{
		const u8 *q = p + CL(iy + j - 1, 0, H - 1) * W * 3;
		for (int i = 0; i < 4; i++)
		{
			const u8 *z = q + CL(ix + i - 1, 0, W - 1) * 3;
			float w = wy[j] * wx[i];
			o[0] += w * z[0];
			o[1] += w * z[1];
			o[2] += w * z[2];
		}
	}
}
typedef struct {
	int x, l, r;
	float s;
	int m;
} line;
static int lines(const float *r, line *L)
{
	float p[W];
	for (int x = 0; x < W; x++)
	{
		p[x] = 0;
		for (int j = 0; j < H; j++) p[x] += 1 - r[j * W + x];
		p[x] /= H;
	}
	int n = 0;
	for (int x = 1; x < W - 1 && n < 60; x++)
		if (p[x] > .015f && p[x] >= p[x - 1] && p[x] > p[x + 1])
		{
			int l = x, r = x;
			while (l > 0 && p[l - 1] > .002f && p[l - 1] <= p[l] && x - l < 5) l--;
			while (r < W - 1 && p[r + 1] > .002f && p[r + 1] <= p[r] && r - x < 5) r++;
			float s = 0, c = 0;
			for (int k = l; k <= r; k++) s += p[k], c += p[k] * k;
			(void)c;
			if (n && L[n - 1].r >= l) l = L[n - 1].r + 1;
			L[n].x = x;
			L[n].l = l;
			L[n].r = r;
			L[n].s = s;
			L[n].m = -1;
			n++;
		}
	return n;
}
static void ovmid(int a, int b, float *o)
{ // overlay for the picture between
	const float *la = RL + (size_t)a * W * H, *lb = RL + (size_t)b * W * H, *ra = R + (size_t)a * RW * H;
	line A[64], B[64];
	int na = lines(la, A), nb = lines(lb, B);
	for (int i = 0; i < W * H; i++) o[i] = 1;
	for (int d = 0; d <= 16; d++)
		for (int i = 0; i < na; i++)
			if (A[i].m < 0)
				for (int j = 0; j < nb; j++)
					if (B[j].m < 0 && abs(A[i].x - B[j].x) == d && A[i].s < B[j].s * 2 + .02f && B[j].s < A[i].s * 2 + .02f)
					{
						A[i].m = j;
						B[j].m = i;
						break;
					}
	for (int i = 0; i < na; i++)
	{
		int m = A[i].m;
		float d = m < 0 ? 0 : (B[m].x - A[i].x) * .5f; // a line without partner stays, one that is new waits for its picture
		for (int j = 0; j < H; j++)
			for (int x = (int)floorf(A[i].l + d) - 1; x <= (int)ceilf(A[i].r + d) + 1; x++)
			{
				if (x < 0 || x >= W) continue;
#define G(R_, l_, r_, u) (((u) < (l_) || (u) > (r_)) ? 1.f : R_[j * W + (u)])
				float t = x - d;
				int e = (int)floorf(t);
				float f = t - e, v = G(la, A[i].l, A[i].r, e) * (1 - f) + G(la, A[i].l, A[i].r, e + 1) * f;
				if (m >= 0)
				{
					t = x + d;
					e = (int)floorf(t);
					f = t - e;
					v = .5f * (v + G(lb, B[m].l, B[m].r, e) * (1 - f) + G(lb, B[m].l, B[m].r, e + 1) * f);
				}
				o[j * W + x] *= v;
			}
	}
	// text and symbols: the first picture's, moved half the way, every piece by its own amount
	for (int j = 0; j < H; j++)
		for (int x = 66; x < 195; x++)
		{
			float v = ra[j * RW + x];
			if (v >= .985f) continue;
			float d = 0;
			int inT = ty[a] >= 0 && j >= ty[a] - 3 && j < ty[a] + 16 && x >= 96;
			if (inT)
			{
				if (ty[b] >= 0 && abs(ty[b] - ty[a]) < 40) d = (ty[b] - ty[a]) * .5f;
			}
			else if (sy[a] >= 0 && sy[b] >= 0)
			{
				float dt = (sy[b] - sy[a]) * .5f, db = (sb[b] - sb[a]) * .5f;
				if (fabsf(dt) < 20 && fabsf(db) < 20) d = j < sy[a] + 17 ? dt : j >= sb[a] - 1 ? db : (dt + db) * .5f;
			}
			float t = j + d;
			int e = (int)floorf(t);
			float f = t - e;
			if (e >= 0 && e < H && f < 1) o[e * W + x] *= 1 - (1 - v) * (1 - f);
			if (e + 1 >= 0 && e + 1 < H && f > 0) o[(e + 1) * W + x] *= 1 - (1 - v) * f;
		}
}

/* sharp sampling, 64 steps a dot, whole numbers; answer in sixteenths */
static __m64 KH[64][4], KV[64][4];
static void cubinit(void)
{
	int i, k;
	for (i = 0; i < 64; i++)
	{
		float f = i / 64.f, w[4];
		WT(w, f) for (k = 0; k < 4; k++)
		{
			KH[i][k] = _mm_set1_pi16((short)fl(w[k] * 64 + .5f));
			KV[i][k] = _mm_set1_pi16((short)fl(w[k] * 16384 + .5f));
		}
		{
			int s = 0;
			float g = 0;
			for (k = 0; k < 4; k++) s += fl(w[k] * 64 + .5f), g += w[k];
			if (s != 64) KH[i][f < .5f ? 1 : 2] = _mm_add_pi16(KH[i][f < .5f ? 1 : 2], _mm_set1_pi16((short)(64 - s)));
		}
	}
	_mm_empty();
}
/* in-between picture from a ready motion table: one entry per 4x4 dots, eighths of a dot; whole numbers, a block at a time */
typedef struct {
	short x, y;
	u8 r, z;
} cell; /* half the way there; r: how much the first picture counts where the two differ, of 32 */
enum { CX = W / 4, CY = H / 4, C0 = 0, C1 = 120 }; /* C0..C1: the rows of cells that are drawn */
static cell CT[CX * CY];
static __m64 K8H[8][4], K8V[8][4];
static short WA[33][256], WB[33][256], GN[256];
static short BW[9][16]; /* how much each of the nine cells around counts at each of the 16 dots, of 256: smooth from cell to cell */
static const int px9[9] = { 0, -1, 1, 0, 0, -1, 1, -1, 1 }, py9[9] = { 0, 0, 0, -1, 1, -1, -1, 1, 1 };
static void init63(void)
{
	int i, k, d;
	if (!_mm_cvtsi64_si32(KH[0][1])) cubinit();
	for (i = 0; i < 8; i++)
		for (k = 0; k < 4; k++) K8H[i][k] = KH[i * 8][k], K8V[i][k] = KV[i * 8][k];
	_mm_empty();
	for (d = 0; d < 256; d++)
	{
		float t = CL((d - 10) * .05f, 0, 1);
		for (i = 0; i < 33; i++)
		{
			float a = (1 - t) * .5f + t * i / 32;
			WA[i][d] = (short)(a * 32767);
			WB[i][d] = (short)(32767 - WA[i][d]);
		}
		GN[d] = (short)(4 * 8192.f / (4 + d));
	}
	for (k = 0; k < 9; k++)
		for (i = 0; i < 16; i++)
		{
			float u = ((i & 3) - 1.5f) * .25f, v = ((i >> 2) - 1.5f) * .25f,
				  a = px9[k] ? .5f * (.5f + px9[k] * u) * (.5f + px9[k] * u) : .75f - u * u,
				  b = py9[k] ? .5f * (.5f + py9[k] * v) * (.5f + py9[k] * v) : .75f - v * v;
			BW[k][i] = (short)(int)(a * b * 256 + .5f);
		}
}
/* 4x4 dots at (x, y) eighths, as shorts in sixteenths */
static inline void get4(const u8 *p, int X, int Y, __m64 *o)
{
	int fx = X & 7, fy = Y & 7, j, i;
	const u8 *u = p + ((Y >> 3) * W + (X >> 3)) * 3;
	const __m64 z = _mm_setzero_si64();
	__m64 t[7][4];
#define PX(q) _mm_unpacklo_pi8(_mm_cvtsi32_si64(*(const int *)(q)), z)
	if (!(fx | fy))
	{
		for (j = 0; j < 4; j++, u += W * 3)
			for (i = 0; i < 4; i++) o[j * 4 + i] = _mm_slli_pi16(PX(u + i * 3), 4);
		return;
	}
	{
		int r0 = fy ? -1 : 0, r1 = fy ? 6 : 4;
		u += r0 * W * 3;
		for (j = 0; j < r1 - r0; j++, u += W * 3)
			if (fx)
			{
				const __m64 *k = K8H[fx];
				__m64 a = PX(u - 3), b = PX(u), c = PX(u + 3), d;
				for (i = 0; i < 4; i++)
				{
					d = PX(u + 6 + i * 3);
					t[j][i] = _mm_add_pi16(_mm_add_pi16(_mm_mullo_pi16(a, k[0]), _mm_mullo_pi16(b, k[1])),
						_mm_add_pi16(_mm_mullo_pi16(c, k[2]), _mm_mullo_pi16(d, k[3])));
					a = b;
					b = c;
					c = d;
				}
			}
			else
				for (i = 0; i < 4; i++) t[j][i] = _mm_slli_pi16(PX(u + i * 3), 6);
		if (fy)
		{
			const __m64 *q = K8V[fy];
			for (j = 0; j < 4; j++)
				for (i = 0; i < 4; i++)
					o[j * 4 + i] = _mm_add_pi16(_mm_add_pi16(_mm_mulhi_pi16(t[j][i], q[0]), _mm_mulhi_pi16(t[j + 1][i], q[1])),
						_mm_add_pi16(_mm_mulhi_pi16(t[j + 2][i], q[2]), _mm_mulhi_pi16(t[j + 3][i], q[3])));
		}
		else
			for (j = 0; j < 4; j++)
				for (i = 0; i < 4; i++) o[j * 4 + i] = _mm_srai_pi16(t[j][i], 2);
	}
}
static int side(
	const u8 *p, const u8 *pp, int X, int Y, int x, __m64 *o) /* also near the borders; returns which columns must not count, a bit each */
{
	int i, j, bad = 0, ix = X >> 3, iy = Y >> 3;
	if (ix >= 1 && iy >= 1 && ix < W - 7 && iy < H - 6)
	{
		get4(p, X, Y, o);
		if (pp[x] == pp[x + 3] && pp[ix] == pp[x] && pp[ix + 4] == pp[x]) return 0;
		for (i = 0; i < 4; i++)
			if (pp[x + i] != pp[(X + 4 >> 3) + i]) bad |= 1 << i;
		return bad;
	}
	for (j = 0; j < 4; j++)
		for (i = 0; i < 4; i++)
		{
			float q[4] = { 0 }, a = X * .125f + i, b = Y * .125f + j;
			_mm_empty();
			cub(p, a, b, q);
			{
				short s[4] = { (short)fl(q[0] * 16), (short)fl(q[1] * 16), (short)fl(q[2] * 16), 0 };
				memcpy(o + j * 4 + i, s, 8);
			}
		}
	for (i = 0; i < 4; i++)
	{
		int a = X + i * 8;
		if (a < 0 || a > (W - 1) * 8 || pp[x + i] != pp[CL(a + 4 >> 3, 0, W - 1)]) bad |= 1 << i;
	}
	if (Y < 0 || Y + 24 > (H - 1) * 8) bad = 15;
	return bad;
}
static void blend63(const u8 *const *I, const u8 *const *pp, const float *ov, u8 *o)
{
	int cx, cy, k, i, j;
	if (!GN[0]) init63();
	for (cy = C0; cy < C1; cy++)
		for (cx = 0; cx < CX; cx++)
		{
			const cell *c0 = CT + cy * CX + cx;
			__m64 A[16], B[16], S[16], z = _mm_setzero_si64();
			int SW[16], own[16], rr[16], rd = 0, nd = 0, dk[9], x = cx * 4, y = cy * 4, many = 0;
			{
				const cell *C9[9];
				C9[0] = c0;
				for (i = 0; i < 16; i++) own[i] = BW[0][i];
				dk[nd++] = 0;
				for (k = 1; k < 9; k++)
				{
					const cell *c = CT + CL(cy + py9[k], C0, C1 - 1) * CX + CL(cx + px9[k], 0, CX - 1);
					int dx = c->x - c0->x, dy = c->y - c0->y;
					C9[k] = c;
					rd |= c->r ^ c0->r;
					if (dx * dx + dy * dy < 3)
					{
						for (i = 0; i < 16; i++) own[i] += BW[k][i];
					}
					else
						dk[nd++] = k;
				}
				if (rd)
					for (i = 0; i < 16; i++)
					{
						int t = 128;
						for (k = 0; k < 9; k++) t += C9[k]->r * BW[k][i];
						t >>= 8;
						rr[i] = t > 32 ? 32 : t;
					}
				else
					for (i = 0; i < 16; i++) rr[i] = c0->r;
				for (int e = 0; e < nd; e++)
				{
					const cell *c;
					int ba, bb;
					short const *wa, *wb;
					k = dk[e];
					c = C9[k];
					ba = side(I[0], pp[0], x * 8 - c->x, y * 8 - c->y, x, A);
					bb = side(I[1], pp[1], x * 8 + c->x, y * 8 + c->y, x, B);
					(void)wa;
					(void)wb;
					for (i = 0; i < 16; i++)
					{
						__m64 d, v;
						int df, a, b, g, bit = 1 << (i & 3);
						d = _mm_max_pi16(_mm_sub_pi16(A[i], B[i]), _mm_sub_pi16(B[i], A[i]));
						d = _mm_madd_pi16(d, _mm_set1_pi16(1365));
						df = _mm_cvtsi64_si32(_mm_add_pi32(d, _mm_srli_si64(d, 32))) >> 16;
						if (df > 255) df = 255;
						a = WA[rr[i]][df];
						b = 32767 - a;
						if ((ba | bb) & bit)
						{
							if (ba & bit) a >>= 10;
							if (bb & bit) b >>= 10;
							if (a + b < 1) a = b = 1;
							{
								float s = 32767.f / (a + b);
								a = (int)(a * s);
								b = 32767 - a;
							}
						}
						v = _mm_add_pi16(_mm_mulhi_pi16(_mm_slli_pi16(A[i], 1), _mm_set1_pi16((short)a)),
							_mm_mulhi_pi16(_mm_slli_pi16(B[i], 1), _mm_set1_pi16((short)b))); /* sixteenths */
						v = _mm_max_pi16(z, _mm_min_pi16(v, _mm_set1_pi16(4080)));
						g = GN[df] * (k ? BW[k][i] : own[i]) >> 8;
						if (!g) g = 1;
						if (!k)
						{
							S[i] = v;
							SW[i] = g;
						}
						else
						{
							if (!many)
							{
								int q;
								for (q = 0; q < 16; q++) S[q] = _mm_mulhi_pi16(_mm_slli_pi16(S[q], 3), _mm_set1_pi16((short)SW[q]));
								many = 1;
							}
							S[i] = _mm_add_pi16(S[i], _mm_mulhi_pi16(_mm_slli_pi16(v, 3), _mm_set1_pi16((short)g)));
							SW[i] += g;
						}
					}
				}
			}
			if (many)
				for (i = 0; i < 16; i++)
				{
					__m128 r = _mm_cvtpi32_ps(_mm_setzero_ps(), _mm_unpackhi_pi16(S[i], _mm_srai_pi16(S[i], 15)));
					r = _mm_movelh_ps(r, r);
					r = _mm_cvtpi32_ps(r, _mm_unpacklo_pi16(S[i], _mm_srai_pi16(S[i], 15)));
					r = _mm_mul_ps(r, _mm_set1_ps(8192.f / SW[i]));
					S[i] = _mm_packs_pi32(_mm_cvtps_pi32(r), _mm_cvtps_pi32(_mm_movehl_ps(r, r)));
				}
			for (j = 0; j < 4; j++)
			{
				u8 *d = o + ((y + j) * W + x) * 3;
				const float *q = ov ? ov + (y + j) * W + x : 0;
				for (i = 0; i < 4; i++)
				{
					__m64 v = _mm_max_pi16(S[j * 4 + i], z);
					int e;
					if (q && q[i] != 1)
						v = _mm_mulhi_pi16(_mm_slli_pi16(v, 2), _mm_set1_pi16((short)(int)(q[i] < 1.9f ? q[i] * 16384 : 31000)));
					v = _mm_srli_pi16(_mm_add_pi16(v, _mm_set1_pi16(8)), 4);
					e = _mm_cvtsi64_si32(_mm_packs_pu16(v, z));
					d[i * 3] = (u8)e;
					d[i * 3 + 1] = (u8)(e >> 8);
					d[i * 3 + 2] = (u8)(e >> 16);
				}
			}
		}
	_mm_empty();
}
/* the motion table's packing: every cell against the middle of its neighbours, adaptive bits (a small range coder). */
typedef struct {
	unsigned range, code;
	const u8 *p;
} mtd;
typedef struct {
	unsigned short flag[4], z[2][3], sg[2], ex[2][3][14], ma[2][3][14], rf[3], rt[16];
} mtm;
static void mt_reset(mtm *m)
{
	unsigned short *q = (unsigned short *)m;
	int i;
	for (i = 0; i < (int)(sizeof *m / 2); i++) q[i] = 1024;
}
static void mtd_start(mtd *d, const u8 *p)
{
	int i;
	d->range = ~0u;
	d->code = 0;
	for (i = 0; i < 4; i++) d->code = d->code << 8 | *p++;
	d->p = p;
}
static int dbit(mtd *d, unsigned short *p)
{
	unsigned b = (d->range >> 11) * *p;
	int r;
	if (d->code < b)
	{
		d->range = b;
		*p += (2048 - *p) >> 5;
		r = 0;
	}
	else
	{
		d->range -= b;
		d->code -= b;
		*p -= *p >> 5;
		r = 1;
	}
	while (d->range < 1u << 24)
	{
		d->range <<= 8;
		d->code = d->code << 8 | *d->p++;
	}
	return r;
}
static int med3(int a, int b, int c) { return a > b ? (b > c ? b : a > c ? c : a) : (a > c ? a : b > c ? c : b); }
static void mt_pred(const cell *C, int x, int y, cell *o)
{
	const cell *c = C + y * CX + x;
	static const cell z = { 0, 0, 16, 0 };
	const cell *l = x ? c - 1 : y > C0 ? c - CX : &z, *u = y > C0 ? c - CX : l, *r = y > C0 && x < CX - 1 ? c - CX + 1 : u;
	o->x = (short)med3(l->x, u->x, r->x);
	o->y = (short)med3(l->y, u->y, r->y);
	o->r = l->r;
	o->z = (u8)(y > C0 ? u->r : l->r);
}
static int dval(mtd *d, mtm *m, int c, int k)
{
	int n = 0, v, i, s;
	if (!dbit(d, &m->z[c][k])) return 0;
	s = dbit(d, &m->sg[c]);
	while (n < 13 && dbit(d, &m->ex[c][k][n])) n++;
	v = 1;
	for (i = n - 1; i >= 0; i--) v = v << 1 | dbit(d, &m->ma[c][k][i]);
	return s ? -v : v;
}
static void mt_unpack(const u8 *p, cell *C)
{
	static u8 h[CX + 2];
	mtm m;
	mtd d;
	int x, y;
	mt_reset(&m);
	mtd_start(&d, p);
	memset(h, 0, sizeof h);
	for (y = C0; y < C1; y++)
	{
		int left = 0;
		for (x = 0; x < CX; x++)
		{
			cell *c = C + y * CX + x, q;
			int k = left + h[x + 1] + h[x + 2], f;
			mt_pred(C, x, y, &q);
			f = dbit(&d, &m.flag[k]);
			if (f)
			{
				int a = dval(&d, &m, 0, k > 1 ? 2 : k);
				q.x += a;
				q.y += dval(&d, &m, 1, a ? a > 2 || a < -2 ? 2 : 1 : 0);
			}
			c->x = q.x;
			c->y = q.y;
			h[x + 1] = (u8)f;
			left = f;
			if (!dbit(&d, &m.rf[f]))
				c->r = q.r;
			else
			{
				int t = 1, i;
				for (i = 0; i < 4; i++) t = t << 1 | dbit(&d, &m.rt[t]);
				c->r = (u8)((t & 15) * 4);
			}
			c->z = 0;
		}
		h[0] = h[1];
	}
}
typedef struct {
	u8 fa, fb;
	short ty, sy, sb;
} ent; /* the table's line for a picture: drawn anew or as before; the picture after it: 0 as before, 1 plain average, 2 moved */
static void lift(int k, const u8 *f, const ent *e, int n)
{ // picture n, its drawing taken off, into place k
	FP[k] = f;
	ty[k] = e->ty;
	sy[k] = e->sy;
	sb[k] = e->sb;
	if (n >= 150 && n < 345)
	{
		BP[k] = BG + k * W * H * 3;
		overlay(k);
	}
	else
	{
		BP[k] = f;
		for (int i = 0; i < RW * H; i++) R[k * RW * H + i] = 1;
		__m128 one = _mm_set1_ps(1);
		for (int i = 0; i < W * H; i += 4) _mm_storeu_ps(RL + k * W * H + i, one);
		memset(pan + k * W, 200, W);
	}
}
static void between(int a, int b, u8 *o)
{
	const u8 *I[2] = { BP[a], BP[b] };
	u8 pq[2][W];
	const u8 *pp[2] = { pq[0], pq[1] };
	memset(pq, 0, sizeof pq);
	{
		const u8 *la = pan + a * W, *lb = pan + b * W;
		int last = -20;
		for (int x = 10; x < W - 10; x++)
		{
#define MINI(l, x) (l[x] < 150 && l[x] <= l[x - 1] && l[x] <= l[x + 1] && l[x] <= l[x - 2] && l[x] <= l[x + 2])
			if (!MINI(la, x) || x - last < 6) continue;
			int bx = -1, bd = 99;
			for (int q = -5; q <= 5; q++)
				if (MINI(lb, x + q) && abs(la[x] - lb[x + q]) < 40 && abs(q) < bd) bd = abs(q), bx = x + q;
			if (bx < 0) continue;
			float st[2] = { 0, 0 };
			for (int k = 0; k < 2; k++)
			{
				int X = k ? bx : x;
				for (int y = 4; y < H; y += 4)
					for (int c = 0; c < 3; c++) st[k] += I[k][(y * W + X + 5) * 3 + c] - I[k][(y * W + X - 5) * 3 + c];
				st[k] /= H / 4 * 3;
			}
			if (fabsf(st[0]) < PST || fabsf(st[1]) < PST || st[0] * st[1] < 0) continue;
			last = x;
			for (int k = x; k < W; k++) pq[0][k]++;
			for (int k = bx; k < W; k++) pq[1][k]++;
		}
	}
	ovmid(a, b, OV);
	blend63(I, pp, OV, o);
}
