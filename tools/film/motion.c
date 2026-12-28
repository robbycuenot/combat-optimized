#define MT_ENC
#ifndef PRS
#define PRS 1.f
#define PRM 6
#endif
// in-between pictures for the intro film. stdin: RGB24 640x480 pictures.
// i60 go  -> stdout: twice the pictures;  i60 test -> stdout: every odd picture made again from its neighbours
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <xmmintrin.h>
#ifndef CLOCK
#define CLOCK(n)
#endif
#if 0
#include <io.h>
#include <fcntl.h>
#endif
#define W 640
#ifndef H
#define H 480
#endif
typedef unsigned char u8;
static const float LAM = 2, TRU = 8, OOB = 30, GLO = .08f, FBS = 1.5f, DAS = 8, TEX = .05f, PAN = 30, PST = 5;
enum { OVL = 1, MED = 3, OB = 8 };
static inline int fl(float v)
{
	int i = (int)v;
	return i - (v < i);
}
#define floorf(v) ((float)fl(v))
#define ceilf(v) (-(float)fl(-(v)))
static inline float rt(float v) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(v))); }
#define sqrtf rt
static int N;
static u8 *F, *BG;
static float *R; // pictures, without overlay, overlay (1 = nothing), one value per dot
static float *RL;
static int *ty, *sy, *sb;
static u8 *pan; // time code row, symbol row, panel number per column
#define CL(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
static unsigned rnd(unsigned *s)
{
	*s ^= *s << 13;
	*s ^= *s >> 17;
	*s ^= *s << 5;
	return *s;
}

// ---------- overlay ----------
static void lumaof(const u8 *f, float *y)
{
	for (int i = 0; i < W * H; i++) y[i] = (f[i * 3] * .35f + f[i * 3 + 1] * .45f + f[i * 3 + 2] * .2f) + 1;
}
static void close1(const float *s, float *d, int n, int st, int r)
{ // closing along a line
	float t[W + 64];
	for (int i = 0; i < n; i++)
	{
		float m = 0;
		for (int k = -r; k <= r; k++)
		{
			int j = CL(i + k, 0, n - 1);
			if (s[j * st] > m) m = s[j * st];
		}
		t[i] = m;
	}
	for (int i = 0; i < n; i++)
	{
		float m = 1e9f;
		for (int k = -r; k <= r; k++)
		{
			int j = CL(i + k, 0, n - 1);
			if (t[j] < m) m = t[j];
		}
		d[i * st] = m;
	}
}
static float tmplT[15 * 13], tmplS[17 * 34], tmplB[19 * 34];
static int findrow(const float *q, int x0, int w, int h, const float *t, int y0, int y1, float *best)
{
	float b = 1e9;
	int by = -1;
	for (int y = y0; y <= y1; y++)
	{
		float s = 0;
		for (int j = 0; j < h; j++)
			for (int i = 0; i < w; i++)
			{
				float d = q[(y + j) * W + x0 + i] - t[j * w + i];
				s += d * d;
			}
		if (s < b)
		{
			b = s;
			by = y;
		}
	}
	*best = b / (w * h);
	return by;
}
static int findcor(const float *q, int h, const float *t, int y0, int y1, float *best)
{ // 34 wide at column 66, brightness does not matter
	float b = -1;
	int by = -1;
	float mt = 0, vt = 0;
	for (int i = 0; i < h * 34; i++) mt += t[i];
	mt /= h * 34;
	for (int i = 0; i < h * 34; i++) vt += (t[i] - mt) * (t[i] - mt);
	for (int y = y0; y <= y1; y++)
	{
		float m = 0, v = 0, c = 0;
		for (int j = 0; j < h; j++)
			for (int i = 0; i < 34; i++) m += q[(y + j) * W + 66 + i];
		m /= h * 34;
		for (int j = 0; j < h; j++)
			for (int i = 0; i < 34; i++)
			{
				float d = q[(y + j) * W + 66 + i] - m;
				v += d * d;
				c += d * (t[j * 34 + i] - mt);
			}
		c /= sqrtf(v * vt) + .05f;
		if (c > b)
		{
			b = c;
			by = y;
		}
	}
	*best = b;
	return by;
}
u8 GC[2][W];
u8 GP[200000];
int GN_;
static void overlay(int f)
{
	memset(GC[f], 0, W);
	static float *dummy;
	(void)dummy;
	float *y = malloc(W * H * 4), *ch = malloc(W * H * 4), *cv = malloc(W * H * 4), *r = R + (size_t)f * W * H;
	const u8 *s = F + (size_t)f * W * H * 3;
	u8 *b = BG + (size_t)f * W * H * 3;
	memcpy(b, s, W * H * 3);
	for (int i = 0; i < W * H; i++) r[i] = 1;
	lumaof(s, y);
	for (int j = 0; j < H; j++) close1(y + j * W, ch + j * W, W, 1, 3);
// upright lines: middle value of the darkening over 91 rows
#define HW 45
	for (int x = 2; x < W - 2; x++)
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
			if (q <= 124) r[j * W + x] = q / 127.f, GC[f][x] = 1;
		}
	}
	memcpy(RL + (size_t)f * W * H, r, W * H * 4);
	// text and symbols
	u8 *tx = calloc(W * H, 1);
	if (ty[f] >= 0 || sy[f] >= 0)
	{
		for (int x = 0; x < W; x++) close1(y + x, cv + x, H, W, 3);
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
	u8 *mk = calloc(W * H, 1);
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
	lumaof(b, yb);
	for (int i = 0; i < W * H; i++)
	{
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
	free(tx);
	// even out the lines along their length
	{
		float *rl = RL + (size_t)f * W * H, t[H];
		for (int x = 0; x < W; x++)
		{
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
	free(y);
	free(ch);
	free(cv);
	free(mk);
}
// ---------- motion ----------
static void half(const u8 *s, int w, int h, u8 *d)
{
	int w2 = w / 2, h2 = h / 2;
	for (int y = 0; y < h2; y++)
		for (int x = 0; x < w2; x++)
			for (int c = 0; c < 4; c++)
			{
				int S = 0;
				for (int j = -1; j < 3; j++)
					for (int i = -1; i < 3; i++)
					{
						static const int k[4] = { 1, 3, 3, 1 };
						S += k[j + 1] * k[i + 1] * s[(CL(y * 2 + j, 0, h - 1) * w + CL(x * 2 + i, 0, w - 1)) * 4 + c];
					}
				d[(y * w2 + x) * 4 + c] = (u8)((S + 32) >> 6);
			}
}
typedef struct {
	int w, h;
	u8 *a, *b;
	const u8 *pa, *pb;
} lev;
static inline void smp(const u8 *p, int w, int h, int x4, int y4, int *o)
{ // quarter dots
	int x = x4 >> 2, y = y4 >> 2, fx = x4 & 3, fy = y4 & 3;
	const u8 *q = p + (y * w + x) * 4;
	int dx = x < w - 1 ? 4 : 0, dy = y < h - 1 ? w * 4 : 0;
	for (int c = 0; c < 3; c++)
		o[c] = ((q[c] * (4 - fx) + q[c + dx] * fx) * (4 - fy) + (q[c + dy] * (4 - fx) + q[c + dx + dy] * fx) * fy + 8) >> 4;
}
static float data(const lev *L, int px, int py, int vx, int vy, float lim)
{ // v: half the way, quarter dots
	int s = 0, n = 0, oo = 0, pn = 0;
	int w4 = (L->w - 1) * 4, h4 = (L->h - 1) * 4;
	for (int j = -5; j <= 5; j += 2)
	{
		for (int i = -5; i <= 5; i += 2)
		{
			int x = px + i, y = py + j;
			if ((unsigned)x >= (unsigned)L->w || (unsigned)y >= (unsigned)L->h) continue;
			int xa = x * 4, ya = y * 4, xb = x * 4 + vx, yb = y * 4 + vy;
			n++;
			if (xb < 0 || yb < 0 || xb > w4 || yb > h4)
			{
				oo++;
				continue;
			}
			if (L->pa[x] != L->pb[xb >> 2])
			{
				pn++;
				continue;
			}
			int A[3], B[3];
			smp(L->a, L->w, L->h, xa, ya, A);
			smp(L->b, L->w, L->h, xb, yb, B);
			s += abs(A[0] - B[0]) + abs(A[1] - B[1]) + abs(A[2] - B[2]);
		}
		if (s > lim * 36 * 3 + 1) return 1e9f;
	}
	return ((float)s / 3 + oo * OOB + pn * PAN) / n;
}
typedef struct {
	short x, y;
} v2;
static void flow(const u8 *A, const u8 *B, const u8 *pa, const u8 *pb, int ma, int mb, v2 *out, float *conf, unsigned seed)
{ // out: grid of 2 dots
	lev L[4];
	u8 *pc[8];
	L[0].w = W;
	L[0].h = H;
	L[0].a = malloc(W * H * 4);
	L[0].b = malloc(W * H * 4);
	for (int i = 0; i < W * H; i++)
	{
		for (int c = 0; c < 3; c++)
		{
			L[0].a[i * 4 + c] = A[i * 3 + c];
			L[0].b[i * 4 + c] = B[i * 3 + c];
		}
		L[0].a[i * 4 + 3] = L[0].b[i * 4 + 3] = 0;
	}
	L[0].pa = pa;
	L[0].pb = pb;
	for (int l = 1; l < 4; l++)
	{
		L[l].w = L[l - 1].w / 2;
		L[l].h = L[l - 1].h / 2;
		L[l].a = malloc(L[l].w * L[l].h * 4);
		L[l].b = malloc(L[l].w * L[l].h * 4);
		half(L[l - 1].a, L[l - 1].w, L[l - 1].h, L[l].a);
		half(L[l - 1].b, L[l - 1].w, L[l - 1].h, L[l].b);
		pc[l] = malloc(L[l].w);
		pc[l + 4] = malloc(L[l].w);
		for (int x = 0; x < L[l].w; x++)
		{
			pc[l][x] = pa[x << l];
			pc[l + 4][x] = pb[x << l];
		}
		L[l].pa = pc[l];
		L[l].pb = pc[l + 4];
	}
	(void)ma;
	(void)mb;
	v2 *V = NULL;
	int gw = 0, gh = 0;
	for (int l = 3; l >= 0; l--)
	{
		int st = l ? 1 : 2;
		int nw = L[l].w / st, nh = L[l].h / st;
		v2 *U = calloc(nw * nh, sizeof(v2));
		float *D = malloc(nw * nh * 4);
		if (V)
			for (int y = 0; y < nh; y++)
				for (int x = 0; x < nw; x++)
				{
					v2 q = V[CL(y * st / 2, 0, gh - 1) * gw + CL(x * st / 2, 0, gw - 1)];
					q.x *= 2;
					q.y *= 2;
					U[y * nw + x] = q;
				}
		// camera: straight-line fit of the motion over the picture
		float cam[6] = { 0 };
		if (V)
		{
			for (int d = 0; d < 2; d++)
			{
				double a[3][4] = { { 0 } };
				float g[3] = { cam[d * 3], cam[d * 3 + 1], cam[d * 3 + 2] };
				for (int it = 0; it < 5; it++)
				{
					memset(a, 0, sizeof a);
					for (int y = 0; y < nh; y += 4)
						for (int x = 0; x < nw; x += 4)
						{
							double X = (x - nw / 2.) / nw, Y = (y - nh / 2.) / nw, v = d ? U[y * nw + x].y : U[y * nw + x].x,
								   e = v - (g[0] + g[1] * X + g[2] * Y), w = it ? 1 / (1 + e * e / 64.) : 1, q[3] = { 1, X, Y };
							for (int i = 0; i < 3; i++)
							{
								for (int k = 0; k < 3; k++) a[i][k] += w * q[i] * q[k];
								a[i][3] += w * q[i] * v;
							}
						}
					for (int i = 0; i < 3; i++)
					{
						double p = a[i][i] + 1e-9;
						for (int k = i; k < 4; k++) a[i][k] /= p;
						for (int m = 0; m < 3; m++)
							if (m != i)
							{
								double t = a[m][i];
								for (int k = i; k < 4; k++) a[m][k] -= t * a[i][k];
							}
					}
					for (int i = 0; i < 3; i++) g[i] = (float)a[i][3];
				}
				for (int i = 0; i < 3; i++) cam[d * 3 + i] = g[i];
			}
		}
		for (int i = 0; i < nw * nh; i++) D[i] = data(&L[l], (i % nw) * st, (i / nw) * st, U[i].x, U[i].y, 1e6f);
		int its = l == 3 ? 12 : l ? 7 : 6;
		for (int it = 0; it < its; it++)
		{
			int dir = it & 1 ? -1 : 1;
			for (int jj = 0; jj < nh; jj++)
				for (int ii = 0; ii < nw; ii++)
				{
					int y = dir > 0 ? jj : nh - 1 - jj, x = dir > 0 ? ii : nw - 1 - ii, i = y * nw + x;
					v2 nb[8];
					int nn = 0;
					static const int ox[8] = { -1, 1, 0, 0, -1, 1, -1, 1 }, oy[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };
					for (int k = 0; k < 8; k++)
					{
						int X = x + ox[k], Y = y + oy[k];
						if (X >= 0 && Y >= 0 && X < nw && Y < nh) nb[nn++] = U[Y * nw + X];
					}
					float un = (float)(1 << l) / 4; // quarter dots here -> dots in the full picture
					float cX = (x - nw / 2.f) / nw, cY = (y - nh / 2.f) / nw, gx = cam[0] + cam[1] * cX + cam[2] * cY,
						  gy = cam[3] + cam[4] * cX + cam[5] * cY;
#define SM(v) ({ 0; })
#undef SM
					float best;
					v2 bv = U[i];
#define SMOOTH(v, res) \
	{ \
		float s_ = 0; \
		for (int k = 0; k < nn; k++) \
		{ \
			float d_ = (abs((v).x - nb[k].x) + abs((v).y - nb[k].y)) * un; \
			s_ += d_ < TRU ? d_ : TRU; \
		} \
		res = LAM * s_ / nn; \
		if (V) \
		{ \
			float d_ = (fabsf((v).x - gx) + fabsf((v).y - gy)) * un; \
			res += GLO * (d_ < 24 ? d_ : 24); \
		} \
	}
					float sm;
					SMOOTH(bv, sm);
					best = D[i] + sm;
					float bd = D[i];
#define TRY(vx_, vy_) \
	{ \
		v2 t_; \
		t_.x = (short)(vx_); \
		t_.y = (short)(vy_); \
		if ((t_.x != bv.x || t_.y != bv.y)) \
		{ \
			float q_; \
			SMOOTH(t_, q_); \
			if (q_ < best) \
			{ \
				float d_ = data(&L[l], x * st, y * st, t_.x, t_.y, best - q_); \
				if (d_ + q_ < best) \
				{ \
					best = d_ + q_; \
					bd = d_; \
					bv = t_; \
				} \
			} \
		} \
	}
					for (int k = 0; k < nn; k++) TRY(nb[k].x, nb[k].y)
					if (V && it == 0) TRY(((int)gx) & ~3, ((int)gy) & ~3)
					for (int k = 2; k <= 6; k += 4)
					{
						int X = x + (int)(rnd(&seed) % (2 * k * 4 + 1)) - k * 4, Y = y + (int)(rnd(&seed) % (2 * k * 4 + 1)) - k * 4;
						X = CL(X, 0, nw - 1);
						Y = CL(Y, 0, nh - 1);
						TRY(U[Y * nw + X].x, U[Y * nw + X].y)
					}
					int rad = l == 3 ? 64 : l == 2 ? 24 : 8;
					for (; rad >= 4; rad /= 2)
					{
						TRY(bv.x + ((int)(rnd(&seed) % (2 * rad + 1)) - rad & ~3), bv.y + ((int)(rnd(&seed) % (2 * rad + 1)) - rad & ~3))
					}
					if (it >= its - 2)
					{
						static const int sx[4] = { 1, -1, 0, 0 }, ys[4] = { 0, 0, 1, -1 };
						for (int e = 2; e; e--)
							for (int k = 0; k < 4; k++) TRY(bv.x + sx[k] * e, bv.y + ys[k] * e)
					}
					U[i] = bv;
					D[i] = bd;
				}
		}
		if (V) free(V);
		V = U;
		gw = nw;
		gh = nh;
		if (!l) memcpy(conf, D, nw * nh * 4);
		free(D);
	}
	memcpy(out, V, gw * gh * sizeof(v2));
	free(V);
	for (int l = 0; l < 4; l++)
	{
		free(L[l].a);
		free(L[l].b);
		if (l)
		{
			free(pc[l]);
			free(pc[l + 4]);
		}
	}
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
	const float *la = RL + (size_t)a * W * H, *lb = RL + (size_t)b * W * H, *ra = R + (size_t)a * W * H, *rb = R + (size_t)b * W * H;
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
	(void)rb;
	// text and symbols: the first picture's, moved half the way, every piece by its own amount
	for (int j = 0; j < H; j++)
		for (int x = 66; x < 195; x++)
		{
			float v = ra[j * W + x];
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

typedef struct {
	float x, y, w;
	int side;
} hit;
static inline float len2(float x, float y) { return x * x + y * y; }
#include "fast62.h"
#include "blend63.h"
#include "mt.h"
static int FN;
static void mid(int a, int b, u8 *o, unsigned seed)
{
	const u8 *fa = F + (size_t)a * W * H * 3, *fb = F + (size_t)b * W * H * 3;
	long d = 0;
	for (int i = 0; i < W * H * 3; i += 5) d += abs(fa[i] - fb[i]);
	if (d < W * H * 3 / 5 * .35 || (FN < 150 && FN + 1 >= 150))
	{ // nothing moves
		if (FN < 150 && FN + 1 >= 150)
			memcpy(o, fa, W * H * 3);
		else
			for (int i = 0; i < W * H * 3; i++) o[i] = (fa[i] + fb[i] + 1) >> 1;
		return;
	}
	const u8 *I[2] = { OVL ? BG + (size_t)a * W * H * 3 : fa, OVL ? BG + (size_t)b * W * H * 3 : fb };
	int gw = W / 2, gh = H / 2;
	v2 *V[2];
	float *cf[2];
	// panel edges: dark lines at nearly the same place in both pictures, with a different brightness left and right
	u8 pq[2][W];
	const u8 *pp[2] = { pq[0], pq[1] };
	memset(pq, 0, sizeof pq);
	if (OVL)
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
	for (int k = 0; k < 2; k++)
	{
		V[k] = malloc(gw * gh * sizeof(v2));
		cf[k] = malloc(gw * gh * 4);
		flow(I[k], I[!k], pp[k], pp[!k], a, b, V[k], cf[k], seed + k * 2 | 1);
	}
	CLOCK(5);
	// how sure: does the way back lead home, how well does it fit, is there anything to see
	float *wt[2];
	for (int k = 0; k < 2; k++)
	{
		wt[k] = malloc(gw * gh * 4);
		for (int y = 0; y < gh; y++)
			for (int x = 0; x < gw; x++)
			{
				int i = y * gw + x;
				v2 v = V[k][i];
				int X = x * 2 + (v.x >> 2), Y = y * 2 + (v.y >> 2);
				float e = 8;
				if (X >= 0 && Y >= 0 && X < W && Y < H)
				{
					e = 1e9;
					for (int q = 0; q < 4; q++)
					{
						v2 u = V[!k][CL(Y / 2 + (q >> 1), 0, gh - 1) * gw + CL(X / 2 + (q & 1), 0, gw - 1)];
						float t = sqrtf(len2(v.x + u.x, v.y + u.y)) * .25f;
						if (t < e) e = t;
					}
					if (e > 8) e = 8;
				}
				int lo = 255, hi = 0;
				for (int j = -2; j <= 2; j += 2)
					for (int q = -2; q <= 2; q += 2)
					{
						const u8 *z = I[k] + (CL(y * 2 + j, 0, H - 1) * W + CL(x * 2 + q, 0, W - 1)) * 3;
						int g = z[0] + z[1];
						g /= 2;
						if (g < lo) lo = g;
						if (g > hi) hi = g;
					}
				wt[k][i] = expf(-e / FBS - cf[k][i] / DAS) * (1 + (hi - lo) * TEX) + 1e-6f;
			}
	}
	// carry every dot half the way, a strip of the picture at a time
	enum { K = 12, SR = 32 };
	hit *hs = malloc(W * SR * K * sizeof(hit));
	u8 *hn = malloc(W * SR);
	float *M_ = malloc(W * H * 4 * 4 + 16), *M = (float *)(((size_t)M_ + 15) & ~(size_t)15);
	u8 *jig[2];
	short ymin[2][H / 2], ymax[2][H / 2];
	for (int k = 0; k < 2; k++)
	{
		jig[k] = malloc(W * H);
		for (int i = 0; i < W * H; i++)
		{
			int q = rnd(&seed) & 1;
			jig[k][i] = (u8)(q | (rnd(&seed) & 1) << 1);
		}
		for (int y = 0; y < gh; y++)
		{
			int l = 9999, h = -9999;
			for (int x = 0; x < gw; x++)
			{
				int v = V[k][y * gw + x].y;
				if (v < l) l = v;
				if (v > h) h = v;
			}
			ymin[k][y] = (short)l;
			ymax[k][y] = (short)h;
		}
	}
	for (int S0 = 0; S0 < H; S0 += SR)
	{
		memset(hn, 0, W * SR);
		for (int k = 0; k < 2; k++)
			for (int y = 0; y < H; y++)
			{
				{
					int g = y / 2, h2 = g + 1 < gh ? g + 1 : g;
					int lo = ymin[k][g] < ymin[k][h2] ? ymin[k][g] : ymin[k][h2], hi = ymax[k][g] > ymax[k][h2] ? ymax[k][g] : ymax[k][h2];
					if (y + fl(hi * .125f) + 1 < S0 || y + fl(lo * .125f) >= S0 + SR) continue;
				}
				for (int x = 0; x < W; x++)
				{
					int gx = (x + (jig[k][y * W + x] & 1)) / 2, gy = (y + (jig[k][y * W + x] >> 1)) / 2;
					if (gx >= gw) gx = gw - 1;
					if (gy >= gh) gy = gh - 1;
					v2 v = V[k][gy * gw + gx];
					float vx = v.x * .125f, vy = v.y * .125f, X = x + vx, Y = y + vy;
					int ix = (int)floorf(X), iy = (int)floorf(Y);
					float w0 = wt[k][gy * gw + gx];
					if (k)
					{
						vx = -vx;
						vy = -vy;
					}
					for (int j = 0; j < 2; j++)
						for (int i = 0; i < 2; i++)
						{
							int px = ix + i, py = iy + j;
							if (px < 0 || py < S0 || px >= W || py >= S0 + SR || py >= H) continue;
							float w = (i ? X - ix : 1 - X + ix) * (j ? Y - iy : 1 - Y + iy);
							if (w < .05f) continue;
							w *= w0;
							hit *z = hs + (size_t)((py - S0) * W + px) * K;
							int n = hn[(py - S0) * W + px];
							if (n == K)
							{
								int m = 0;
								for (int q = 1; q < K; q++)
									if (z[q].w < z[m].w) m = q;
								if (z[m].w >= w) continue;
								n = m;
							}
							else
								hn[(py - S0) * W + px]++;
							z[n].x = vx;
							z[n].y = vy;
							z[n].w = w;
							z[n].side = k;
						}
				}
			}
		// the winning group of motions at every dot
		for (int p = S0 * W; p < (S0 + SR) * W; p++)
		{
			hit *z = hs + (size_t)(p - S0 * W) * K;
			int n = hn[p - S0 * W];
			float bs = 0;
			int bi = -1;
			for (int i = 0; i < n; i++)
			{
				float s = 0;
				for (int j = 0; j < n; j++)
					if (len2(z[i].x - z[j].x, z[i].y - z[j].y) < 1) s += z[j].w;
				if (s > bs) bs = s, bi = i;
			}
			float *m = M + p * 4;
			m[0] = m[1] = m[2] = m[3] = 0;
			if (bi < 0) continue;
			float s = 0;
			for (int j = 0; j < n; j++)
				if (len2(z[bi].x - z[j].x, z[bi].y - z[j].y) < 1)
				{
					m[0] += z[j].w * z[j].x;
					m[1] += z[j].w * z[j].y;
					s += z[j].w;
					if (z[j].side)
						m[3] += z[j].w;
					else
						m[2] += z[j].w;
				}
			m[0] /= s;
			m[1] /= s;
		}
	}
	free(hs);
	free(hn);
	free(jig[0]);
	free(jig[1]);
	CLOCK(6);
	// holes: from the surest neighbour
	for (int it = 0; it < 40; it++)
	{
		int left = 0;
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
			{
				float *m = M + (y * W + x) * 4;
				if (m[2] + m[3] > 0) continue;
				float bw = 0, *q = NULL;
				for (int j = -1; j <= 1; j++)
					for (int i = -1; i <= 1; i++)
					{
						int X = x + i, Y = y + j;
						if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
						float *z = M + (Y * W + X) * 4;
						if (z[2] + z[3] > bw) bw = z[2] + z[3], q = z;
					}
				if (q)
				{
					m[0] = q[0];
					m[1] = q[1];
					m[2] = m[3] = 1e-7f;
				}
				else
					left++;
			}
		if (!left) break;
	}
	float *M2 = malloc(W * H * 4 * 4 + 16);
	agree(M, (float *)(((size_t)M2 + 15) & ~(size_t)15));
	free(M2);
	CLOCK(7);
	float *ov = NULL;
	if (OVL)
	{
		ov = malloc(W * H * 4);
		ovmid(a, b, ov);
	}
	tocells(M);
	CLOCK(8);
	prune(I, CT);
	GN_ = mt_pack(CT, GP);
	{
		static cell t[CX * CY];
		mt_unpack(GP, t);
		for (int i = C0 * CX; i < C1 * CX; i++)
			if (t[i].x != CT[i].x || t[i].y != CT[i].y || t[i].r != CT[i].r)
			{
				fprintf(stderr, "unpack differs %d %d\n", FN, i);
				exit(1);
			}
	}
	blend63(I, pp, ov, o);
	CLOCK(11);
	for (int k = 0; k < 2; k++)
	{
		free(V[k]);
		free(cf[k]);
		free(wt[k]);
	}
	free(M_);
	if (ov) free(ov);
}

// f: two pictures; rows: time code row, symbol rows, for both
int i61_init(void)
{
	N = 2;
	BG = malloc(W * H * 3 * 2 + 16);
	R = malloc(W * H * 4 * 2);
	RL = malloc(W * H * 4 * 2);
	ty = malloc(8);
	sy = malloc(8);
	sb = malloc(8);
	pan = calloc(2, W);
	return BG && R && RL && pan;
}
void i61_free(void)
{
	free(BG);
	free(R);
	free(RL);
	free(ty);
	free(sy);
	free(sb);
	free(pan);
}
void i61(u8 *f, int fn, const int *rows, u8 *o)
{
	F = f;
	FN = fn;
	for (int k = 0; k < 2; k++)
	{
		ty[k] = rows[k];
		sy[k] = rows[2 + k];
		sb[k] = rows[4 + k];
		if (fn + k >= 150 && fn + k < 345)
			overlay(k);
		else
		{
			memcpy(BG + k * W * H * 3, F + k * W * H * 3, W * H * 3);
			for (int i = 0; i < W * H; i++) R[k * W * H + i] = RL[k * W * H + i] = 1;
			memset(pan + k * W, 0, W);
		}
		CLOCK(4);
	}
	mid(0, 1, o, (unsigned)fn * 77777 + 5);
}
