/* The intro film's pictures made large, straight to DXT1: a picture of 640x480 -> 1280x960. Averaged over the pictures around it where
   nothing moves (the film's block noise goes), outlines drawn along their direction and made crisp. MMX, 8-bit colours, a rolling window
   that stays in the cache. film_large(pictures RGB24 640x480, how many, which one, DXT1 out, scratch) */
#include <mmintrin.h>
#include <xmmintrin.h>
typedef unsigned short u16;
typedef unsigned int u32;
typedef __m64 M8;
enum {
	BW_ = 640,
	CH = 480,
	PAD = 8,
	SH = CH + 2 * PAD,
	OW = 1280,
	OH = 960,
	BACK = 5,
	MG = 8,
	AW = BW_ + 2 * MG,
	PW = OW + 32,
	CW = BW_ / 2,
	CC = SH / 2
};
#define A_(y) (A + (y) * AW + MG)
static int film_large_bytes(void) { return AW * SH * 4 + BW_ * SH * 2 + CW * CC * 16 * 2 + 4096; }
static M8 const *mm(void const *p) { return (M8 const *)p; }
#define SP(v) _mm_set1_pi16((short)(v))
static void still(u8 *const *f, int n, int at, u32 *A)
{
	static u8 wt[120];
	static u16 rec[260];
	int bx, by, j, k, i;
	if (!wt[0])
	{
		for (i = 0; i < 120; i++)
		{
			float x = (i / 2) / 24.f, e = 1, t = 1;
			int m;
			x = x * x;
			for (m = 1; m < 24; m++)
			{
				t *= x / m;
				e += t;
			}
			wt[i] = (u8)(int)(23 / e + .5f);
		}
		for (i = 23; i < 260; i++) rec[i] = (u16)((16 << 16) / i);
	}
	for (by = PAD; by < SH - PAD; by += 4)
		for (bx = 0; bx < BW_; bx += 4)
		{
			u8 const *p = f[at] + ((by - PAD) * BW_ + bx) * 3;
			M8 s[12], z = _mm_setzero_si64(), w0 = SP(23);
			int w = 23;
			u32 *o = A_(by) + bx;
			for (k = -BACK; k <= BACK; k++)
				if (k && at + k >= 0 && at + k < n)
				{
					u8 const *q = f[at + k] + (p - f[at]);
					M8 d = z, g;
					int v;
#define SA(j) \
	_mm_add_pi32(_mm_sad_pu8(*mm(p + (j) * BW_ * 3), *mm(q + (j) * BW_ * 3)), \
		_mm_sad_pu8(_mm_cvtsi32_si64(*(int const *)(p + (j) * BW_ * 3 + 8)), _mm_cvtsi32_si64(*(int const *)(q + (j) * BW_ * 3 + 8))))
					d = _mm_add_pi32(SA(0), SA(1));
					if (_mm_cvtsi64_si32(d) >= 120) continue;
					d = _mm_add_pi32(d, _mm_add_pi32(SA(2), SA(3)));
					v = _mm_cvtsi64_si32(d);
					if (v >= 120) continue;
					v = wt[v];
					if (!v) continue;
					if (w == 23)
						for (j = 0; j < 4; j++)
						{
							M8 a = *mm(p + j * BW_ * 3), b = _mm_cvtsi32_si64(*(int const *)(p + j * BW_ * 3 + 8));
							s[j * 3] = _mm_mullo_pi16(_mm_unpacklo_pi8(a, z), w0);
							s[j * 3 + 1] = _mm_mullo_pi16(_mm_unpackhi_pi8(a, z), w0);
							s[j * 3 + 2] = _mm_mullo_pi16(_mm_unpacklo_pi8(b, z), w0);
						}
					w += v;
					g = SP(v);
					for (j = 0; j < 4; j++)
					{
						M8 a = *mm(q + j * BW_ * 3), b = _mm_cvtsi32_si64(*(int const *)(q + j * BW_ * 3 + 8));
						s[j * 3] = _mm_add_pi16(s[j * 3], _mm_mullo_pi16(_mm_unpacklo_pi8(a, z), g));
						s[j * 3 + 1] = _mm_add_pi16(s[j * 3 + 1], _mm_mullo_pi16(_mm_unpackhi_pi8(a, z), g));
						s[j * 3 + 2] = _mm_add_pi16(s[j * 3 + 2], _mm_mullo_pi16(_mm_unpacklo_pi8(b, z), g));
					}
				}
			for (j = 0; j < 4; j++, o += AW)
			{
				u8 t[16];
				u8 const *q = p + j * BW_ * 3;
				if (w > 23)
				{
					M8 r = SP(rec[w]), h = SP(8);
#define NR(v) _mm_srli_pi16(_mm_add_pi16(_mm_mulhi_pu16(v, r), h), 4)
					*(M8 *)t = _mm_packs_pu16(NR(s[j * 3]), NR(s[j * 3 + 1]));
					*(int *)(t + 8) = _mm_cvtsi64_si32(_mm_packs_pu16(NR(s[j * 3 + 2]), z));
					q = t;
				}
				o[0] = *(u32 const *)q & 0xFFFFFF;
				o[1] = *(u32 const *)(q + 3) & 0xFFFFFF;
				o[2] = *(u32 const *)(q + 6) & 0xFFFFFF;
				o[3] = *(u32 const *)(q + 8) >> 8;
			}
		}
	for (by = PAD; by < SH - PAD; by++)
	{
		u32 *o = A_(by);
		for (i = 0; i < MG; i++) o[-1 - i] = o[0], o[BW_ + i] = o[BW_ - 1];
	}
	for (i = 0; i < PAD; i++)
	{
		memcpy(A + i * AW, A + PAD * AW, AW * 4);
		memcpy(A + (SH - 1 - i) * AW, A + (SH - PAD - 1) * AW, AW * 4);
	}
}
/* EG: 1 where the brightness changes by 18 or more within 3x3. T: slopes gathered over 2x2 dots, blurred */
static void edges(u32 const *A, u8 *LU, u8 *EG, __m128 *T, __m128 *T2)
{
	int x, y, i;
	static u8 row[SH + 8], l0[BW_ + 16], h0[BW_ + 16];
	for (y = 0; y < SH; y++)
	{
		u32 const *a = A_(y);
		u8 *l = LU + y * BW_;
		for (x = 0; x < BW_; x++)
		{
			u32 v = a[x];
			l[x] = (u8)(((v & 255) * 77 + (v >> 8 & 255) * 150 + (v >> 16) * 29 + 128) >> 8);
		}
	}
	memset(row, 0, sizeof row);
	memset(EG, 0, BW_);
	memset(EG + (SH - 1) * BW_, 0, BW_);
	for (y = 1; y < SH - 1; y++)
	{
		u8 const *l = LU + y * BW_;
		M8 any = _mm_setzero_si64(), one = _mm_set1_pi8(1), th = _mm_set1_pi8(17), z = any;
		u8 *e = EG + y * BW_;
		for (x = 0; x < BW_; x += 8)
		{
			M8 a = *mm(l + x - BW_), b = *mm(l + x), c = *mm(l + x + BW_);
			*(M8 *)(l0 + 8 + x) = _mm_min_pu8(a, _mm_min_pu8(b, c));
			*(M8 *)(h0 + 8 + x) = _mm_max_pu8(a, _mm_max_pu8(b, c));
		}
		l0[7] = l0[8];
		h0[7] = h0[8];
		l0[BW_ + 8] = l0[BW_ + 7];
		h0[BW_ + 8] = h0[BW_ + 7];
		for (x = 0; x < BW_; x += 8)
		{
			u8 *q = l0 + 8 + x, *r = h0 + 8 + x;
			M8 d = _mm_subs_pu8(
				_mm_max_pu8(*mm(r), _mm_max_pu8(*mm(r - 1), *mm(r + 1))), _mm_min_pu8(*mm(q), _mm_min_pu8(*mm(q - 1), *mm(q + 1))));
			d = _mm_min_pu8(_mm_subs_pu8(d, th), one);
			any = _mm_or_si64(any, d);
			*(M8 *)(e + x) = d;
		}
		row[y + 4] = _mm_cvtsi64_si32(_mm_packs_pi16(any, any)) != 0;
		(void)z;
		e[0] = e[BW_ - 1] = 0;
	}
	_mm_empty();
	for (y = 0; y < CC; y++)
	{
		int need = 0;
		__m128 *o = T2 + y * CW;
		for (i = -4; i <= 5; i++)
		{
			int k = y * 2 + i;
			if (k >= 0 && k < SH && row[k + 4]) need = 1;
		}
		if (!need) continue;
		{
			static float q[CW + 2][4];
			int j;
			memset(q, 0, sizeof q);
			for (j = 0; j < 2; j++)
			{
				int Y = y * 2 + j;
				u8 const *l = LU + Y * BW_, *u = Y ? l - BW_ : l, *d = Y < SH - 1 ? l + BW_ : l;
				int s0 = u[0] + 2 * l[0] + d[0], s1 = s0, d0 = d[0] - u[0], d1 = d0;
				for (x = 0; x < BW_; x++)
				{
					int b = x < BW_ - 1 ? x + 1 : x, s2 = u[b] + 2 * l[b] + d[b], d2 = d[b] - u[b], gx = s2 - s0, gy = d0 + 2 * d1 + d2;
					s0 = s1;
					s1 = s2;
					d0 = d1;
					d1 = d2;
					if (gx | gy)
					{
						float *z = q[(x >> 1) + 1], X = (float)gx, Y_ = (float)gy;
						z[0] += X * X;
						z[1] += X * Y_;
						z[2] += Y_ * Y_;
					}
				}
			}
			memcpy(q[0], q[1], 16);
			memcpy(q[CW + 1], q[CW], 16);
			for (x = 0; x < CW; x++)
				o[x] = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(q[x + 1]), _mm_set1_ps(.65f / 256)),
					_mm_mul_ps(_mm_add_ps(_mm_loadu_ps(q[x]), _mm_loadu_ps(q[x + 2])), _mm_set1_ps(.175f / 256)));
		}
	}
	for (y = 0; y < CC; y++)
	{
		int need = 0;
		__m128 const *o = T2 + y * CW, *u = y ? o - CW : o, *d = y < CC - 1 ? o + CW : o;
		for (i = -2; i <= 3; i++)
		{
			int k = y * 2 + i;
			if (k >= 0 && k < SH && row[k + 4]) need = 1;
		}
		if (!need) continue;
		for (x = 0; x < CW; x++)
			T[y * CW + x] = _mm_add_ps(_mm_mul_ps(o[x], _mm_set1_ps(.65f)), _mm_mul_ps(_mm_add_ps(u[x], d[x]), _mm_set1_ps(.175f)));
	}
}
static float root(float v) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(v))); }
/* ---- DXT1 ---- */
static u16 T5[256], T6[256], Q5[256], Q6[256];
static void tabs(void)
{
	int v, p, q, k;
	for (v = 0; v < 256; v++)
	{
		int b5 = 99999, b6 = 99999;
		for (p = 0; p < 64; p++)
			for (q = p > 3 ? p - 3 : 0; q < 64 && q <= p + 3; q++)
			{
				if (p < 32 && q < 32)
				{
					k = ((p << 3 | p >> 2) * 2 + (q << 3 | q >> 2)) / 3 - v;
					if (k < 0) k = -k;
					k = k * 8 + (p > q ? p - q : q - p);
					if (k < b5) b5 = k, T5[v] = (u16)(p << 8 | q);
				}
				k = ((p << 2 | p >> 4) * 2 + (q << 2 | q >> 4)) / 3 - v;
				if (k < 0) k = -k;
				k = k * 8 + (p > q ? p - q : q - p);
				if (k < b6) b6 = k, T6[v] = (u16)(p << 8 | q);
			}
		Q5[v] = (u16)((v * 31 + 127) / 255);
		Q6[v] = (u16)((v * 63 + 127) / 255);
	}
}
static int cl8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static int P5(int r, int g, int b) { return Q5[cl8(r)] << 11 | Q6[cl8(g)] << 5 | Q5[cl8(b)]; }
static u32 X8(int c)
{
	int r = c >> 11, g = c >> 5 & 63, b = c & 31;
	return (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16;
}
static u32 pick(M8 const *px, int c0, int c1) /* px: 16 dots as shorts */
{
	M8 z = _mm_setzero_si64(), a = _mm_unpacklo_pi8(_mm_cvtsi32_si64(X8(c0)), z),
	   d = _mm_sub_pi16(_mm_unpacklo_pi8(_mm_cvtsi32_si64(X8(c1)), z), a), t = _mm_madd_pi16(d, d), o = _mm_madd_pi16(a, d);
	int len = _mm_cvtsi64_si32(_mm_add_pi32(t, _mm_srli_si64(t, 32))), i;
	u32 m = 0;
	M8 T1, T2, T3;
	int of = _mm_cvtsi64_si32(_mm_add_pi32(o, _mm_srli_si64(o, 32)));
	T1 = _mm_set1_pi32(of + len / 6);
	T2 = _mm_set1_pi32(of + len / 2);
	T3 = _mm_set1_pi32(of + len * 5 / 6);
	for (i = 14; i >= 0; i -= 2)
	{
		M8 p = _mm_madd_pi16(px[i], d), q = _mm_madd_pi16(px[i + 1], d), s = _mm_add_pi32(_mm_unpacklo_pi32(p, q), _mm_unpackhi_pi32(p, q)),
		   k1 = _mm_cmpgt_pi32(s, T1), k2 = _mm_cmpgt_pi32(s, T2), k3 = _mm_cmpgt_pi32(s, T3);
		/* 0 -> 0, 1 -> 2, 2 -> 3, 3 -> 1: high bit = k1 and not k3, low bit = k2 */
		M8 r = _mm_or_si64(_mm_and_si64(_mm_andnot_si64(k3, k1), _mm_set1_pi32(2)), _mm_and_si64(k2, _mm_set1_pi32(1)));
		r = _mm_or_si64(r, _mm_srli_si64(r, 30));
		m = m << 4 | (_mm_cvtsi64_si32(r) & 15);
	}
	return m;
}
static void block(u32 const *s, u32 *o) /* four rows of PW dots */
{
	M8 a = *mm(s), f = _mm_unpacklo_pi32(a, a), d = _mm_setzero_si64(), lo = f, hi = f, z = d;
	int j, c0, c1, rg;
	u32 idx, l, h, sp;
	for (j = 0; j < 4; j++)
	{
		M8 p = *mm(s + j * OW), q = *mm(s + j * OW + 2);
		d = _mm_or_si64(d, _mm_or_si64(_mm_xor_si64(p, f), _mm_xor_si64(q, f)));
		lo = _mm_min_pu8(lo, _mm_min_pu8(p, q));
		hi = _mm_max_pu8(hi, _mm_max_pu8(p, q));
	}
	lo = _mm_min_pu8(lo, _mm_srli_si64(lo, 32));
	hi = _mm_max_pu8(hi, _mm_srli_si64(hi, 32));
	l = _mm_cvtsi64_si32(lo);
	h = _mm_cvtsi64_si32(hi);
	sp = h - l;
	c0 = P5(h & 255, h >> 8 & 255, h >> 16 & 255);
	c1 = P5(l & 255, l >> 8 & 255, l >> 16 & 255);
	if (c0 == c1 || !sp)
	{
		int r = ((l & 255) + (h & 255) + 1) >> 1, g = ((l >> 8 & 255) + (h >> 8 & 255) + 1) >> 1,
			b = ((l >> 16 & 255) + (h >> 16 & 255) + 1) >> 1;
		c0 = (T5[r] >> 8) << 11 | (T6[g] >> 8) << 5 | T5[b] >> 8;
		c1 = (T5[r] & 255) << 11 | (T6[g] & 255) << 5 | (T5[b] & 255);
		idx = 0xAAAAAAAA;
		if (c0 < c1)
		{
			int t = c0;
			c0 = c1;
			c1 = t;
			idx = 0xFFFFFFFF;
		}
		if (c0 == c1) idx = 0;
		o[0] = c0 | c1 << 16;
		o[1] = idx;
		return;
	}
	{
		M8 px[16], mid = _mm_srli_pi16(_mm_add_pi16(_mm_unpacklo_pi8(lo, z), _mm_unpacklo_pi8(hi, z)), 1);
		int cr, cb;
		for (j = 0; j < 4; j++)
		{
			M8 p = *mm(s + j * OW), q = *mm(s + j * OW + 2);
			px[j * 4] = _mm_unpacklo_pi8(p, z);
			px[j * 4 + 1] = _mm_unpackhi_pi8(p, z);
			px[j * 4 + 2] = _mm_unpacklo_pi8(q, z);
			px[j * 4 + 3] = _mm_unpackhi_pi8(q, z);
		}
		cr = cb = 0;
		for (j = 0; j < 16; j += 1)
		{
			M8 v = _mm_sub_pi16(px[j], mid);
			int rgx = _mm_cvtsi64_si32(v), r = (short)rgx, g = rgx >> 16, b = (short)_mm_extract_pi16(v, 2);
			cr += r * g;
			cb += b * g;
		}
		rg = (h & 255) - (l & 255) + (h >> 8 & 255) - (l >> 8 & 255) + (h >> 16) - (l >> 16);
		{
			int r0 = h & 255, r1 = l & 255, g0 = h >> 8 & 255, g1 = l >> 8 & 255, b0 = h >> 16 & 255, b1 = l >> 16 & 255, t;
			if (cr < 0) t = r0, r0 = r1, r1 = t;
			if (cb < 0) t = b0, b0 = b1, b1 = t;
			c0 = P5(r0, g0, b0);
			c1 = P5(r1, g1, b1);
		}
		idx = pick(px, c0, c1);
		if (rg > 12)
		{
			static short const wa[4] = { 3, 0, 2, 1 };
			M8 SA_ = z, SB = z;
			int aa = 0, bb = 0, ab = 0, n0, n1;
			float dt;
			short A[4], B[4];
			for (j = 0; j < 16; j++)
			{
				int k = wa[idx >> (j * 2) & 3], q = 3 - k;
				aa += k * k;
				bb += q * q;
				ab += k * q;
				SA_ = _mm_add_pi16(SA_, _mm_mullo_pi16(px[j], SP(k)));
				SB = _mm_add_pi16(SB, px[j]);
			}
			*(M8 *)A = SA_;
			*(M8 *)B = _mm_sub_pi16(_mm_add_pi16(SB, _mm_add_pi16(SB, SB)), SA_);
			dt = (float)(aa * bb - ab * ab);
			if (dt > 0)
			{
				dt = 3 / dt;
#define E0(c) (int)((A[c] * bb - B[c] * ab) * dt + .5f)
#define E1(c) (int)((B[c] * aa - A[c] * ab) * dt + .5f)
				n0 = P5(E0(0), E0(1), E0(2));
				n1 = P5(E1(0), E1(1), E1(2));
				if (n0 != n1 && (n0 != c0 || n1 != c1))
				{
					c0 = n0;
					c1 = n1;
					idx = pick(px, c0, c1);
				}
			}
		}
	}
	if (c0 < c1)
	{
		int t = c0;
		c0 = c1;
		c1 = t;
		idx ^= 0x55555555;
	}
	if (c0 == c1) idx = 0;
	o[0] = c0 | c1 << 16;
	o[1] = idx;
}
/* ---- the picture ---- */
static u32 RG[16][PW], lo2[2][AW], hi2[2][AW], O[4][OW];
static int film_large_edges;
static M8 K2[2][4];
static void phase(void)
{
	int i;
	float f, w[4], a[2][4] = { { 0 } };
	int p, s;
	for (p = 0; p < 2; p++)
		for (s = 0; s < 2; s++)
		{
			f = (p ? .125f : .625f) + s * .25f;
			w[0] = ((-.5f * f + 1) * f - .5f) * f;
			w[1] = (1.5f * f - 2.5f) * f * f + 1;
			w[2] = ((-1.5f * f + 2) * f + .5f) * f;
			w[3] = (.5f * f - .5f) * f * f;
			for (i = 0; i < 4; i++) a[p][i] += w[i] * .5f;
		}
	for (p = 0; p < 2; p++)
		for (i = 0; i < 4; i++) K2[p][i] = SP((int)(a[p][i] * 16384 + (a[p][i] < 0 ? -.5f : .5f)));
	_mm_empty();
}
static void plain(u32 const *A, int Y) /* row Y of the enlarged picture into the window */
{
	static M8 r[BW_ + 8];
	int x, iy = (Y >> 1) + PAD - (Y & 1 ? 0 : 1);
	M8 z = _mm_setzero_si64(), h = SP(8);
	M8 const *k = K2[Y & 1];
	u32 const *p = A_(iy - 1);
	u32 *o = RG[Y & 15] + 16;
	/* values x64, weights 1 = 16384: x16 after this */
#define U6(v) _mm_slli_pi16(_mm_unpacklo_pi8(_mm_cvtsi32_si64(v), z), 7)
	for (x = 0; x < BW_; x += 2)
	{
		M8 a = *mm(p + x), b = *mm(p + x + AW), c = *mm(p + x + 2 * AW), d = *mm(p + x + 3 * AW);
#define LO(v) _mm_slli_pi16(_mm_unpacklo_pi8(v, z), 6)
#define HI(v) _mm_slli_pi16(_mm_unpackhi_pi8(v, z), 6)
		r[x + 2] = _mm_slli_pi16(_mm_add_pi16(_mm_add_pi16(_mm_mulhi_pi16(LO(a), k[0]), _mm_mulhi_pi16(LO(b), k[1])),
									 _mm_add_pi16(_mm_mulhi_pi16(LO(c), k[2]), _mm_mulhi_pi16(LO(d), k[3]))),
			1);
		r[x + 3] = _mm_slli_pi16(_mm_add_pi16(_mm_add_pi16(_mm_mulhi_pi16(HI(a), k[0]), _mm_mulhi_pi16(HI(b), k[1])),
									 _mm_add_pi16(_mm_mulhi_pi16(HI(c), k[2]), _mm_mulhi_pi16(HI(d), k[3]))),
			1);
	}
	r[0] = r[1] = r[2];
	r[BW_ + 2] = r[BW_ + 3] = r[BW_ + 1];
	h = SP(6);
	for (x = 0; x < BW_; x++)
	{
		M8 const *q = r + x;
#define T4(q, k) \
	_mm_srai_pi16(_mm_add_pi16(_mm_add_pi16(_mm_add_pi16(_mm_mulhi_pi16((q)[0], (k)[0]), _mm_mulhi_pi16((q)[1], (k)[1])), \
								   _mm_add_pi16(_mm_mulhi_pi16((q)[2], (k)[2]), _mm_mulhi_pi16((q)[3], (k)[3]))), \
					  h), \
		3)
		*(M8 *)(o + x * 2) = _mm_packs_pu16(T4(q, K2[0]), T4(q + 1, K2[1]));
	}
	for (x = 0; x < 16; x++) o[-1 - x] = o[0], o[OW + x] = o[OW - 1];
}
static int lt[4];
static void lrow(u32 const *A, int y, u32 *l, u32 *h)
{
	u32 const *a = A_(y - 1) - 4;
	static u32 v0[AW], v1[AW];
	int x;
	for (x = 0; x < BW_ + 8; x += 2)
	{
		M8 p = *mm(a + x), q = *mm(a + x + AW), r = *mm(a + x + 2 * AW);
		*(M8 *)(v0 + x) = _mm_min_pu8(p, _mm_min_pu8(q, r));
		*(M8 *)(v1 + x) = _mm_max_pu8(p, _mm_max_pu8(q, r));
	}
	for (x = 2; x < BW_ + 6; x += 2)
	{
		*(M8 *)(l + x) = _mm_min_pu8(*mm(v0 + x), _mm_min_pu8(*mm(v0 + x - 1), *mm(v0 + x + 1)));
		*(M8 *)(h + x) = _mm_max_pu8(*mm(v1 + x), _mm_max_pu8(*mm(v1 + x - 1), *mm(v1 + x + 1)));
	}
}
static void limits(u32 const *A, int Y) /* darkest and brightest around, for row Y; every row of the film once */
{
	static u32 l[4][AW], h[4][AW];
	int x, k, y[2];
	u32 *L0, *L1, *H0, *H1;
	y[0] = (Y >> 1) + PAD;
	y[1] = Y & 1 ? y[0] + 1 : y[0] - 1;
	for (k = 0; k < 2; k++)
		if (lt[y[k] & 3] != y[k])
		{
			lt[y[k] & 3] = y[k];
			lrow(A, y[k], l[y[k] & 3], h[y[k] & 3]);
		}
	L0 = l[y[0] & 3];
	L1 = l[y[1] & 3];
	H0 = h[y[0] & 3];
	H1 = h[y[1] & 3];
	for (x = 2; x < BW_ + 6; x += 2)
	{
		M8 a = *mm(L0 + x), b = *mm(L1 + x);
		*(M8 *)(lo2[0] + x) = _mm_avg_pu8(a, _mm_avg_pu8(a, b));
		a = *mm(H0 + x);
		b = *mm(H1 + x);
		*(M8 *)(hi2[0] + x) = _mm_avg_pu8(a, _mm_avg_pu8(a, b));
	}
}
static void film_large(u8 *const *f, int n, int at, u32 *out, void *scratch)
{
	u8 *b = (u8 *)(((size_t)scratch + 63) & ~(size_t)63);
	u32 *A = (u32 *)b;
	u8 *LU, *EG;
	__m128 *T, *T2;
	int Y, x, i, top = -9;
	b += AW * SH * 4;
	T = (__m128 *)b;
	T2 = T + CW * CC;
	b = (u8 *)(T2 + CW * CC);
	LU = b;
	EG = b + BW_ * SH;
	if (!T5[255])
	{
		tabs();
		phase();
	}
	still(f, n, at, A);
	edges(A, LU, EG, T, T2);
	film_large_edges = 0;
	lt[0] = lt[1] = lt[2] = lt[3] = -1;
	for (Y = 0; Y < OH; Y++)
	{
		int y = Y >> 1, y1 = y + PAD, yq = Y & 1 ? y1 : y1 - 1, any = 0;
		u32 *o = O[Y & 3];
		u8 const *e = EG + yq * BW_;
		static u8 qf[BW_ + 16];
		M8 z = _mm_setzero_si64();
		if (!(Y & 3))
		{
			while (top < Y + 9)
			{
				top++;
				plain(A, top);
			}
		}
		memcpy(o, RG[Y & 15] + 16, OW * 4);
		{
			M8 v = z;
			for (x = 0; x < BW_; x += 8)
			{
				M8 q = _mm_or_si64(*mm(e + x), *mm(e + x + BW_));
				*(M8 *)(qf + 8 + x) = q;
				v = _mm_or_si64(v, q);
			}
			any = _mm_cvtsi64_si32(_mm_packs_pi16(v, v));
			qf[7] = qf[8];
			qf[BW_ + 8] = qf[BW_ + 7];
		}
		if (any)
		{
			limits(A, Y);
			for (x = 0; x < BW_; x++)
			{
				int L = qf[7 + x] | qf[8 + x], R = qf[8 + x] | qf[9 + x], sx = 0, sy = 0, K, cx, cy;
				float d[4], p, m, q, g, c;
				M8 l0, h0;
				if (!(L | R))
				{
					if (!(x & 7))
						while (x + 8 < BW_ && !(*(int *)(qf + 8 + x) | *(int *)(qf + 12 + x) | qf[16 + x])) x += 8;
					continue;
				}
				cx = x >> 1;
				cy = y1 >> 1;
				{
					int nx = x & 1 ? (cx < CW - 1 ? cx + 1 : cx)
						: cx       ? cx - 1
								   : cx,
						ny = y1 & 1 ? (cy < CC - 1 ? cy + 1 : cy)
						: cy        ? cy - 1
									: cy;
					__m128 const *t = T + cy * CW, *u = T + ny * CW;
					_mm_storeu_ps(d,
						_mm_add_ps(_mm_mul_ps(_mm_add_ps(_mm_mul_ps(t[cx], _mm_set1_ps(.75f)), _mm_mul_ps(t[nx], _mm_set1_ps(.25f))),
									   _mm_set1_ps(.75f)),
							_mm_mul_ps(_mm_add_ps(_mm_mul_ps(u[cx], _mm_set1_ps(.75f)), _mm_mul_ps(u[nx], _mm_set1_ps(.25f))),
								_mm_set1_ps(.25f))));
				}
				p = d[0];
				m = d[1];
				q = d[2];
				g = root((p - q) * (p - q) + 4 * m * m);
				c = g / (p + q + 4.f);
				{
					float len = (c - .45f) * 3, G;
					if (len > 1) len = 1;
					if (len > .03f)
					{
						float co = -(p - q) / g, a, s;
						if (co > .9999f) co = .9999f;
						if (co < -.9999f) co = -.9999f;
						a = root(.5f + .5f * co);
						s = root(.5f - .5f * co);
						if (m > 0) s = -s;
						len *= .75f * 1.36f * 32;
						a *= len;
						s *= len;
						sx = (int)(a < 0 ? a - .5f : a + .5f);
						sy = (int)(s < 0 ? s - .5f : s + .5f);
					}
					G = c * 2 - .4f;
					G = G < 0 ? 0 : G > 1 ? 1 : G;
#ifndef GAIN
#define GAIN 2.3f
#endif
					K = (int)(G * GAIN * 81.92f + .5f);
				}
				l0 = _mm_cvtsi32_si64(lo2[0][x + 4]);
				h0 = _mm_cvtsi32_si64(hi2[0][x + 4]);
				for (i = 0; i < 2; i++)
					if (i ? R : L)
					{
						int X = x * 2 + i, k;
						M8 l = _mm_cvtsi32_si64(lo2[0][x + 4 + (i ? 1 : -1)]), h = _mm_cvtsi32_si64(hi2[0][x + 4 + (i ? 1 : -1)]), Z, md, r,
						   gn;
						film_large_edges++;
						l = _mm_unpacklo_pi8(_mm_avg_pu8(l0, _mm_avg_pu8(l0, l)), z);
						h = _mm_unpacklo_pi8(_mm_avg_pu8(h0, _mm_avg_pu8(h0, h)), z);
						if (sx | sy)
						{
							static short const tp[5] = { 31, 60, 74, 60, 31 };
							Z = SP(128);
							for (k = -2; k <= 2; k++)
							{
								int u = X * 16 + sx * k, v = Y * 16 + sy * k;
								if (!k)
									Z = _mm_add_pi16(Z, _mm_mullo_pi16(_mm_unpacklo_pi8(_mm_cvtsi32_si64(RG[Y & 15][16 + X]), z), SP(74)));
								else
								{
									int fx = u & 15, fy = v & 15;
									u32 const *a = RG[(v >> 4) & 15] + 16 + (u >> 4), *b_ = RG[((v >> 4) + 1) & 15] + 16 + (u >> 4);
									M8 A0 = *mm(a), B0 = *mm(b_), f0 = SP(16 - fx), f1 = SP(fx), t, w;
									t = _mm_add_pi16(
										_mm_mullo_pi16(_mm_unpacklo_pi8(A0, z), f0), _mm_mullo_pi16(_mm_unpackhi_pi8(A0, z), f1));
									w = _mm_add_pi16(
										_mm_mullo_pi16(_mm_unpacklo_pi8(B0, z), f0), _mm_mullo_pi16(_mm_unpackhi_pi8(B0, z), f1));
									t = _mm_add_pi16(_mm_mullo_pi16(t, SP(16 - fy)), _mm_mullo_pi16(w, SP(fy)));
									Z = _mm_add_pi16(Z, _mm_mullo_pi16(_mm_srli_pi16(_mm_adds_pu16(t, SP(128)), 8), SP(tp[k + 2])));
								}
							}
							Z = _mm_srli_pi16(Z, 8);
						}
						else
							Z = _mm_unpacklo_pi8(_mm_cvtsi32_si64(RG[Y & 15][16 + X]), z);
						md = _mm_add_pi16(l, h);
						r = _mm_min_pi16(_mm_subs_pu16(_mm_sub_pi16(h, l), SP(20)), SP(50));
						gn = _mm_add_pi16(_mm_mullo_pi16(r, SP(K)), SP(4096));
						/* middle + (value - middle) * gain, kept between the two */
						Z = _mm_mulhi_pi16(_mm_slli_pi16(_mm_sub_pi16(_mm_add_pi16(Z, Z), md), 4), gn);
						Z = _mm_srai_pi16(_mm_add_pi16(_mm_add_pi16(Z, md), SP(1)), 1);
						Z = _mm_max_pi16(l, _mm_min_pi16(h, Z));
						o[X] = _mm_cvtsi64_si32(_mm_packs_pu16(Z, Z));
					}
			}
		}
		if ((Y & 3) == 3)
		{
			for (x = 0; x < OW; x += 4, out += 2) block(O[0] + x, out);
		}
	}
	_mm_empty();
}
