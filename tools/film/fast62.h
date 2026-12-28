/* the motion most neighbours agree on: where all 25 nearly agree (most of the picture) their average is the answer */
static inline float hsum(__m128 v)
{
	__m128 t = _mm_add_ps(v, _mm_movehl_ps(v, v));
	return _mm_cvtss_f32(_mm_add_ss(t, _mm_shuffle_ps(t, t, 1)));
}
static inline __m128 _mm_castsi128_ps_(int i)
{
	union {
		int i;
		float f;
	} u;
	u.i = i;
	return _mm_set1_ps(u.f);
}
static void agree(float *M_, float *M2_)
{
	__m128 *M = (__m128 *)M_, *M2 = (__m128 *)M2_;
	static __m128 lo[W + 16], hi[W + 16], su[W + 16];
	int it, x, y, i, j;
	const __m128 am = _mm_castsi128_ps_((int)0x7FFFFFFF);
	for (it = 0; it < MED; it++)
	{
		int st = it == 0 ? 3 : it == 1 ? 2 : 1;
		const __m128 k = _mm_set_ps(0, .002f, 0, 0);
		for (i = 0; i < W * H; i++)
		{
			float *z = (float *)(M + i), *o = (float *)(M2 + i);
			o[0] = z[0];
			o[1] = z[1];
			o[2] = z[2] + z[3] + .002f;
			o[3] = 1;
		}
		(void)k;
		for (y = 0; y < H; y++)
		{
			int j0 = -2, j1 = 2;
			while (y + j0 * st < 0) j0++;
			while (y + j1 * st >= H) j1--;
			for (x = 0; x < W; x++)
			{
				const __m128 *q = M2 + (y + j0 * st) * W + x;
				__m128 v = *q, l = v, h = v, s = _mm_mul_ps(v, _mm_shuffle_ps(v, v, 0xFA));
				for (j = j0 + 1; j <= j1; j++)
				{
					q += st * W;
					v = *q;
					l = _mm_min_ps(l, v);
					h = _mm_max_ps(h, v);
					s = _mm_add_ps(s, _mm_mul_ps(v, _mm_shuffle_ps(v, v, 0xFA)));
				}
				lo[x] = l;
				hi[x] = h;
				su[x] = s;
			}
			for (x = 0; x < W; x++)
			{
				int i0 = -2, i1 = 2;
				__m128 l, h, s;
				float r[4];
				while (x + i0 * st < 0) i0++;
				while (x + i1 * st >= W) i1--;
				l = lo[x + i0 * st];
				h = hi[x + i0 * st];
				s = su[x + i0 * st];
				for (i = i0 + 1; i <= i1; i++)
				{
					l = _mm_min_ps(l, lo[x + i * st]);
					h = _mm_max_ps(h, hi[x + i * st]);
					s = _mm_add_ps(s, su[x + i * st]);
				}
				l = _mm_sub_ps(h, l);
				l = _mm_mul_ps(l, l);
				if (_mm_comilt_ss(_mm_add_ss(l, _mm_shuffle_ps(l, l, 1)), _mm_set_ss(1)))
				{
					_mm_storeu_ps(r, s);
					{
						float g = 1 / r[2], *m = (float *)(M + y * W + x);
						m[0] = r[0] * g;
						m[1] = r[1] * g;
					}
					continue;
				}
				{
					static __m128 vx_[7], vy_[7], w_[7];
					float *vx = (float *)vx_, *vy = (float *)vy_, *w = (float *)w_, best = 1e9f, ax = 0, ay = 0, aw = 0,
						  *m = (float *)(M + y * W + x);
					int n = 0, bi = 0, b, nb;
					const __m128 ten = _mm_set1_ps(10);
					for (j = j0; j <= j1; j++)
						for (i = i0; i <= i1; i++)
						{
							const float *z = (const float *)(M2 + (y + j * st) * W + x + i * st);
							vx[n] = z[0];
							vy[n] = z[1];
							w[n] = z[2];
							n++;
						}
					nb = (n + 3) >> 2;
					for (i = n; i < nb * 4; i++) vx[i] = vy[i] = w[i] = 0;
					for (i = 0; i < n; i++)
					{
						__m128 X, Y, q = _mm_setzero_ps();
						float t;
						if (i && vx[i] == vx[i - 1] && vy[i] == vy[i - 1]) continue;
						X = _mm_set1_ps(vx[i]);
						Y = _mm_set1_ps(vy[i]);
						for (b = 0; b < nb; b++)
							q = _mm_add_ps(q,
								_mm_mul_ps(w_[b],
									_mm_min_ps(
										ten, _mm_add_ps(_mm_and_ps(am, _mm_sub_ps(X, vx_[b])), _mm_and_ps(am, _mm_sub_ps(Y, vy_[b]))))));
						t = hsum(q);
						if (t < best) best = t, bi = i;
					}
					for (j = 0; j < n; j++)
						if (len2(vx[bi] - vx[j], vy[bi] - vy[j]) < 1)
						{
							ax += w[j] * vx[j];
							ay += w[j] * vy[j];
							aw += w[j];
						}
					m[0] = ax / aw;
					m[1] = ay / aw;
				}
			}
		}
	}
}
static void cub(const u8 *p, float x, float y, float *o);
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
static inline __m128 cubq(const u8 *p, float x, float y)
{
	int X = (int)(x * 64 + 64 * 64 + .5f) - 64 * 64, Y = (int)(y * 64 + 64 * 64 + .5f) - 64 * 64, ix = X >> 6, iy = Y >> 6, j;
	if (ix < 1 || iy < 1 || ix > W - 4 || iy > H - 3)
	{
		float o[4] = { 0 };
		_mm_empty();
		cub(p, x, y, o);
		o[3] = 0;
		return _mm_loadu_ps(o);
	}
	{
		const __m64 *k = KH[X & 63], *q = KV[Y & 63], z = _mm_setzero_si64();
		__m64 s = z;
		const u8 *u = p + ((iy - 1) * W + ix - 1) * 3;
#define D4(i) _mm_unpacklo_pi8(_mm_cvtsi32_si64(*(const int *)(u + (i) * 3)), z)
		for (j = 0; j < 4; j++, u += W * 3)
			s = _mm_add_pi16(s,
				_mm_mulhi_pi16(_mm_add_pi16(_mm_add_pi16(_mm_mullo_pi16(D4(0), k[0]), _mm_mullo_pi16(D4(1), k[1])),
								   _mm_add_pi16(_mm_mullo_pi16(D4(2), k[2]), _mm_mullo_pi16(D4(3), k[3]))),
					q[j]));
		{
			__m64 g = _mm_srai_pi16(s, 15);
			__m128 r = _mm_cvtpi32_ps(_mm_setzero_ps(), _mm_unpackhi_pi16(s, g));
			r = _mm_movelh_ps(r, r);
			r = _mm_cvtpi32_ps(r, _mm_unpacklo_pi16(s, g));
			return _mm_mul_ps(r, _mm_set1_ps(1 / 16.f));
		}
	}
}
static void blend(const u8 *const *I, const u8 *const *pp, const float *M, const float *ov, u8 *o)
{
	int x, y, k, c;
	const __m128 am = _mm_castsi128_ps_((int)0x7FFFFFFF);
	static const int px[9] = { 0, -1, 1, 0, 0, -1, 1, -1, 1 }, py[9] = { 0, 0, 0, -1, 1, -1, -1, 1, 1 };
	if (!_mm_cvtsi64_si32(KH[0][1])) cubinit();
	for (y = 0; y < H; y++)
		for (x = 0; x < W; x++)
		{
			const float *m0 = M + (y * W + x) * 4;
			__m128 S = _mm_setzero_ps();
			float SW = 0, r[4], v = ov ? ov[y * W + x] : 1;
			for (k = 0; k < 9; k++)
			{
				const float *m = m0;
				__m128 A, B;
				float xa, ya, xb, yb, df, t, wa, wb, g;
				if (k)
				{
					int Y = y + py[k] * OB, X = x + px[k] * OB;
					m = M + (CL(Y, 0, H - 1) * W + CL(X, 0, W - 1)) * 4;
					if (len2(m[0] - m0[0], m[1] - m0[1]) < .09f) continue;
				}
				xa = x - m[0];
				ya = y - m[1];
				xb = x + m[0];
				yb = y + m[1];
				A = cubq(I[0], xa, ya);
				B = cubq(I[1], xb, yb);
				df = hsum(_mm_and_ps(am, _mm_sub_ps(A, B))) * (1 / 3.f);
				t = CL((df - 10) * .05f, 0, 1);
				wa = .5f;
				if (t > 0) wa = (1 - t) * .5f + t * (m[2] / (m[2] + m[3] + 1e-9f));
				wb = 1 - wa;
				if (xa < 0 || ya < 0 || xa > W - 1 || ya > H - 1 || pp[0][x] != pp[0][CL((int)(xa + .5f), 0, W - 1)]) wa *= .001f;
				if (xb < 0 || yb < 0 || xb > W - 1 || yb > H - 1 || pp[1][x] != pp[1][CL((int)(xb + .5f), 0, W - 1)]) wb *= .001f;
				g = (k ? .6f : 2) / (4 + df);
				SW += g;
				g /= wa + wb;
				S = _mm_add_ps(S, _mm_add_ps(_mm_mul_ps(A, _mm_set1_ps(g * wa)), _mm_mul_ps(B, _mm_set1_ps(g * wb))));
			}
			S = _mm_add_ps(_mm_mul_ps(S, _mm_set1_ps(v / SW)), _mm_set1_ps(.5f));
			_mm_storeu_ps(r, _mm_min_ps(_mm_set1_ps(255), _mm_max_ps(_mm_setzero_ps(), S)));
			for (c = 0; c < 3; c++) o[(y * W + x) * 3 + c] = (u8)(int)r[c];
		}
	_mm_empty();
}
