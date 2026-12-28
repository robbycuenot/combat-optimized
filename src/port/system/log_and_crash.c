/* Log and crash report of the recompiled build */
#include <xtl.h>
#include <stdarg.h>
void port_large_off(void);
#define EXP __stdcall
struct _EXCEPTION_RECORD {
	unsigned long ExceptionCode, ExceptionFlags;
	struct _EXCEPTION_RECORD *next;
	void *ExceptionAddress;
	unsigned long NumberParameters, ExceptionInformation[15];
};
int _vsnprintf(char *, unsigned, char const *, va_list);
/* ---- log and crash report: \Device\Harddisk0\Partition1\halodbg.txt (E:\halodbg.txt), then reboot to the dashboard */
typedef struct {
	unsigned short len, max;
	char *buf;
} STR;
typedef struct {
	void *root;
	STR *name;
	unsigned long attr;
} OBJ;
__declspec(dllimport) long EXP NtCreateFile(
	void **, unsigned long, OBJ *, void *, void *, unsigned long, unsigned long, unsigned long, unsigned long);
__declspec(dllimport) long EXP NtWriteFile(void *, void *, void *, void *, void *, void const *, unsigned long, void *);
__declspec(dllimport) long EXP NtFlushBuffersFile(void *, void *);
__declspec(dllimport) void EXP HalReturnToFirmware(int);
static void *g_log;
void port_net_log(char const *, int);
void port_log_write(char const *, int);
void port_log(char const *f, ...)
{
	char b[512];
	unsigned long io[2];
	int n;
	va_list v;
	extern unsigned strlen(char const *);
	if (!g_log)
	{
		char *p = "\\Device\\Harddisk0\\Partition1\\halodbg.txt";
		STR s;
		OBJ o;
		s.buf = p;
		s.len = strlen(p);
		s.max = s.len + 1;
		o.root = 0;
		o.name = &s;
		o.attr = 0x40;
		if (NtCreateFile(&g_log, 0x40100000, &o, io, 0, 0x80, 1, 5, 0x20 | 0x2 | 0x40) < 0) { g_log = (void *)-1; }
	}
	va_start(v, f);
	_vsnprintf(b, sizeof b - 2, f, v);
	va_end(v);
	n = strlen(b);
	b[n++] = '\r';
	b[n++] = '\n';
	port_net_log(b, n);
	if (g_log == (void *)-1 || (port_opt[O_background_log] && port_stall_line(b, n))) return;
	port_log_write(b, n);
}
void port_log_write(char const *b, int n)
{
	unsigned long io[2];
	unsigned t = STALL_NOW();
	extern volatile int port_wait_log_logging;
	port_wait_log_logging = 1;
	NtWriteFile(g_log, 0, 0, 0, io, b, n, 0);
	NtFlushBuffersFile(g_log, io);
	port_wait_log_logging = 0;
	port_stall_note(STALL_LOGLINE, t, n);
}
__declspec(dllimport) long EXP MmQueryStatistics(unsigned long *);
void port_mem(char const *when)
{
	unsigned long m[9] = { sizeof m };
	MmQueryStatistics(m);
	port_log("memory %s: %u KB free of %u KB, image %u KB", when, m[2] * 4, m[1] * 4, m[8] * 4);
}
__declspec(dllimport) unsigned char EXP MmIsAddressValid(void *);
static int there(unsigned long *p, int n) { return MmIsAddressValid(p) && MmIsAddressValid(p + n - 1); }
long port_filter(struct _EXCEPTION_POINTERS *e)
{
	struct _CONTEXT *c = e->ContextRecord;
	struct _EXCEPTION_RECORD *r = e->ExceptionRecord;
	unsigned long *s;
	int i;
	port_stall_direct = 1;
	port_stall_rest();
	port_log("CRASH code %08X at %08X  info %08X %08X", r->ExceptionCode, r->ExceptionAddress, r->ExceptionInformation[0],
		r->ExceptionInformation[1]);
	port_log("eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X ebp %08X esp %08X", c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi,
		c->Ebp, c->Esp);
	for (i = 0, s = (unsigned long *)c->Ebp; i < 24 && s && (unsigned long)s > 0x10000 && !((unsigned long)s & 3) && there(s, 2); i++)
	{
		port_log("  ret %08X", s[1]);
		if (s[0] <= (unsigned long)s) break;
		s = (unsigned long *)s[0];
	}
	for (i = 0, s = (unsigned long *)c->Esp; i < 48 && there(s + i, 8); i += 8)
		port_log("  %08X: %08X %08X %08X %08X %08X %08X %08X %08X", s + i, s[i], s[i + 1], s[i + 2], s[i + 3], s[i + 4], s[i + 5], s[i + 6],
			s[i + 7]);
	return 1;
}

#ifdef PORT_WATCH
/* test builds: log the free memory while the pictures stand still, and where everything waits when that lasts */
extern int port_pictures;
static unsigned long watch_top;
static unsigned long *watch_main;
static void watch_stack(unsigned long *t)
{
	unsigned long *p = (unsigned long *)t[9], *e = (unsigned long *)t[7];
	int n = 0;
	char b[260];
	int k = 0;
	extern int snprintf(char *, unsigned, char const *, ...);
	port_log("WATCH thread %08X stack %08X limit %08X at %08X  state words %08X %08X %08X %08X", t, e, t[8], p, t[0x58 / 4], t[0x5c / 4],
		t[0x60 / 4], t[0x64 / 4]);
	for (; p < e && n < 160; p++)
		if ((*p >= 0x11000 && *p < 0x760000) || (*p >= 0x80010000 && *p < 0x80040000))
		{
			k += snprintf(b + k, sizeof b - k, " %X", *p);
			n++;
			if (k > 220)
			{
				port_log("WATCH%s", b);
				k = 0;
			}
		}
	if (k) port_log("WATCH%s", b);
}
/* where the graphics chip stands: errors it reported, the command that failed, how far it has read, the commands around that place */
static void watch_chip(void)
{
	static unsigned short const at[] = { 0x100, 0x108, 0x700, 0x704, 0x708, 0x70c, 0x720 };
	unsigned long g[7], get, put, *w;
	int i;
	for (i = 0; i < 7; i++) g[i] = *(volatile unsigned long *)(0xfd400000 + at[i]);
	get = *(volatile unsigned long *)0xfd003244;
	put = *(volatile unsigned long *)0xfd003240;
	port_log("WATCH chip: intr %08X source %08X status %08X trap %08X data %08X %08X fifo %08X  master %08X pfifo intr %08X", g[0], g[1],
		g[2], g[3], g[4], g[5], g[6], *(volatile unsigned long *)0xfd000100, *(volatile unsigned long *)0xfd002100);
	port_log("WATCH chip: read to %08X written to %08X state %08X cache %08X %08X  flip %08X %08X %08X", get, put,
		*(volatile unsigned long *)0xfd003228, *(volatile unsigned long *)0xfd003210, *(volatile unsigned long *)0xfd003270,
		*(volatile unsigned long *)0xfd400950, *(volatile unsigned long *)0xfd400954, *(volatile unsigned long *)0xfd400958);
	port_log("WATCH chip: colour %08X depth %08X pitch %08X format %08X clip %08X %08X", *(volatile unsigned long *)0xfd400828,
		*(volatile unsigned long *)0xfd40082c, *(volatile unsigned long *)0xfd400858, *(volatile unsigned long *)0xfd400804,
		*(volatile unsigned long *)0xfd4019b4, *(volatile unsigned long *)0xfd4019b8);
	if (get > 0x10000 && get < 0x3fff000)
		for (w = (unsigned long *)(0x80000000 | get & ~31ul) - 24, i = 0; i < 6; i++, w += 8)
			port_log("WATCH %08X: %08X %08X %08X %08X %08X %08X %08X %08X", w, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
}
static unsigned long EXP watch_thread(void *x)
{
	int seen = -1, still = 0;
	unsigned long least = 0xffffffff;
	for (;; Sleep(50))
	{
		unsigned long m[9] = { sizeof m };
		MmQueryStatistics(m);
		if (seen != port_pictures)
		{
			if (still > 20) port_log("WATCH pictures again after %d ms, least free %u KB, now %u KB", still * 50, least * 4, m[2] * 4);
			seen = port_pictures;
			still = 0;
			least = m[2];
			continue;
		}
		still++;
		if (m[2] < least)
		{
			least = m[2];
			if (still > 4)
				port_log("WATCH %d ms: %u KB free, pool %u, cache %u, stacks %u, virtual %u, image %u pages", still * 50, m[2] * 4, m[5],
					m[7], m[6], m[3], m[8]);
		}
		if (still == 300)
		{ /* all threads of the process: linked at KTHREAD + 0x110? found through the main one's own list entry, so only the main one is
			 certain */
			port_log("WATCH STUCK after %d pictures, %u KB free", port_pictures, m[2] * 4);
			watch_stack(watch_main);
			watch_chip();
			port_log("WATCH end");
			Sleep(500);
			port_large_off();
			HalReturnToFirmware(1);
		}
	}
	return 0;
}
void port_watch(void)
{
	{
		unsigned long *t;
		__asm { mov eax, fs:[0x28] 
 mov t, eax }
		watch_main = t;
	}
	SetThreadPriority(CreateThread(0, 16384, watch_thread, 0, 0, 0), 15);
}
#endif
int __cdecl halo_main(int, char **);
int __cdecl port_main(int c, char **v)
{
	port_log("port_main: recompiled Halo starting");
	port_mem("at start");
	{
		extern int port_idle_memory_films(int);
		port_idle_memory_films(0);
	}
#ifdef PORT_WATCH
	port_watch();
#endif
#ifdef PORT_BALLAST
	{
		static char ballast[PORT_BALLAST];
		port_log("ballast at %08X", ballast);
	}
#endif
	__try
	{
		halo_main(0, 0);
		port_log("halo_main returned");
	} __except (port_filter(GetExceptionInformation()))
	{}
	{
		extern void port_clock_crashed(void);
		port_clock_crashed();
	}
	port_large_off();
	HalReturnToFirmware(1);
	return 0;
}
