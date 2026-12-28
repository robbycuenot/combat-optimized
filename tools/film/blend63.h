/* in-between picture from a ready motion table: one entry per 4x4 dots, eighths of a dot; whole numbers, a block at a time */
typedef struct {
	short x, y;
	u8 r, z;
} cell; /* half the way there; r: how much the first picture counts where the two differ, of 32 */
enum { CX = W / 4, CY = H / 4, C0 = 0, C1 = 120 }; /* C0..C1: the rows of cells that are drawn */
static cell CT[CX * CY];
static void tocells(const float *M)
{
	int x, y, i, j;
	for (y = 0; y < CY; y++)
		for (x = 0; x < CX; x++)
		{
			const float *q[16], *m = 0;
			cell *c = CT + y * CX + x;
			float A = 0, B = 0, best = 1e9f, g;
			for (i = 0; i < 16; i++) q[i] = M + ((y * 4 + (i >> 2)) * W + x * 4 + (i & 3)) * 4;
			for (i = 0; i < 16; i++)
			{
				float d = 0;
				for (j = 0; j < 16; j++) d += fabsf(q[i][0] - q[j][0]) + fabsf(q[i][1] - q[j][1]);
				if (d < best) best = d, m = q[i];
			}
			for (j = -4; j < 8; j++)
				for (i = -4; i < 8; i++)
				{
					const float *z = M + (CL(y * 4 + j, 0, H - 1) * W + CL(x * 4 + i, 0, W - 1)) * 4;
					A += z[2];
					B += z[3];
				}
			g = A / (A + B + 1e-9f) * 32;
			c->x = (short)(fl(m[0] * 8 + .5f));
			c->y = (short)(fl(m[1] * 8 + .5f));
			c->r = (u8)(int)(g + .5f);
		}
}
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
int blend63_n;
static void blend63(const u8 *const *I, const u8 *const *pp, const float *ov, u8 *o)
{
	int cx, cy, k, i, j;
	if (!GN[0]) init63();
	blend63_n = 0;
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
					blend63_n++;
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
