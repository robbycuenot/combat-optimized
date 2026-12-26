/* logo13.h: the menu's logo redrawn as shapes from the player's own picture, at any size. Letters: outline traced, rim learnt along it, surface kept with its patches;
   glow and thin lines apart; at the end corrected until it shrinks to the (cleaned) original. */
#ifndef L13_ALLOC
#include <string.h>
#include <stdlib.h>
#define L13_ALLOC(n) malloc(n)
#define L13_FREE(p) free(p)
#endif
#ifndef L13_STEP
#define L13_STEP(done, all)
#endif
#ifndef L13_PART
#define L13_PART(tenths)	/* how far the tile at work is */
#endif
typedef float f32;
/* its own arithmetic: small, quick on a Pentium III, and the same on the PC and on the console */
static inline int fl13(f32 x) { int i = (int)x; return i - ((f32)i > x); }
static inline f32 exp13(f32 x)
{
	union { f32 f; int i; } u; f32 t, r; int i; if (x < -87.f) return 0; if (x > 87.f) x = 87.f; t = x * 1.44269504f; i = fl13(t); t -= i;
	r = 1.f + t * (.693147182f + t * (.240226460f + t * (.0555032721f + t * (.00967884948f + t * .00124396570f)))); u.i = (i + 127) << 23; return r * u.f;
}
static inline f32 cos13(f32 x) { __asm__("fcos" : "+t"(x)); return x; }
static inline f32 sin13(f32 x) { __asm__("fsin" : "+t"(x)); return x; }
static inline f32 atan13(f32 y, f32 x) { f32 r; __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
typedef struct { int w, h, c; f32 *p; } im13;
#define AT(m, x, y) ((m).p + ((y) * (m).w + (x)) * (m).c)
static int l13_failed;
static im13 im(int w, int h, int c) { im13 m = {w, h, c, 0}; m.p = L13_ALLOC((size_t)w * h * c * 4 + 16); if (!m.p) l13_failed = 1; else memset(m.p, 0, (size_t)w * h * c * 4); return m; }
static void un(im13 *m) { if (m->p) L13_FREE(m->p); m->p = 0; }
static int ci(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static f32 cf(f32 v, f32 a, f32 b) { return v < a ? a : v > b ? b : v; }
static f32 lum13(const f32 *p) { return p[0] * .299f + p[1] * .587f + p[2] * .114f; }

static im13 blur13(im13 a, f32 s)
{
	int r = (int)(3 * s + 1), x, y, i, c, n = a.c; f32 k[80], t = 0; im13 b = im(a.w, a.h, n), o = im(a.w, a.h, n); if (l13_failed) { un(&b); return o; }
	for (i = -r; i <= r; i++) t += k[i + r] = exp13(-.5f * (i / s) * (i / s)); for (i = 0; i <= 2 * r; i++) k[i] /= t;
	for (y = 0; y < a.h; y++) for (i = -r; i <= r; i++) { f32 *q = AT(a, 0, ci(y + i, 0, a.h - 1)), *d = AT(b, 0, y), g = k[i + r]; for (x = 0; x < a.w * n; x++) d[x] += g * q[x]; }
	{
		f32 *l = L13_ALLOC((a.w + 2 * r) * n * 4 + 16); if (!l) { l13_failed = 1; un(&b); return o; }
		for (y = 0; y < a.h; y++)
		{
			f32 *d = AT(o, 0, y), *q = AT(b, 0, y); for (x = 0; x < r; x++) for (c = 0; c < n; c++) { l[x * n + c] = q[c]; l[(a.w + r + x) * n + c] = q[(a.w - 1) * n + c]; } memcpy(l + r * n, q, a.w * n * 4);
			for (i = -r; i <= r; i++) { f32 *e = l + (i + r) * n, g = k[i + r]; for (x = 0; x < a.w * n; x++) d[x] += g * e[x]; }
		}
		L13_FREE(l);
	}
	un(&b); return o;
}
static im13 ext13(im13 a, int r, int max)
{
	int pass, x, y, i, c; im13 s = a;
	for (pass = 0; pass < 2; pass++) { im13 o = im(a.w, a.h, a.c); if (l13_failed) return o;
		for (y = 0; y < a.h; y++) for (x = 0; x < a.w; x++) { f32 *d = AT(o, x, y); memcpy(d, AT(s, x, y), 4 * a.c);
			for (i = -r; i <= r; i++) { f32 *q = pass ? AT(s, ci(x + i, 0, a.w - 1), y) : AT(s, x, ci(y + i, 0, a.h - 1)); for (c = 0; c < a.c; c++) if (max ? q[c] > d[c] : q[c] < d[c]) d[c] = q[c]; } }
		if (pass) un(&s); s = o; }
	return s;
}
static void wt13(f32 f, int lin, f32 *k) { if (lin) { k[0] = k[3] = 0; k[1] = 1 - f; k[2] = f; } else { k[0] = ((-.5f * f + 1) * f - .5f) * f; k[1] = (1.5f * f - 2.5f) * f * f + 1; k[2] = ((-1.5f * f + 2) * f + .5f) * f; k[3] = (.5f * f - .5f) * f * f; } }
static im13 grow13(im13 a, int W, int H, f32 s, int lin)	/* enlarged: cubic or straight */
{
	im13 t = im(a.w, H, a.c), o = im(W, H, a.c); int x, y, i, c; f32 k[4]; if (l13_failed) { un(&t); return o; }
	for (y = 0; y < H; y++) { f32 v = (y + .5f) / s - .5f; int iy = fl13(v); wt13(v - iy, lin, k); for (i = 0; i < 4; i++) if (k[i] != 0) { f32 *q = AT(a, 0, ci(iy - 1 + i, 0, a.h - 1)), *d = AT(t, 0, y); for (x = 0; x < a.w * a.c; x++) d[x] += k[i] * q[x]; } }
	for (x = 0; x < W; x++) { f32 v = (x + .5f) / s - .5f; int ix = fl13(v); wt13(v - ix, lin, k); for (i = 0; i < 4; i++) if (k[i] != 0) { int sx = ci(ix - 1 + i, 0, a.w - 1); for (y = 0; y < H; y++) { f32 *q = AT(t, sx, y), *d = AT(o, x, y); for (c = 0; c < a.c; c++) d[c] += k[i] * q[c]; } } }
	un(&t); return o;
}
static im13 shrink13(im13 a, int w, int h)	/* average over each old dot, parts of dots counted */
{
	im13 t = im(w, a.h, a.c), o = im(w, h, a.c); int x, y, i, c; f32 sx = (f32)a.w / w, sy = (f32)a.h / h; if (l13_failed) { un(&t); return o; }
	for (x = 0; x < w; x++) { f32 b = x * sx, e = b + sx; for (i = (int)b; i < e - 1e-3f && i < a.w; i++) { f32 g = ((i + 1 < e ? i + 1 : e) - (i > b ? i : b)) / sx; for (y = 0; y < a.h; y++) for (c = 0; c < a.c; c++) AT(t, x, y)[c] += g * AT(a, i, y)[c]; } }
	for (y = 0; y < h; y++) { f32 b = y * sy, e = b + sy; for (i = (int)b; i < e - 1e-3f && i < a.h; i++) { f32 g = ((i + 1 < e ? i + 1 : e) - (i > b ? i : b)) / sy, *q = AT(t, 0, i), *d = AT(o, 0, y); for (x = 0; x < w * a.c; x++) d[x] += g * q[x]; } }
	un(&t); return o;
}

/* ---- the original without the noise of its packing; each dot moves no further than the packing can have moved it */
static im13 clean13(im13 a)
{
	im13 o = im(a.w, a.h, 4); int x, y, i, j, c; f32 near2[49]; if (l13_failed) return o;
	for (i = 0; i < 49; i++) near2[i] = ((i / 7 - 3) * (i / 7 - 3) + (i % 7 - 3) * (i % 7 - 3)) / (2 * 1.5f * 1.5f);
	for (y = 0; y < a.h; y++) for (x = 0; x < a.w; x++)
	{
		f32 *p = AT(a, x, y), *d = AT(o, x, y), t[3] = {0, 0, 0}, w = 0, l = lum13(p); memcpy(d, p, 16); if (p[3] <= 0) continue;
		for (j = -3; j <= 3; j++) for (i = -3; i <= 3; i++)
		{
			f32 *q = AT(a, ci(x + i, 0, a.w - 1), ci(y + j, 0, a.h - 1)), e = near2[(j + 3) * 7 + i + 3], dl, u, s = 0; if (q[3] <= 8 || x + i < 0 || y + j < 0 || x + i >= a.w || y + j >= a.h) continue;
			dl = l - lum13(q); e += dl * dl / 162; if (e > 14) continue; u = (p[3] - q[3]) / 40; e += u * u / 2; for (c = 0; c < 3; c++) { u = p[c] - q[c] - dl; s += u * u; } e += s / (2 * 26 * 26); if (e > 14) continue;
			u = exp13(-e); w += u; for (c = 0; c < 3; c++) t[c] += u * q[c];
		}
		if (w > 0) for (c = 0; c < 3; c++) { f32 lo = 1e9f, hi = -1e9f, m; for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) { f32 v = AT(a, ci((x & ~3) + i, 0, a.w - 1), ci((y & ~3) + j, 0, a.h - 1))[c]; if (v < lo) lo = v; if (v > hi) hi = v; } m = (hi - lo) / 6 + 5; d[c] = (f32)fl13(cf(cf(t[c] / w, p[c] - m, p[c] + m), 0, 255) + .5f); }
	}
	return o;
}

/* ---- outlines */
typedef struct { f32 x, y; } pt13;
typedef struct { pt13 *p; int n; } line13;
#define L13_LEVEL 212.37f
#define L13_LINES 24
#define L13_STEPLEN .2f
static line13 l13_line[L13_LINES]; static int l13_lines, l13_x, l13_y;	/* and where the tile at work begins */
static f32 av13(im13 a, int x, int y) { return x < 0 || y < 0 || x >= a.w || y >= a.h ? 0 : AT(a, x, y)[3]; }
/* follows the border between dots inside and outside: the state is a dot inside and the direction of its neighbour outside */
static pt13 cross13(im13 a, int x, int y, int d) { static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1}; f32 p = av13(a, x, y), q = av13(a, x + dx[d], y + dy[d]), t = (L13_LEVEL - p) / (q - p); pt13 r = {x + dx[d] * t, y + dy[d] * t}; return r; }
static void trace13(im13 a)
{
	static const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1}; int x, y, n, k, cap = 6000; unsigned char *seen = L13_ALLOC(a.w * a.h); pt13 *b = L13_ALLOC(cap * sizeof(pt13)); l13_lines = 0;
	if (!seen || !b) { l13_failed = 1; if (seen) L13_FREE(seen); if (b) L13_FREE(b); return; } memset(seen, 0, a.w * a.h);
#define IN(x, y) (av13(a, x, y) >= L13_LEVEL)
	for (y = 0; y < a.h; y++) for (x = 0; x < a.w; x++) for (k = 0; k < 4; k++)
	{
		int cx = x, cy = y, d = k; if (!IN(x, y) || IN(x + dx[k], y + dy[k]) || seen[y * a.w + x] >> k & 1) continue; n = 0;
		do {	/* on to the next crossing, clockwise around the inside */
			int l = (d + 1) & 3, ax = cx + dx[l], ay = cy + dy[l], ox = ax + dx[d], oy = ay + dy[d], join; seen[cy * a.w + cx] |= 1 << d; if (n < cap) b[n++] = cross13(a, cx, cy, d);
			join = IN(ox, oy) && !IN(ax, ay) ? (av13(a, cx, cy) + av13(a, ax, ay) + av13(a, ox, oy) + av13(a, cx + dx[d], cy + dy[d])) / 4 >= L13_LEVEL : 0;
			if (IN(ax, ay)) { if (IN(ox, oy)) { cx = ox; cy = oy; d = (d + 3) & 3; } else { cx = ax; cy = ay; } }
			else if (join) { cx = ox; cy = oy; d = (d + 3) & 3; }
			else d = l;
		} while (!(cx == x && cy == y && d == k));
		if (n > 12 && l13_lines < L13_LINES) { line13 *o = &l13_line[l13_lines]; if (!(o->p = L13_ALLOC(n * sizeof(pt13)))) { l13_failed = 1; break; } memcpy(o->p, b, n * sizeof(pt13)); o->n = n; l13_lines++; }
	}
#undef IN
	L13_FREE(seen); L13_FREE(b);
}
static line13 even13(line13 c, f32 step)	/* closed line, points at even steps */
{
	f32 len = 0, at = 0, seg, t; int i, k; line13 o; for (i = 0; i < c.n; i++) { pt13 a = c.p[i], b = c.p[(i + 1) % c.n]; len += __builtin_sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)); }
	o.n = ci((int)(len / step + .5f), 4, 100000); o.p = L13_ALLOC(o.n * sizeof(pt13)); if (!o.p) { l13_failed = 1; o.n = 0; return o; }
	for (i = k = 0; i < c.n && k < o.n; i++) { pt13 a = c.p[i], b = c.p[(i + 1) % c.n]; seg = __builtin_sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)); while (k < o.n && (t = len * k / o.n) <= at + seg) { f32 f = seg > 0 ? (t - at) / seg : 0; o.p[k].x = a.x + (b.x - a.x) * f; o.p[k++].y = a.y + (b.y - a.y) * f; } at += seg; }
	while (k < o.n) o.p[k++] = c.p[0]; return o;
}
static int smooth13(const pt13 *c, int n, f32 s, pt13 *o)	/* open piece, its ends stay */
{
	int r = (int)(3 * s + 1), i, j; f32 k[160], t = 0; if (r > n - 1) r = n - 1; if (r > 79) r = 79; for (j = -r; j <= r; j++) t += k[j + r] = exp13(-.5f * (j / s) * (j / s));
	for (i = 0; i < n; i++) { f32 x = 0, y = 0; for (j = -r; j <= r; j++) { int q = i + j; pt13 v; if (q < 0) v.x = 2 * c[0].x - c[-q].x, v.y = 2 * c[0].y - c[-q].y; else if (q >= n) { q = 2 * n - 2 - q; v.x = 2 * c[n - 1].x - c[q].x; v.y = 2 * c[n - 1].y - c[q].y; } else v = c[q]; x += k[j + r] * v.x; y += k[j + r] * v.y; } o[i].x = x / t; o[i].y = y / t; }
	return n;
}
static void fair13(line13 *l)	/* corners found and kept, the rest smoothed */
{
	line13 c = even13(*l, L13_STEPLEN); int n = c.n, w = 10, i, j, k = 0, m = 0, corner[200], first[200], count[200]; f32 *ang = L13_ALLOC(n * 4 + 4); pt13 *o = L13_ALLOC((n * 3 + 400) * sizeof(pt13)), *t = L13_ALLOC((n + 8) * sizeof(pt13));
	if (!c.p || !ang || !o || !t) { l13_failed = 1; goto out; }
	for (i = 0; i < n; i++) { pt13 p = c.p[i], a = c.p[(i + n - w % n) % n], b = c.p[(i + w) % n]; f32 ax = p.x - a.x, ay = p.y - a.y, bx = b.x - p.x, by = b.y - p.y; ang[i] = __builtin_fabsf(atan13(ax * by - ay * bx, ax * bx + ay * by)); }
	for (i = 0; i < n; i++) { int top = ang[i] > .57596f; for (j = -(w / 2); top && j <= w / 2; j++) if (ang[(i + j + n) % n] > ang[i]) top = 0; if (top && k < 200 && (!k || i - corner[k - 1] > w / 2)) corner[k++] = i; }
	if (!k) { int r = (int)(3 * 13.f + 1); f32 g[80], s = 0; for (j = -r; j <= r; j++) s += g[j + r] = exp13(-.5f * (j / 13.f) * (j / 13.f)); for (i = 0; i < n; i++) { f32 x = 0, y = 0; for (j = -r; j <= r; j++) { pt13 v = c.p[((i + j) % n + n) % n]; x += g[j + r] * v.x; y += g[j + r] * v.y; } o[i].x = x / s; o[i].y = y / s; } m = n; }
	else
	{
		pt13 *s = o + n + 200; int u = 0;
		for (i = 0; i < k; i++) { int a = corner[i], b = i + 1 < k ? corner[i + 1] : corner[0] + n, cu = (b - a) / 4 < 5 ? (b - a) / 4 : 5, q = 0; f32 sg; for (j = a + cu; j <= b - cu; j++) t[q++] = c.p[j % n]; sg = q / 5.f < 8 ? q / 5.f : 8; first[i] = u; count[i] = q; if (q > 8) smooth13(t, q, sg, s + u); else memcpy(s + u, t, q * sizeof(pt13)); u += q; }
		for (i = 0; i < k; i++)
		{
			pt13 *p = s + first[i], *q = s + first[(i + 1) % k], e = p[count[i] - 1], b = q[0]; int d = 6; f32 tx, ty, ux, uy, det; memcpy(o + m, p, count[i] * sizeof(pt13)); m += count[i];
			if (d > count[i] - 1) d = count[i] - 1; if (d > count[(i + 1) % k] - 1) d = count[(i + 1) % k] - 1; if (d < 1) continue; tx = e.x - p[count[i] - 1 - d].x; ty = e.y - p[count[i] - 1 - d].y; ux = b.x - q[d].x; uy = b.y - q[d].y; det = -tx * uy + ty * ux;
			if (__builtin_fabsf(det) > .12f * __builtin_sqrtf((tx * tx + ty * ty) * (ux * ux + uy * uy))) { f32 f = (-(b.x - e.x) * uy + (b.y - e.y) * ux) / det, x = e.x + f * tx, y = e.y + f * ty, mx = x - (e.x + b.x) / 2, my = y - (e.y + b.y) / 2; if (mx * mx + my * my < 2.6f * 2.6f) { o[m].x = x; o[m++].y = y; } }
		}
	}
	L13_FREE(l->p); l->p = o; l->n = m; o = 0;
out: if (c.p) L13_FREE(c.p); if (ang) L13_FREE(ang); if (o) L13_FREE(o); if (t) L13_FREE(t);
}
/* how much of each dot lies inside the outlines: 6 lines per dot, exact along them */
#define L13_CROSS 64
static im13 cover13(int W, int H, f32 s)
{
	im13 o = im(W, H, 1), m = im(L13_CROSS, H * 6, 1); int y, i, j, n, z, *N = L13_ALLOC(H * 6 * sizeof(int) + 16); if (l13_failed || !N) { l13_failed = 1; un(&m); if (N) L13_FREE(N); return o; }
	memset(N, 0, H * 6 * sizeof(int));
	for (z = 0; z < l13_lines; z++)
	{
		line13 *l = &l13_line[z];
		for (i = 0; i < l->n; i++)
		{
			pt13 a = l->p[i], b = l->p[(i + 1) % l->n]; f32 ay = (a.y - l13_y + .5f) * s, by = (b.y - l13_y + .5f) * s, lo = ay < by ? ay : by, hi = ay < by ? by : ay; int e; if (hi < 0 || lo > H) continue;
			y = ci((int)(lo * 6) - 1, 0, H * 6); e = ci((int)(hi * 6) + 2, 0, H * 6);
			for (; y < e; y++) { f32 v = (y + .5f) / 6; if ((ay <= v) != (by <= v) && N[y] < L13_CROSS) AT(m, N[y]++, y)[0] = ((a.x - l13_x + (b.x - a.x) * (v - ay) / (by - ay)) + .5f) * s; }
		}
	}
	for (y = 0; y < H * 6; y++)
	{
		f32 *X = AT(m, 0, y), *d = AT(o, 0, y / 6); n = N[y];
		for (i = 1; i < n; i++) { f32 k = X[i]; for (j = i; j && X[j - 1] > k; j--) X[j] = X[j - 1]; X[j] = k; }
		for (i = 0; i + 1 < n; i += 2) { f32 a = cf(X[i], 0, W), b = cf(X[i + 1], 0, W); for (j = (int)a; j < b && j < W; j++) d[j] += ((j + 1 < b ? j + 1 : b) - (j > a ? j : a)) / 6; }
	}
	un(&m); L13_FREE(N); return o;
}
/* signed distance (inside +) and direction outward, 3 values per dot; only within reach of the outline, beyond: 99 */
static im13 field13(int W, int H, f32 s, im13 cov, f32 reach)
{
	im13 o = im(W, H, 3); int i, z, x, y; if (l13_failed) return o; for (i = 0; i < W * H; i++) o.p[i * 3] = 1e9f;
	for (z = 0; z < l13_lines; z++)
	{
		line13 q = even13(l13_line[z], .25f); if (!q.p) return o;
		for (i = 0; i < q.n; i++)
		{
			pt13 a = q.p[(i + q.n - 1) % q.n], b = q.p[(i + 1) % q.n], p = q.p[i]; f32 tx = b.x - a.x, ty = b.y - a.y, l = __builtin_sqrtf(tx * tx + ty * ty) + 1e-9f, px = (p.x - l13_x + .5f) * s - .5f, py = (p.y - l13_y + .5f) * s - .5f, r = reach * s; int x1 = ci((int)(px + r) + 1, 0, W - 1), y1 = ci((int)(py + r) + 1, 0, H - 1);
			if (px + r < 0 || py + r < 0 || px - r > W || py - r > H) continue;
			for (y = ci((int)(py - r), 0, H - 1); y <= y1; y++) for (x = ci((int)(px - r), 0, W - 1); x <= x1; x++) { f32 dx = (x - px) / s, dy = (y - py) / s, e = dx * dx + dy * dy, *d = AT(o, x, y); if (e < d[0]) { d[0] = e; d[1] = ty / l; d[2] = -tx / l; } }
		}
		L13_FREE(q.p);
	}
	for (i = 0; i < W * H; i++) { f32 d = o.p[i * 3]; d = d > reach * reach ? 99 : __builtin_sqrtf(d); o.p[i * 3] = cov.p[i] > .5f ? d : -d; }
	return o;
}
/* ---- averaged over the dots of a mask only */
static im13 only13(im13 a, im13 m, f32 s, im13 *weight)
{
	im13 t = im(a.w, a.h, a.c), o, w; int i, c; if (l13_failed) return t; for (i = 0; i < a.w * a.h; i++) for (c = 0; c < a.c; c++) t.p[i * a.c + c] = a.p[i * a.c + c] * m.p[i];
	o = blur13(t, s); un(&t); w = blur13(m, s); if (l13_failed) { un(&w); return o; } for (i = 0; i < a.w * a.h; i++) { f32 g = w.p[i] > 1e-4f ? w.p[i] : 1e-4f; for (c = 0; c < a.c; c++) o.p[i * a.c + c] /= g; }
	if (weight) *weight = w; else un(&w); return o;
}
static f32 step13(f32 v) { v = cf(v, 0, 1); return v * v * (3 - 2 * v); }

/* the letters: surface and rim, opaque, 3 values */
static im13 inside13(im13 a, int W, int H, f32 s, im13 cov, im13 D)
{
	int w = a.w, h = a.h, n = w * h, i, c, x, y; im13 c1 = cover13(w, h, 1), D1 = field13(w, h, 1, c1, 8), core = im(w, h, 1), lum = im(w, h, 1), col = im(w, h, 3), S, out, E, near1, L, L2, far, wide, ww, Sb, v4; const f32 gain = .15f, crisp = .8f;
	if (l13_failed) return c1;
	for (i = 0; i < n; i++) { f32 *p = a.p + i * 4; core.p[i] = p[3] >= 250 && D1.p[i * 3] > 2.5f; lum.p[i] = lum13(p); for (c = 0; c < 3; c++) col.p[i * 3 + c] = p[c]; }
	L = only13(lum, core, .55f, 0); L2 = only13(lum, core, 2.2f, 0); far = only13(col, core, 1.8f, 0); wide = only13(col, core, 3.5f, &ww); near1 = blur13(core, 1); v4 = im(w, h, 4); if (l13_failed) return c1;
	for (i = 0; i < n; i++) { f32 l = core.p[i] > 0 ? L.p[i] + gain * (L.p[i] - L2.p[i]) : L2.p[i], fl = lum13(far.p + i * 3); for (c = 0; c < 3; c++) v4.p[i * 4 + c] = core.p[i] > 0 || near1.p[i] > .08f ? l + far.p[i * 3 + c] - fl : wide.p[i * 3 + c]; v4.p[i * 4 + 3] = cf(ww.p[i] * 6, 0, 1); }
	un(&L); un(&L2); un(&far); un(&wide); un(&ww); un(&near1); un(&core); un(&lum); un(&col); un(&c1); Sb = grow13(v4, W, H, s, 0); S = Sb; un(&v4);
	E = im(W, H, 4); if (l13_failed) return S;
	for (y = 0; y < H; y++) for (x = 0; x < W; x++)
	{
		f32 *d = AT(D, x, y), dd, t[3] = {0, 0, 0}, sum = 0, v, u, low = 1e9f, e0[144]; int qx, qy, x0, y0, k; if (AT(cov, x, y)[0] <= 0 || d[0] >= 4.2f) continue; dd = d[0] > .25f ? d[0] : .25f; v = (y + .5f) / s - .5f; u = (x + .5f) / s - .5f; x0 = fl13(u + .5f) - 5; y0 = fl13(v + .5f) - 5;
		for (k = 0; k < 2; k++) for (qy = y0; qy < y0 + 11; qy++) for (qx = x0; qx < x0 + 11; qx++)
		{
			int id = (qy - y0) * 11 + qx - x0; f32 e, *f, *p, dx, dy, al, dz; if (qx < 0 || qy < 0 || qx >= w || qy >= h) continue; f = AT(D1, qx, qy); p = AT(a, qx, qy); if (p[3] < 205 || f[0] <= .02f || f[0] >= 5) continue;
			if (!k) { dx = u - qx; dy = v - qy; dz = (dd - f[0]) / .24f; al = -dx * d[2] + dy * d[1]; e = al * al / 4 + dz * dz + (2 - 2 * (d[1] * f[1] + d[2] * f[2])) / .09f + (dx * dx + dy * dy) / 36; e0[id] = e; if (e < low) low = e; }
			else if ((e = e0[id] - low) < 24) { e = exp13(-.5f * e); sum += e; t[0] += e * p[0]; t[1] += e * p[1]; t[2] += e * p[2]; }
		}
		if (sum > 0) { f32 *o = AT(E, x, y); o[0] = t[0] / sum; o[1] = t[1] / sum; o[2] = t[2] / sum; o[3] = 1; }
	}
	un(&D1);
	{ im13 m = im(W, H, 1), b; if (l13_failed) return S; for (i = 0; i < W * H; i++) m.p[i] = E.p[i * 4 + 3]; b = only13(E, m, .5f * s, 0); un(&m); if (l13_failed) return S; for (i = 0; i < W * H; i++) if (E.p[i * 4 + 3] > 0) for (c = 0; c < 3; c++) b.p[i * 4 + c] = cf(E.p[i * 4 + c] + crisp * (E.p[i * 4 + c] - b.p[i * 4 + c]), 0, 255); else b.p[i * 4] = b.p[i * 4 + 1] = b.p[i * 4 + 2] = 0; un(&E); E = b; }
	out = im(W, H, 3); if (l13_failed) return S; for (i = 0; i < W * H; i++) { f32 f = step13((D.p[i * 3] - 2.3f) / 1.1f) * cf(S.p[i * 4 + 3], 0, 1); for (c = 0; c < 3; c++) out.p[i * 3 + c] = E.p[i * 4 + c] * (1 - f) + S.p[i * 4 + c] * f; }
	un(&E); un(&S); return out;
}

/* direction along the edges and how clear it is: from the slopes of one value per dot. 3 values: cos, sin, clearness */
static im13 slope13(im13 g, f32 s, f32 eps)
{
	im13 j = im(g.w, g.h, 3), b; int x, y; if (l13_failed) return j;
	for (y = 0; y < g.h; y++) for (x = 0; x < g.w; x++) { int l = ci(x - 1, 0, g.w - 1), r = ci(x + 1, 0, g.w - 1), u = ci(y - 1, 0, g.h - 1), d = ci(y + 1, 0, g.h - 1); f32 gx = (AT(g, r, y)[0] - AT(g, l, y)[0]) / (r - l), gy = (AT(g, x, d)[0] - AT(g, x, u)[0]) / (d - u), *q = AT(j, x, y); q[0] = gx * gx; q[1] = gx * gy; q[2] = gy * gy; }
	b = blur13(j, s); un(&j); if (l13_failed) return b;
	for (x = 0; x < b.w * b.h; x++) { f32 *q = b.p + x * 3, a = q[0], m = q[1], c = q[2], th = .5f * atan13(2 * m, a - c) + 1.5707963f; q[0] = cos13(th); q[1] = sin13(th); q[2] = __builtin_sqrtf((a - c) * (a - c) + 4 * m * m) / (a + c + eps); }
	return b;
}
static void at13(im13 a, f32 x, f32 y, f32 g, f32 *o)	/* cubic, one place */
{
	int ix = fl13(x), iy = fl13(y), i, j, c; f32 kx[4], ky[4]; wt13(x - ix, 0, kx); wt13(y - iy, 0, ky);
	for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) { f32 *q = AT(a, ci(ix + i - 1, 0, a.w - 1), ci(iy + j - 1, 0, a.h - 1)), k = g * ky[j] * kx[i]; for (c = 0; c < a.c; c++) o[c] += k * q[c]; }
}
/* glow and thin lines behind the letters, multiplied by alpha */
static im13 behind13(im13 pm, int W, int H, f32 s)
{
	int w = pm.w, h = pm.h, n = w * h, i, c, x, y, k; im13 c1 = cover13(w, h, 1), D1 = field13(w, h, 1, c1, 8), t = ext13(pm, 2, 0), bg, f = im(w, h, 4), wt = im(w, h, 1), acc = im(w, h, 4), ww = im(w, h, 1), ln = im(w, h, 4), e = im(w, h, 1), J, d2 = im(w, h, 2), D2, o; f32 q[13], tw = 0; static const f32 sg[4] = {1, 2, 4, 8};
	if (l13_failed) return t; bg = ext13(t, 2, 1); un(&t); if (l13_failed) return bg;
	for (i = 0; i < n; i++) { int bad = D1.p[i * 3] > -1.4f; wt.p[i] = ww.p[i] = !bad; for (c = 0; c < 4; c++) { acc.p[i * 4 + c] = f.p[i * 4 + c] = bad ? 0 : bg.p[i * 4 + c]; ln.p[i * 4 + c] = bad || pm.p[i * 4 + c] < bg.p[i * 4 + c] ? 0 : pm.p[i * 4 + c] - bg.p[i * 4 + c]; } e.p[i] = ln.p[i * 4 + 3]; }
	for (k = 0; k < 4; k++) { im13 fb = blur13(f, sg[k]), wb = blur13(wt, sg[k]); if (l13_failed) return bg; for (i = 0; i < n; i++) if (ww.p[i] <= 0 && wb.p[i] > .02f) { ww.p[i] = 1; for (c = 0; c < 4; c++) acc.p[i * 4 + c] = fb.p[i * 4 + c] / wb.p[i]; } un(&fb); un(&wb); }
	un(&f); un(&wt); un(&ww); un(&bg); un(&c1); un(&D1); t = blur13(acc, .9f); un(&acc); o = grow13(t, W, H, s, 0); un(&t);
	t = blur13(e, .8f); un(&e); J = slope13(t, 1.3f, .001f); un(&t); if (l13_failed) return o; for (i = 0; i < n; i++) { f32 *g = J.p + i * 3; d2.p[i * 2] = (g[0] * g[0] - g[1] * g[1]) * g[2]; d2.p[i * 2 + 1] = 2 * g[0] * g[1] * g[2]; }
	un(&J); D2 = grow13(d2, W, H, s, 1); un(&d2); if (l13_failed) return o; for (k = 0; k < 13; k++) { f32 r = (k - 6) * .5f / 1.4f; tw += q[k] = exp13(-.5f * r * r); }
	for (y = 0; y < H; y++) for (x = 0; x < W; x++)
	{
		f32 *a = AT(D2, x, y), th = .5f * atan13(a[1], a[0]), co = cf(__builtin_sqrtf(a[0] * a[0] + a[1] * a[1]) * 1.3f - .25f, 0, 1), u = (x + .5f) / s - .5f, v = (y + .5f) / s - .5f, z[4] = {0, 0, 0, 0}, *d = AT(o, x, y), any = 0; int ix = ci((int)u, 0, w - 1), iy = ci((int)v, 0, h - 1), j;
		for (c = 0; c < 4; c++) if (d[c] < 0) d[c] = 0; for (j = -4; j <= 5; j++) for (i = -4; i <= 5; i++) any += AT(ln, ci(ix + i, 0, w - 1), ci(iy + j, 0, h - 1))[3]; if (any <= 0) continue;
		{ f32 cx = cos13(th) * co, sy = sin13(th) * co; for (k = 0; k < 13; k++) at13(ln, u + cx * (k - 6) * .5f, v + sy * (k - 6) * .5f, q[k] / tw, z); } for (c = 0; c < 4; c++) if (z[c] > 0) d[c] += z[c]; if (d[3] > 255) d[3] = 255;
	}
	un(&D2); un(&ln); return o;
}
/* the correction smoothed along the edges, so that no steps of the old dots come back; added in place */
static void along13(im13 p, im13 d, im13 T, im13 D, f32 s)
{
	int x, y, k, c; f32 g[13], t = 0; for (k = 0; k < 13; k++) { f32 v = (k - 6) / 3.f; t += g[k] = exp13(-v * v / 2); }
	for (y = 0; y < p.h; y++) for (x = 0; x < p.w; x++)
	{
		f32 *a = AT(T, x, y), r = 2 * s * cf(a[2] * 1.4f - .4f, 0, 1), cx = a[0] * r / 3, cy = a[1] * r / 3, z[4] = {0, 0, 0, 0}, *q = AT(p, x, y); if (AT(D, x, y)[0] < -90) continue;	/* far away: it would be faded out */
		if (r <= 0) memcpy(z, AT(d, x, y), 16); else for (k = 0; k < 13; k++) { f32 u = x + cx * (k - 6), v = y + cy * (k - 6), fx, fy, *m; int ix = ci(fl13(u), 0, p.w - 2), iy = ci(fl13(v), 0, p.h - 2); fx = cf(u - ix, 0, 1); fy = cf(v - iy, 0, 1); m = AT(d, ix, iy); for (c = 0; c < 4; c++) z[c] += g[k] / t * ((m[c] * (1 - fx) + m[4 + c] * fx) * (1 - fy) + (m[p.w * 4 + c] * (1 - fx) + m[p.w * 4 + 4 + c] * fx) * fy); }
		for (c = 0; c < 4; c++) q[c] = cf(q[c] + z[c], 0, 255); for (c = 0; c < 3; c++) if (q[c] > q[3]) q[c] = q[3];
	}
}
/* src: straight colour and alpha, 0..255. Returns W x H dots multiplied by alpha; .p is 0 when the memory was not enough */
static im13 tile13(im13 src, int W, int H, f32 s)
{
	int i, c, k, n = src.w * src.h; im13 cl, t = im(src.w, src.h, 4), pm0 = im(src.w, src.h, 4), cov, D, U, I, p, g, T; if (l13_failed) goto bad;
	cl = clean13(src); if (l13_failed) goto bad; L13_PART(1);
	for (i = 0; i < n; i++) for (c = 0; c < 4; c++) { f32 a = c < 3 ? src.p[i * 4 + 3] / 255 : 1; t.p[i * 4 + c] = cl.p[i * 4 + c] * a; pm0.p[i * 4 + c] = src.p[i * 4 + c] * a; }
	cov = cover13(W, H, s); D = field13(W, H, s, cov, 8); U = behind13(pm0, W, H, s); if (l13_failed) goto bad; L13_PART(3); un(&pm0); I = inside13(cl, W, H, s, cov, D); un(&cl); if (l13_failed) goto bad; L13_PART(5);
	p = im(W, H, 4); g = im(W, H, 1); if (l13_failed) goto bad; for (i = 0; i < W * H; i++) { f32 v = cov.p[i]; for (c = 0; c < 3; c++) p.p[i * 4 + c] = I.p[i * 3 + c] * v + U.p[i * 4 + c] * (1 - v); p.p[i * 4 + 3] = 255 * v + U.p[i * 4 + 3] * (1 - v); for (c = 0; c < 4; c++) p.p[i * 4 + c] = cf(p.p[i * 4 + c], 0, 255); g.p[i] = lum13(p.p + i * 4) + p.p[i * 4 + 3] * .5f; } un(&I);
	{ im13 b = blur13(g, .45f * s); un(&g); T = slope13(b, 1.1f * s, .02f); un(&b); } if (l13_failed) goto bad;
	for (k = 0; k < 5; k++) { im13 q = shrink13(p, src.w, src.h), d; if (l13_failed) goto bad; for (i = 0; i < n * 4; i++) q.p[i] = t.p[i] - q.p[i]; d = grow13(q, W, H, s, 0); un(&q); if (l13_failed) goto bad; along13(p, d, T, D, s); un(&d); L13_PART(6 + k); }
	for (i = 0; i < W * H; i++) { f32 d = D.p[i * 3], v = step13((7 - (cov.p[i] > .5f ? 0 : -d)) / 4); for (c = 0; c < 4; c++) p.p[i * 4 + c] = p.p[i * 4 + c] * v + U.p[i * 4 + c] * (1 - v); }
	un(&T); un(&D); un(&cov); un(&U); un(&t); return p;
bad: { im13 none = {0, 0, 4, 0}; return none; }	/* the caller owns the memory pool and empties it */
}

/* the whole picture in tiles, worked at twice the size: src 8 bits per channel, w x h; dst gets w*s x h*s, straight colour and alpha.  w and h multiples of 4, 32*s a whole number. 0: not enough memory */
#define L13_TW 64
#define L13_TH 64
#define L13_EDGE 24
static int logo13(const unsigned char *src, int w, int h, unsigned char *dst, int pitch, f32 s)
{
	im13 a = im(w, h, 4); int i, x, y, tx, ty, c, done = 0, all = ((w + L13_TW - 1) / L13_TW) * ((h + L13_TH - 1) / L13_TH), z = s > 2 ? 1 : 2; if (l13_failed) return 0;
	for (i = 0; i < w * h * 4; i++) a.p[i] = src[i]; l13_x = l13_y = 0; trace13(a); for (i = 0; i < l13_lines && !l13_failed; i++) fair13(&l13_line[i]);
	for (ty = 0; ty < h && !l13_failed; ty += L13_TH) for (tx = 0; tx < w && !l13_failed; tx += L13_TW)
	{
		int x0 = ci(tx - L13_EDGE, 0, w), y0 = ci(ty - L13_EDGE, 0, h), x1 = ci(tx + L13_TW + L13_EDGE, 0, w), y1 = ci(ty + L13_TH + L13_EDGE, 0, h), any = 0, W, H, bx = (int)(tx * s + .5f), by = (int)(ty * s + .5f), ex = (int)(ci(tx + L13_TW, 0, w) * s + .5f), ey = (int)(ci(ty + L13_TH, 0, h) * s + .5f), ox, oy; im13 b = im(x1 - x0, y1 - y0, 4), p, q;
		if (l13_failed) break; for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) { f32 *d = AT(b, x - x0, y - y0); memcpy(d, AT(a, x, y), 16); any |= d[3] > 0; }
		if (!any) { for (y = by; y < ey; y++) memset(dst + y * pitch + bx * 4, 0, (ex - bx) * 4); un(&b); done++; L13_STEP(done, all); continue; }
		W = (int)((x1 - x0) * s + .5f); H = (int)((y1 - y0) * s + .5f); l13_x = x0; l13_y = y0; p = tile13(b, W * z, H * z, s * z); un(&b); if (l13_failed) break; if (z > 1) { q = shrink13(p, W, H); un(&p); p = q; if (l13_failed) break; }
		ox = (int)(x0 * s + .5f); oy = (int)(y0 * s + .5f); for (y = by; y < ey; y++) for (x = bx; x < ex; x++) { f32 *v = AT(p, x - ox, y - oy), al = v[3]; unsigned char *d = dst + y * pitch + x * 4; for (c = 0; c < 3; c++) d[c] = al > .5f ? (unsigned char)(cf(v[c] * 255 / al, 0, 255) + .5f) : 0; d[3] = (unsigned char)(cf(al, 0, 255) + .5f); }
		un(&p); done++; L13_STEP(done, all);
	}
	for (i = 0; i < l13_lines; i++) if (l13_line[i].p) { L13_FREE(l13_line[i].p); l13_line[i].p = 0; } l13_x = l13_y = 0; if (l13_failed) return 0; un(&a); return 1;
}
