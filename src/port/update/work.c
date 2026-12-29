/* The updater's work, in a thread of its own: a secure connection to the project's page, the list of versions, and when the player
   wants one its patch, made into the new program beside the running one. Nothing is sent but the request for the file. */
#include "network.h"
#include "patch.h"
#include "port/update/update.h"
#include "port/update/files.h"
#include "port/system/version.h"
#include "roots.h"
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/platform.h>
#include <mbedtls/ssl.h>
#include <string.h>
#ifndef UPDATE_HOST
#define UPDATE_HOST "combat-optimized.cuenot.io"
#define UPDATE_ADDRESS UPDATE_HOST
#define UPDATE_PORT 443
#endif
#ifndef REPORT_HOST
#define REPORT_HOST "combat-optimized-logs.cuenot.io"
#define REPORT_ADDRESS REPORT_HOST
#define REPORT_PORT 443
#endif
#define EXP __attribute__((stdcall))
unsigned long EXP GetTickCount(void);
int EXP XNetRandom(unsigned char *, unsigned);
void port_log(char const *, ...);
int snprintf(char *, unsigned, char const *, ...);

/* ---- memory: what the menu's level leaves unused. Pieces one after the other, free neighbours are joined */
struct piece {
	size_t size, free, pad[2];
};
static struct piece *g_pool, *g_end;
#define NEXT(p) ((struct piece *)((char *)(p) + (p)->size))
void *update_new(size_t n)
{
	struct piece *p, *q;
	if (n > 1u << 28) return 0;
	n = ((n + 15) & ~15u) + sizeof *p;
	for (p = g_pool; p < g_end; p = NEXT(p))
	{
		if (!p->free) continue;
		while ((q = NEXT(p)) < g_end && q->free) p->size += q->size;
		if (p->size < n) continue;
		if (p->size >= n + 64)
		{
			q = (struct piece *)((char *)p + n);
			q->size = p->size - n;
			q->free = 1;
			p->size = n;
		}
		p->free = 0;
		return p + 1;
	}
	return 0;
}
void update_free(void *a)
{
	if (a) ((struct piece *)a - 1)->free = 1;
}
static void *zeros(size_t n, size_t k)
{
	void *p = k && n > (1u << 28) / k ? 0 : update_new(n * k);
	if (p) memset(p, 0, n * k);
	return p;
}

/* ---- the secure connection */
static mbedtls_ssl_context g_tls;
static mbedtls_ssl_config g_config;
static mbedtls_x509_crt g_roots;
static mbedtls_entropy_context g_entropy;
static mbedtls_ctr_drbg_context g_random;
static int chance(void *unused, unsigned char *to, size_t n, size_t *got)
{
	size_t i;
	XNetRandom(to, (unsigned)n); /* the library's, which the keys of system link come from; and the clock on top */
	for (i = 0; i < n; i++)
	{
		unsigned a, d;
		__asm__ volatile("rdtsc" : "=a"(a), "=d"(d));
		to[i] ^= (unsigned char)(a ^ a >> 7);
	}
	*got = n;
	return 0;
}
static int failed(int why)
{
	port_update_why = why;
	return 0;
}
static int secure_start(void)
{
	static int done;
	if (done) return 1;
	mbedtls_platform_set_calloc_free(zeros, update_free);
	mbedtls_ssl_init(&g_tls);
	mbedtls_ssl_config_init(&g_config);
	mbedtls_x509_crt_init(&g_roots);
	mbedtls_entropy_init(&g_entropy);
	mbedtls_ctr_drbg_init(&g_random);
	mbedtls_entropy_add_source(&g_entropy, chance, 0, 32, MBEDTLS_ENTROPY_SOURCE_STRONG);
	if (mbedtls_ctr_drbg_seed(&g_random, mbedtls_entropy_func, &g_entropy, 0, 0)) return 0;
#ifdef UPDATE_TEST_ROOT
	{
#include UPDATE_TEST_ROOT
		if (mbedtls_x509_crt_parse_der_nocopy(&g_roots, test_root, sizeof test_root)) return 0;
	}
#endif
#define TRUST(root) mbedtls_x509_crt_parse_der_nocopy(&g_roots, root, sizeof root)
	/* each server only with its own authorities. The program is loaded anew for each job */
	if (port_update_job == JOB_REPORT ? TRUST(root_amazon1) || TRUST(root_amazon2) || TRUST(root_amazon3) || TRUST(root_amazon4)
									  : TRUST(root_x1) || TRUST(root_x2))
		return 0;
	if (mbedtls_ssl_config_defaults(&g_config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT)) return 0;
	mbedtls_ssl_conf_authmode(&g_config, MBEDTLS_SSL_VERIFY_REQUIRED);
	/* dates are not looked at: a console whose clock ran out thinks it is 2000. The update's own signature does not depend on them */
	mbedtls_ssl_conf_ca_chain(&g_config, &g_roots, 0);
	mbedtls_ssl_conf_rng(&g_config, mbedtls_ctr_drbg_random, &g_random);
	return done = !mbedtls_ssl_setup(&g_tls, &g_config);
}
static int put(unsigned char const *from, int n)
{
	while (n)
	{
		int r = mbedtls_ssl_write(&g_tls, from, n);
		if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
		if (r <= 0) return 0;
		from += r;
		n -= r;
	}
	return 1;
}
static int get(unsigned char *to, size_t n)
{
	while (n)
	{
		int r = mbedtls_ssl_read(&g_tls, to, n);
		if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
		if (r <= 0) return 0;
		to += r;
		n -= r;
	}
	return 1;
}

static int call(char const *address, int port, char const *host)
{
	unsigned long t = GetTickCount();
	int r = network_open(address, port, &port_update_stop);
	port_log("network: result %d, %u ms", r, GetTickCount() - t);
	if (r) return failed(r == NETWORK_NONE ? WHY_NETWORK : r == NETWORK_ADDRESS ? WHY_ADDRESS : r == NETWORK_NAME ? WHY_NAME : r == NETWORK_MEMORY ? WHY_MEMORY : WHY_SERVER);
	t = GetTickCount();
	if (!secure_start()) return failed(WHY_MEMORY);
	mbedtls_ssl_session_reset(&g_tls);
	mbedtls_ssl_set_hostname(&g_tls, host);
	mbedtls_ssl_set_bio(&g_tls, 0, network_send, network_receive, 0);
	while ((r = mbedtls_ssl_handshake(&g_tls)))
		if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE)
		{
			port_log("!network: secure connection refused, -%x, %x", -r, mbedtls_ssl_get_verify_result(&g_tls));
			return failed(WHY_SECURE);
		}
	port_log("network: secure, %u ms", GetTickCount() - t);
	return 1;
}
/* the head of the answer: its number, as 200, and the size it names. 0: failed */
static int answer(size_t *size)
{
	static char line[2048];
	static char const name[] = "\ncontent-length:";
	int n = 0, i;
	*size = 0;
	do
	{
		if (n == sizeof line - 1 || !get((unsigned char *)line + n, 1)) return failed(WHY_CUT);
		if (line[n] >= 'A' && line[n] <= 'Z') line[n] += 32;
		line[++n] = 0;
	} while (n < 4 || memcmp(line + n - 4, "\r\n\r\n", 4));
	if (n < 13 || memcmp(line, "http/1.", 7)) return failed(WHY_FILE);
	for (i = 0; i < n; i++)
		if (!memcmp(line + i, name, sizeof name - 1))
		{
			for (i += sizeof name - 1; line[i] == ' '; i++);
			while (line[i] >= '0' && line[i] <= '9' && *size < 100000000) *size = *size * 10 + (line[i++] - '0');
			break;
		}
	for (n = 0, i = 9; i < 12 && line[i] >= '0' && line[i] <= '9'; i++) n = n * 10 + (line[i] - '0');
	return n ? n : failed(WHY_FILE);
}
/* asks for /NAME.bin. Returns the size the server names, 0: failed */
static size_t ask(char const *file)
{
	static char const form[] = "GET /%s.bin HTTP/1.0\r\nHost: " UPDATE_HOST "\r\nUser-Agent: combat-optimized\r\nConnection: close\r\n\r\n";
	static char request[256];
	size_t size;
	int n;
	if (!call(UPDATE_ADDRESS, UPDATE_PORT, UPDATE_HOST)) return 0;
	snprintf(request, sizeof request, form, file);
	if (!put((unsigned char const *)request, strlen(request))) return failed(WHY_CUT);
	if (!(n = answer(&size))) return 0;
	return n != 200 || size < HEAD ? failed(WHY_FILE) : size;
}
/* the versions to choose from. versions.bin is the heads of their files, one after the other: each has its own signature. The running version
   is put among them when it is not there, without a file */
static unsigned char (*g_heads)[HEAD]; /* of UPDATE_VERSIONS */
static struct choice {
	struct update u;
	unsigned char const *head;
} g_choice[UPDATE_VERSIONS + 1];
static int choice_add(int n, struct update const *u, unsigned char const *head)
{
	int i, k;
	for (i = 0; i < n && g_choice[i].u.build > u->build; i++);
	if (i < n && g_choice[i].u.build == u->build) return n;
	for (k = n; k > i; k--) g_choice[k] = g_choice[k - 1];
	g_choice[i].u = *u;
	g_choice[i].head = head;
	return n + 1;
}
static int versions(void)
{
	size_t size = ask("versions");
	struct update u;
	int i, n = 0, there;
	char const *c;
	if (!size) return 0;
	if (size % HEAD) return failed(WHY_DAMAGED);
	there = size / HEAD < UPDATE_VERSIONS ? size / HEAD : UPDATE_VERSIONS; /* the newest are first */
	if (!(g_heads = update_new(UPDATE_VERSIONS * HEAD))) return failed(WHY_MEMORY);
	if (!get(g_heads[0], there * HEAD)) return failed(WHY_CUT);
	network_hang_up();
	for (i = 0; i < there; i++)
	{
		u_result r = update_head(g_heads[i], &u);
		if (r == U_FORMAT) continue;
		if (r != U_OK) return failed(r == U_SIGNATURE ? WHY_SIGNATURE : WHY_DAMAGED);
		for (c = u.version; *c >= '0' && *c <= '9' || *c == '.'; c++); /* it becomes part of a file's name */
		if (*c || c == u.version) return failed(WHY_DAMAGED);
		n = choice_add(n, &u, g_heads[i]);
	}
	memset(&u, 0, sizeof u);
	u.build = PORT_BUILD;
	memcpy(u.version, PORT_VERSION, sizeof PORT_VERSION);
	n = choice_add(n, &u, 0);
	for (i = 0; i < n; i++)
	{
		port_update_list[i].build = g_choice[i].u.build;
		memcpy(port_update_list[i].name, g_choice[i].u.version, sizeof g_choice[i].u.version);
	}
	port_log("update: %d versions, the newest is %s", n, g_choice[0].u.version);
	return port_update_count = n;
}

/* the release notes, while the player reads and chooses. They are only words and not signed; without them the page works as well, and the
   player's choice ends the wait for them */
static void notes(void)
{
	enum { ONE = sizeof(struct update_notes) };
	struct update_notes *p = 0;
	int i, n = 0;
	size_t size;
	network_skip = &port_update_go;
	if ((size = ask("notes2")) && size % ONE == 0)
	{
		n = size / ONE < UPDATE_VERSIONS ? size / ONE : UPDATE_VERSIONS;
		if ((p = update_new(n * ONE)) && !get((unsigned char *)p, n * ONE))
		{
			update_free(p);
			p = 0;
		}
	}
	network_hang_up();
	network_skip = 0;
	port_update_why = 0;
	port_log("update: notes of %d versions%s", p ? n : 0, p ? "" : ", none shown");
	if (!p) return;
	for (i = 0; i < n; i++) p[i].text[sizeof p->text - 1] = 0;
	port_update_notes_count = n;
	port_update_notes = p;
}
/* the player's original: as the page tells them to keep it, or under its first name when the game was put beside it */
static unsigned char *original(struct update const *u)
{
	static char const *const names[] = { "default-original.xbe", "default.xbe" };
	unsigned char *p = update_new(u->from_size + 1), sha[32];
	file_name f;
	int i, k, why = WHY_ORIGINAL;
	if (!p) return failed(WHY_MEMORY), (unsigned char *)0;
	for (i = 0; i < 2; i++)
	{
		void *h = file_beside(&f, names[i], "") ? file_open(&f, 0) : 0;
		int n = h ? file_read(h, 0, p, u->from_size + 1) : 0;
		if (h) NtClose(h);
		if (n != (int)u->from_size) continue;
		sha_of(p, n, sha);
		if (update_from(u, sha)) return p;
		for (k = 0; k < port_update_count; k++) /* another printing of the disc, which versions before 0.87.0 do not know */
			if (g_choice[k].head && update_from(&g_choice[k].u, sha)) why = WHY_PRINTING;
	}
	update_free(p);
	failed(why);
	return 0;
}
static int store(unsigned char const *p, struct update const *u)
{
	enum { PIECE = 65536 };
	file_name f, whole;
	unsigned long at, n;
	unsigned char sha[32], *back;
	void *h;
	int ok;
	if (!file_beside(&f, 0, "-half.xbe") || !file_next(&whole) || !(h = file_open(&f, 1))) return failed(WHY_DRIVE);
	for (ok = 1, at = 0; ok && at < u->to_size; at += n)
	{
		n = u->to_size - at < PIECE ? u->to_size - at : PIECE;
		ok = file_write(h, at, p + at, n) && !port_update_stop;
		port_update_done = 800 + 100 * (at >> 10) / (u->to_size >> 10);
	}
	ok = ok && file_flush(h);
	NtClose(h);
	if (ok && (back = update_new(u->to_size + 1)))
	{
		h = file_open(&f, 0);
		ok = h && file_read(h, 0, back, u->to_size + 1) == (int)u->to_size;
		if (h) NtClose(h);
		if (ok) sha_of(back, u->to_size, sha), ok = !memcmp(sha, u->to_sha, 32);
		update_free(back);
	}
	else ok = 0;
	ok = ok && file_rename(&f, &whole);
	if (!ok) file_delete(&f);
	return ok ? 1 : failed(WHY_DRIVE);
}

static int whole_update(void)
{
	static unsigned char head[HEAD];
	struct update u;
	unsigned char *from, *data = 0, *to = 0;
	unsigned long t, at, n;
	char file[32];
	int k;
	size_t size;
	u_result made;
	if (!versions()) return 0;
	port_update_notes_wait = 1;
	port_update_state = UPDATE_THERE;
	notes();
	port_update_notes_wait = 0;
	while (!(k = port_update_go))
		if (!network_wait()) return 0;
	if (--k >= port_update_count || !g_choice[k].head) return 0;
	u = g_choice[k].u;
	memcpy(port_update_version, u.version, sizeof u.version);
	port_update_state = UPDATE_FETCHING;
	update_free(port_update_notes);
	port_update_notes = 0;
	if (!(from = original(&u))) return 0; /* said now, not after the download */
	snprintf(file, sizeof file, "update-%s", u.version);
	if (!(size = ask(file))) return 0;
	if (!get(head, HEAD)) return failed(WHY_CUT);
	if (size != HEAD + u.data_size || memcmp(head, g_choice[k].head, HEAD)) return failed(WHY_DAMAGED); /* not the one of the list */
	if (!(data = update_new(u.data_size))) return failed(WHY_MEMORY);
	for (t = GetTickCount(), at = 0; at < u.data_size; at += n)
	{
		n = u.data_size - at < 16384 ? u.data_size - at : 16384;
		if (!get(data + at, n)) return failed(WHY_CUT);
		port_update_done = 400 * (at >> 10) / (u.data_size >> 10);
	}
	port_log("update: %u KB fetched in %u ms", u.data_size >> 10, GetTickCount() - t);
	network_hang_up();
	port_update_state = UPDATE_MAKING;
	t = GetTickCount();
	made = update_make(&u, from, u.from_size, data, &to);
	port_log("update: made in %u ms, %s", GetTickCount() - t, u_text(made));
	if (made != U_OK) return failed(made == U_MEMORY ? WHY_MEMORY : WHY_DAMAGED);
	port_update_state = UPDATE_WRITING;
	t = GetTickCount();
	if (port_update_stop || !store(to, &u)) return 0;
	port_log("update: written in %u ms", GetTickCount() - t);
	port_update_done = 1000;
	return port_update_state = UPDATE_READY;
}
#include "report.h"
/* 0: this code must stay in memory */
int port_update_work(unsigned long from, unsigned long to)
{
	g_pool = (struct piece *)((from + 15) & ~15ul);
	g_end = (struct piece *)(to & ~15ul);
	g_pool->size = (char *)g_end - (char *)g_pool;
	g_pool->free = 1;
	if (port_update_job == JOB_REPORT ? !whole_report() : !whole_update())
	{
		port_log("update: over, reason %d, stopped %d", port_update_why, port_update_stop);
		port_update_state = UPDATE_FAILED;
	}
	return network_close();
}
