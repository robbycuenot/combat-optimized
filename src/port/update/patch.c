#include "patch.h"
#include "key.h" /* KEY_N, KEY_R2 (2^6144 mod n), KEY_INV (-1/n mod 2^32): made by make_update.py */
#include <string.h>
#include "zlib.h"
void *update_new(size_t);
void update_free(void *);
extern int volatile port_update_done; /* of 1000, for the bar */

/* ---- SHA-256 */
static const uint32_t K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void block(uint32_t h[8], const uint8_t *p)
{
	uint32_t w[64], s[8];
	for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
	memcpy(s, h, 32);
	for (int i = 0; i < 64; i++) {
		uint32_t a = s[7] + (ror(s[4], 6) ^ ror(s[4], 11) ^ ror(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
		uint32_t b = (ror(s[0], 2) ^ ror(s[0], 13) ^ ror(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
		memmove(s + 1, s, 28);
		s[4] += a;
		s[0] = a + b;
	}
	for (int i = 0; i < 8; i++) h[i] += s[i];
}

void sha_start(struct sha *s)
{
	static const uint32_t first[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	memcpy(s->h, first, 32);
	s->n = 0;
}

void sha_add(struct sha *s, const void *data, size_t n)
{
	const uint8_t *p = data;
	while (n) {
		size_t at = s->n % 64, k = 64 - at;
		if (k > n) k = n;
		if (k == 64) block(s->h, p);
		else {
			memcpy(s->b + at, p, k);
			if (at + k == 64) block(s->h, s->b);
		}
		s->n += k, p += k, n -= k;
	}
}

void sha_end(struct sha *s, uint8_t out[32])
{
	uint64_t bits = s->n * 8;
	uint8_t end[72] = {0x80}, n = (uint8_t)((s->n % 64 < 56 ? 56 : 120) - s->n % 64);
	for (int i = 0; i < 8; i++) end[n + i] = (uint8_t)(bits >> (56 - 8 * i));
	sha_add(s, end, n + 8);
	for (int i = 0; i < 32; i++) out[i] = (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4)));
}

void sha_of(const void *p, size_t n, uint8_t out[32])
{
	struct sha s;
	sha_start(&s);
	sha_add(&s, p, n);
	sha_end(&s, out);
}

/* ---- RSA: s^65537 mod n. Numbers are 96 words, the lowest first */
enum { W = SIGNATURE / 4 };

static int below(const uint32_t *a, const uint32_t *b)
{
	for (int i = W; i--;)
		if (a[i] != b[i]) return a[i] < b[i];
	return 0;
}

static void montgomery(uint32_t *out, const uint32_t *a, const uint32_t *b) /* a b / 2^3072 mod n */
{
	uint32_t t[W + 2] = {0};
	for (int i = 0; i < W; i++) {
		uint64_t c = 0;
		for (int j = 0; j < W; j++) c += (uint64_t)a[j] * b[i] + t[j], t[j] = (uint32_t)c, c >>= 32;
		c += t[W], t[W] = (uint32_t)c, t[W + 1] = (uint32_t)(c >> 32);
		uint32_t m = t[0] * KEY_INV;
		c = ((uint64_t)m * KEY_N[0] + t[0]) >> 32;
		for (int j = 1; j < W; j++) c += (uint64_t)m * KEY_N[j] + t[j], t[j - 1] = (uint32_t)c, c >>= 32;
		c += t[W], t[W - 1] = (uint32_t)c, t[W] = t[W + 1] + (uint32_t)(c >> 32);
	}
	if (t[W] || !below(t, KEY_N)) {
		uint64_t c = 1;
		for (int j = 0; j < W; j++) c += (uint64_t)t[j] + (uint32_t)~KEY_N[j], t[j] = (uint32_t)c, c >>= 32;
	}
	memcpy(out, t, 4 * W);
}

static int signed_by_us(const uint8_t sha[32], const uint8_t sig[SIGNATURE])
{
	static const uint8_t kind[19] = {0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20};
	uint32_t s[W], x[W], one[W] = {1};
	uint8_t want[SIGNATURE], bad = 0;
	for (int i = 0; i < W; i++) {
		const uint8_t *p = sig + SIGNATURE - 4 - 4 * i;
		s[i] = (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
	}
	if (!below(s, KEY_N)) return 0;
	montgomery(s, s, KEY_R2);
	memcpy(x, s, sizeof x);
	for (int i = 0; i < 16; i++) montgomery(x, x, x);
	montgomery(x, x, s);
	montgomery(x, x, one);
	memset(want, 0xff, sizeof want); /* the one right content is built and compared whole: nothing to misread */
	want[0] = 0, want[1] = 1, want[SIGNATURE - 52] = 0;
	memcpy(want + SIGNATURE - 51, kind, 19);
	memcpy(want + SIGNATURE - 32, sha, 32);
	for (int i = 0; i < SIGNATURE; i++) bad |= want[i] ^ (uint8_t)(x[(SIGNATURE - 1 - i) / 4] >> 8 * ((SIGNATURE - 1 - i) % 4));
	return !bad;
}

/* ---- the update */
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

u_result update_head(const uint8_t head[HEAD], struct update *u)
{
	uint8_t sha[32];
	if (memcmp(head, "COU1", 4)) return U_DAMAGED;
	sha_of(head, FACTS, sha);
	if (!signed_by_us(sha, head + FACTS)) return U_SIGNATURE; /* before anything else in it is believed */
	if (u32(head + 4) != 1) return U_FORMAT;
	if (head[31]) return U_DAMAGED;
	u->build = u32(head + 8);
	memcpy(u->version, head + 12, 20);
	u->from_size = u32(head + 32), u->to_size = u32(head + 36), u->data_size = u32(head + 40), u->ops_size = u32(head + 44);
	memcpy(u->from_sha, head + 48, 32), memcpy(u->to_sha, head + 80, 32), memcpy(u->data_sha, head + 112, 32), memcpy(u->also_sha, head + 144, 96);
	if (!u->from_size || !u->to_size || !u->data_size || !u->ops_size) return U_DAMAGED;
	if (u->from_size > LARGEST || u->to_size > LARGEST || u->data_size > LARGEST || u->ops_size > LARGEST) return U_DAMAGED;
	return U_OK;
}

static int number(const uint8_t *ops, uint32_t size, uint32_t *p, uint32_t *out)
{
	uint32_t v = 0;
	for (int s = 0; s < 32; s += 7) {
		if (*p >= size) return 0;
		uint8_t b = ops[(*p)++];
		if (s == 28 && b > 15) return 0;
		v |= (uint32_t)(b & 127) << s;
		if (b < 128) return *out = v, 1;
	}
	return 0;
}

static int apply(const uint8_t *ops, uint32_t n, const uint8_t *from, uint32_t from_size, uint8_t *to, uint32_t size)
{
	uint32_t p = 4, at = 0, k, d;
	int64_t last = 0;
	if (n < 4 || memcmp(ops, "COP1", 4)) return 0;
	while (at < size) {
		uint32_t before = p;
		if (!number(ops, n, &p, &k) || k > n - p || k > size - at) return 0;
		memcpy(to + at, ops + p, k), p += k, at += k;
		if (!number(ops, n, &p, &k)) return 0;
		if (k) {
			if (!number(ops, n, &p, &d)) return 0;
			int64_t a = last + (d & 1 ? -(((int64_t)d + 1) / 2) : d / 2);
			if (a < 0 || a + k > from_size || k > size - at) return 0;
			memcpy(to + at, from + a, k), at += k, last = a + k;
		}
		if (p == before) return 0;
	}
	return 1;
}

int update_from(const struct update *u, const uint8_t sha[32])
{
	return !memcmp(sha, u->from_sha, 32) || !memcmp(sha, u->also_sha[0], 32) || !memcmp(sha, u->also_sha[1], 32) || !memcmp(sha, u->also_sha[2], 32);
}

static voidpf z_get(voidpf o, uInt n, uInt k) { (void)o; return update_new(n * k); }
static void z_give(voidpf o, voidpf p) { (void)o; if (p) update_free(p); }

u_result update_make(const struct update *u, const uint8_t *from, size_t from_size, const uint8_t *data, uint8_t **to)
{
	uint8_t sha[32], *ops = NULL, *out = NULL;
	port_update_done = 410;
	u_result r = U_OK;
	*to = NULL;
	if (from_size != u->from_size || (sha_of(from, from_size, sha), !update_from(u, sha))) return U_ORIGINAL;
	sha_of(data, u->data_size, sha);
	if (memcmp(sha, u->data_sha, 32)) return U_DATA;
	port_update_done = 540;
	ops = update_new(u->ops_size), out = update_new(u->to_size);
	if (!ops || !out) r = U_MEMORY;
	else {
		z_stream z = {0};
		z.zalloc = z_get, z.zfree = z_give; /* nxdk's zlib brings none */
		z.next_in = (Bytef *)data, z.avail_in = u->data_size, z.next_out = ops, z.avail_out = u->ops_size;
		if (inflateInit2(&z, 31) != Z_OK) r = U_MEMORY;
		else {
			if (inflate(&z, Z_FINISH) != Z_STREAM_END || z.avail_out) r = U_DATA;
			inflateEnd(&z);
		}
		port_update_done = 640;
		if (r == U_OK && !apply(ops, u->ops_size, from, (uint32_t)from_size, out, u->to_size)) r = U_DATA;
		port_update_done = 680;
		if (r == U_OK && (sha_of(out, u->to_size, sha), memcmp(sha, u->to_sha, 32))) r = U_RESULT;
	}
	if (ops) update_free(ops);
	if (r == U_OK) *to = out;
	else if (out) update_free(out);
	return r;
}

const char *u_text(u_result r)
{
	static const char *const t[] = {"fine", "the update file is damaged", "the update is not signed by us", "no newer version", "the original file is not the supported one", "the download is damaged", "not enough memory", "the result did not pass its check"};
	return t[r];
}
