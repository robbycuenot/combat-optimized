/* Log and crash report of the recompiled build */
#include <xtl.h>
#include <stdarg.h>
#include "port/system/library.h"
#include "port/system/kernel.h"
void port_large_off(void);
#define EXP __stdcall
struct _EXCEPTION_RECORD {
	unsigned long ExceptionCode, ExceptionFlags;
	struct _EXCEPTION_RECORD *next;
	void *ExceptionAddress;
	unsigned long NumberParameters, ExceptionInformation[15];
};
int _vsnprintf(char *, unsigned, char const *, va_list);
/* ---- the log: E:\halodbg.txt, and the four before it as halodbg-1.txt (the last one) to halodbg-4.txt. One event a line,
   "seconds level event key=value ...", see docs/log.md. After a crash the console goes back to the dashboard */
#include "port/update/files.h"
#include "port/system/version.h"
__declspec(dllimport) void EXP HalReturnToFirmware(int);
#define LOG_AT "\\Device\\Harddisk0\\Partition1\\halodbg"
enum { LOG_KEPT = 4, LOG_MOST = 240 << 10, LOG_REPORT = 14 << 10 /* a crash or a freeze still fits behind a full log */ };
static void *g_log;
static unsigned long log_size, log_start;
int port_log_report; /* a crash or a freeze is being written: straight to the disk, and past LOG_MOST */
void port_net_log(char const *, int);
void port_log_write(char const *, int);
extern unsigned strlen(char const *);
static void log_name(file_name *f, int i) { snprintf(f->s, sizeof f->s, i ? LOG_AT "-%d.txt" : LOG_AT ".txt", i); }
static void log_open(void)
{
	file_name f, to;
	int i;
	log_start = GetTickCount();
	for (i = LOG_KEPT; i > 0; i--)
	{
		log_name(&f, i - 1);
		log_name(&to, i);
		file_rename(&f, &to); /* there may be none yet */
	}
	log_name(&f, 0);
	{
		struct kernel_string s;
		struct kernel_object o;
		unsigned long io[2];
		kernel_name(&o, &s, f.s, strlen(f.s));
		if (NtCreateFile(&g_log, KERNEL_WRITE, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, KERNEL_MAKE_NEW,
				KERNEL_WAIT | KERNEL_WRITE_THROUGH | KERNEL_FILE) < 0)
			g_log = (void *)-1;
	}
}
static void log_line(char const *b, int n)
{
	port_net_log(b, n);
	if (g_log == (void *)-1 || (!port_log_report && port_opt[O_background_log] && port_stall_line(b, n))) return;
	port_log_write(b, n);
}
/* msg: words for people, goes last and in quotes; or 0 */
static void log_event(char level, char const *name, int name_n, char const *fields, char const *msg)
{
	char b[500];
	unsigned long t;
	int n, i;
	if (!g_log)
	{
		SYSTEMTIME c;
		log_open();
		GetSystemTime(&c);
		log_line("#combat-optimized-log 1\r\n", 25);
		n = snprintf(b, sizeof b, "0.000 I session.start version=" PORT_VERSION " build=%d kind=%s clock=\"%04d-%02d-%02d %02d:%02d:%02d\"\r\n", PORT_BUILD,
#ifdef PORT_PLAYER
			"player",
#else
			"test",
#endif
			c.wYear, c.wMonth, c.wDay, c.wHour, c.wMinute, c.wSecond);
		log_line(b, n);
	}
	t = GetTickCount() - log_start;
	n = snprintf(b, sizeof b, "%lu.%03lu %c %.*s%s%s", t / 1000, t % 1000, level, name_n, name, fields && *fields ? " " : "", fields ? fields : "");
	if (n < 0 || n > (int)sizeof b - 3) n = sizeof b - 3;
	if (msg && n < (int)sizeof b - 20)
	{
		n += snprintf(b + n, 8, " msg=\"");
		for (i = 0; msg[i] && n < (int)sizeof b - 6; i++)
		{
			char c = msg[i];
			if (c == '\r' || c == '\n' && !msg[i + 1]) continue;
			if (c == '"' || c == '\\' || c == '\n') b[n++] = '\\';
			b[n++] = c == '\n' ? 'n' : c < 32 || c > 126 ? '?' : c;
		}
		b[n++] = '"';
	}
	b[n++] = '\r';
	b[n++] = '\n';
	log_line(b, n);
}
/* an event with values of its own: port_event('W', "game.error", text or 0, "level=%d", 2) */
void port_event(char level, char const *name, char const *msg, char const *f, ...)
{
	char b[400];
	va_list v;
	va_start(v, f);
	_vsnprintf(b, sizeof b - 1, f, v);
	va_end(v);
	b[sizeof b - 1] = 0;
	log_event(level, name, strlen(name), b, msg);
}
/* words for people. What stands before the first colon becomes the event: "map copy: ..." is map_copy msg="...". With ! in front it is a
   warning */
void port_log(char const *f, ...)
{
	char b[420], name[24];
	int n, warn = *f == '!';
	va_list v;
	va_start(v, f);
	_vsnprintf(b, sizeof b - 1, f + warn, v);
	va_end(v);
	b[sizeof b - 1] = 0;
	for (n = 0; n < (int)sizeof name && b[n] != ':'; n++)
	{
		char c = b[n];
		if (c >= 'A' && c <= 'Z') c += 32;
		if (c == ' ') c = '_';
		if (!(c >= 'a' && c <= 'z' || n && (c == '_' || c >= '0' && c <= '9'))) break;
		name[n] = c;
	}
	if (n < 2 || n == sizeof name || b[n] != ':' || b[n + 1] != ' ')
		log_event(warn ? 'W' : 'I', "note", 4, 0, b);
	else
		log_event(warn ? 'W' : 'I', name, n, 0, b + n + 2);
}
/* a line of the game's developers (terminal.c), which players do not see */
void port_terminal_said(char const *b)
{
	static int said;
	if (said++ < 40) port_log("terminal: %s", b);
}
void port_log_write(char const *b, int n)
{
	unsigned long io[2];
	unsigned t = STALL_NOW();
	extern volatile int port_wait_log_logging;
	if (log_size + n > LOG_MOST + (port_log_report ? LOG_REPORT : 0))
	{
		static int said;
		if (said++) return;
		b = "0.000 W log.full\r\n";
		n = 18;
	}
	log_size += n;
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
	port_event('I', "memory", 0, "at=\"%s\" free_kb=%u ram_kb=%u image_kb=%u", when, m[2] * 4, m[1] * 4, m[8] * 4);
}
__declspec(dllimport) unsigned char EXP MmIsAddressValid(void *);
static int there(unsigned long *p, int n) { return MmIsAddressValid(p) && MmIsAddressValid(p + n - 1); }
static int log_step(void)
{
	extern unsigned char game_time_initialized(void);
	extern long game_time_get(void);
	return game_time_initialized() ? game_time_get() : -1;
}
static void log_words(char level, char const *name, unsigned long *w)
{
	port_event(level, name, 0, "at=%08X words=%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X", w, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
}
long port_filter(struct _EXCEPTION_POINTERS *e)
{
	struct _CONTEXT *c = e->ContextRecord;
	struct _EXCEPTION_RECORD *r = e->ExceptionRecord;
	unsigned long *s;
	char b[260];
	int i, n;
	port_stall_direct = port_log_report = 1;
	port_stall_rest();
	port_event('F', "crash", 0, "code=%08X at=%08X info=%08X,%08X step=%d", r->ExceptionCode, r->ExceptionAddress, r->ExceptionInformation[0],
		r->ExceptionInformation[1], log_step());
	port_event('F', "crash.registers", 0, "eax=%08X ebx=%08X ecx=%08X edx=%08X esi=%08X edi=%08X ebp=%08X esp=%08X", c->Eax, c->Ebx, c->Ecx,
		c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
	for (i = 0, n = 0, s = (unsigned long *)c->Ebp; i < 24 && s && (unsigned long)s > 0x10000 && !((unsigned long)s & 3) && there(s, 2); i++)
	{
		n += snprintf(b + n, sizeof b - n, "%s%X", n ? "," : "", s[1]);
		if (s[0] <= (unsigned long)s) break;
		s = (unsigned long *)s[0];
	}
	if (n) port_event('F', "crash.returns", 0, "addrs=%s", b);
	for (i = 0, s = (unsigned long *)c->Esp; i < 48 && there(s + i, 8); i += 8) log_words('F', "crash.stack", s + i);
	return 1;
}
#include "port/system/freeze_report.h"
int __cdecl halo_main(int, char **);
int __cdecl port_main(int c, char **v)
{
	port_mem("at start");
	{
		extern void port_processor_measure(void);
		port_processor_measure();
	}
	{
		extern int port_idle_memory_films(int);
		port_idle_memory_films(0);
	}
	{
		extern void port_idle_pages_start(void);
		port_idle_pages_start();
	}
	port_freeze_start();
#ifdef PORT_BALLAST
	{
		static char ballast[PORT_BALLAST];
		port_log("ballast at %08X", ballast);
	}
#endif
	__try
	{
		halo_main(0, 0);
		port_event('I', "session.end", 0, "reason=quit");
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
