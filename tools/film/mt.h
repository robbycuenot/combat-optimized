/* the motion table's packing: every cell against the middle of its neighbours, adaptive bits (a small range coder). MT_ENC adds the packer.
 */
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
#ifdef MT_ENC
typedef struct {
	unsigned long long low;
	unsigned range;
	u8 *p;
	int cache, pend;
} mte;
static void eflush(mte *e)
{
	if (e->low < 0xFF000000ull || e->low >> 32)
	{
		int c = (int)(e->low >> 32);
		if (e->cache >= 0) *e->p++ = (u8)(e->cache + c);
		while (e->pend)
		{
			*e->p++ = (u8)(0xFF + c);
			e->pend--;
		}
		e->cache = (int)(e->low >> 24 & 255);
	}
	else
		e->pend++;
	e->low = (e->low & 0xFFFFFF) << 8;
}
static void ebit(mte *e, unsigned short *p, int b)
{
	unsigned q = (e->range >> 11) * *p;
	if (!b)
	{
		e->range = q;
		*p += (2048 - *p) >> 5;
	}
	else
	{
		e->low += q;
		e->range -= q;
		*p -= *p >> 5;
	}
	while (e->range < 1u << 24)
	{
		e->range <<= 8;
		eflush(e);
	}
}
static void eval_(mte *e, mtm *m, int c, int k, int v)
{
	int n = 0, i, a = v < 0 ? -v : v;
	ebit(e, &m->z[c][k], v != 0);
	if (!v) return;
	ebit(e, &m->sg[c], v < 0);
	while (a >> (n + 1)) n++;
	for (i = 0; i < n; i++) ebit(e, &m->ex[c][k][i], 1);
	if (n < 13) ebit(e, &m->ex[c][k][n], 0);
	for (i = n - 1; i >= 0; i--) ebit(e, &m->ma[c][k][i], a >> i & 1);
}
static int mt_pack(const cell *C, u8 *out)
{
	static u8 h[CX + 2];
	mtm m;
	mte e = { 0, ~0u, out, -1, 0 };
	int x, y, i;
	mt_reset(&m);
	memset(h, 0, sizeof h);
	for (y = C0; y < C1; y++)
	{
		int left = 0;
		for (x = 0; x < CX; x++)
		{
			const cell *c = C + y * CX + x;
			cell q;
			int k = left + h[x + 1] + h[x + 2], a, b, f;
			mt_pred(C, x, y, &q);
			a = c->x - q.x;
			b = c->y - q.y;
			f = a || b;
			ebit(&e, &m.flag[k], f);
			if (f)
			{
				eval_(&e, &m, 0, k > 1 ? 2 : k, a);
				eval_(&e, &m, 1, a ? a > 2 || a < -2 ? 2 : 1 : 0, b);
			}
			h[x + 1] = (u8)f;
			left = f;
			ebit(&e, &m.rf[f], c->r != q.r);
			if (c->r != q.r)
			{
				int t = 1;
				for (i = 3; i >= 0; i--)
				{
					int z = c->r / 4 >> i & 1;
					ebit(&e, &m.rt[t], z);
					t = t << 1 | z;
				}
			}
		}
		h[0] = h[1];
	}
	for (i = 0; i < 5; i++) eflush(&e);
	return (int)(e.p - out);
}
/* where the neighbours' motion draws the same picture, take it: fewer numbers to keep */
static void prune(const u8 *const *I, cell *C)
{
	int x, y, i;
	if (!GN[0]) init63();
	for (y = C0; y < C1; y++)
		for (x = 0; x < CX; x++)
		{
			cell *c = C + y * CX + x, q;
			__m64 A[16], B[16], E[16], F_[16];
			static u8 pp[W];
			int s = 0, mx = 0, dm = 0;
			c->r = (u8)((c->r + 2) / 4 * 4);
			mt_pred(C, x, y, &q);
			side(I[0], pp, x * 32 - c->x, y * 32 - c->y, 0, A);
			side(I[1], pp, x * 32 + c->x, y * 32 + c->y, 0, B);
			side(I[0], pp, x * 32 - q.x, y * 32 - q.y, 0, E);
			side(I[1], pp, x * 32 + q.x, y * 32 + q.y, 0, F_);
			for (i = 0; i < 16; i++)
			{
				short a[4], b[4], e[4], f[4];
				int k;
				memcpy(a, A + i, 8);
				memcpy(b, B + i, 8);
				memcpy(e, E + i, 8);
				memcpy(f, F_ + i, 8);
				for (k = 0; k < 3; k++)
				{
					int d = abs(a[k] - e[k]), d2 = abs(b[k] - f[k]), z = abs(a[k] - b[k]);
					s += d + d2;
					if (d > mx) mx = d;
					if (d2 > mx) mx = d2;
					if (z > dm) dm = z;
				}
			}
			_mm_empty();
			if ((c->x != q.x || c->y != q.y) && s < 16 * 6 * 16 * PRS && mx < 16 * PRM)
			{
				c->x = q.x;
				c->y = q.y;
			}
			if (dm < 10 * 16) c->r = q.r;
		}
}
#endif
