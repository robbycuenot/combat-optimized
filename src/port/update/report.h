/* SETTINGS, REPORT A PROBLEM: sends the last five logs, when the player asks for it. The form is that of docs/reports.md, which the server
   keeps to as well. Included by work.c */
void port_event(char level, char const *name, char const *msg, char const *f, ...);
void EXP Sleep(unsigned long);
enum { REPORT_LOGS = 5, REPORT_LOG_MOST = 260 << 10, REPORT_ANSWER = 1024 };
#define REPORT_ON_E "\\Device\\Harddisk0\\Partition1\\"
static int report_random(char *to) /* 32 hex digits */
{
	static char const digit[] = "0123456789abcdef";
	unsigned char b[16];
	int i;
	if (mbedtls_ctr_drbg_random(&g_random, b, sizeof b)) return 0;
	for (i = 0; i < 32; i++) to[i] = digit[b[i / 2] >> (i & 1 ? 0 : 4) & 15];
	to[32] = 0;
	return 1;
}
/* reports of one console belong together: a number drawn once, which says nothing about the console */
static int report_install(char *to)
{
	file_name f;
	void *h;
	int n = 0, i;
	snprintf(f.s, sizeof f.s, REPORT_ON_E "halo-reports.id");
	if ((h = file_open(&f, 0)))
	{
		n = file_read(h, 0, to, 32);
		NtClose(h);
	}
	for (i = 0; i < n && (to[i] >= '0' && to[i] <= '9' || to[i] >= 'a' && to[i] <= 'f'); i++);
	to[32] = 0;
	if (i == 32) return 1;
	if (!report_random(to)) return 0;
	if ((h = file_open(&f, 1)))
	{
		file_write(h, 0, to, 32);
		file_flush(h);
		NtClose(h);
	}
	return 1;
}
/* the running log is still open for writing, which file_open does not allow */
static int report_log(int i, unsigned char *to)
{
	file_name f;
	struct kernel_string s;
	struct kernel_object o;
	unsigned long io[2];
	void *h;
	int n;
	snprintf(f.s, sizeof f.s, i ? REPORT_ON_E "halodbg-%d.txt" : REPORT_ON_E "halodbg.txt", i);
	kernel_name(&o, &s, f.s, strlen(f.s));
	if (NtCreateFile(&h, KERNEL_READ, &o, io, 0, KERNEL_NORMAL, 3 /* others may read and write */, KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0) return 0;
	n = file_read(h, 0, to, REPORT_LOG_MOST);
	NtClose(h);
	return n;
}
/* key=value from the answer's lines, only what can be shown */
static void report_value(char const *a, char const *key, char *to, int room)
{
	int k = strlen(key), n = 0;
	to[0] = 0;
	while (*a)
	{
		if (!memcmp(a, key, k)) /* the answer has 32 zeros behind it */
		{
			for (a += k; *a && *a != '\n' && n < room - 1; a++)
				if (*a >= ' ' && *a <= '~') to[n++] = *a;
			to[n] = 0;
			return;
		}
		while (*a && *a != '\n') a++;
		if (*a) a++;
	}
}
static int whole_report(void)
{
	static char const form[] = "POST /v1/reports HTTP/1.1\r\nHost: " REPORT_HOST "\r\nUser-Agent: combat-optimized/" PORT_VERSION
							   "\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\nConnection: close\r\n\r\n";
	static char head[256], manifest[1024], install[33], back[REPORT_ANSWER + 32];
	unsigned char *log[REPORT_LOGS];
	int size[REPORT_LOGS], i, n, parts = 0;
	size_t all = 0, at, said;
	unsigned long t = GetTickCount();
	port_report_code[0] = port_report_message[0] = 0;
	while (GetTickCount() - t < 1500) /* the last lines of the log are on their way to the disk */
		if (port_update_stop) return 0;
		else Sleep(20);
	if (!secure_start()) return failed(WHY_MEMORY);
	if (!port_report_id[0] && !report_random(port_report_id) || !report_install(install)) return failed(WHY_MEMORY);
	n = snprintf(manifest, sizeof manifest,
		"{\"schema\":1,\"report\":\"%s\",\"install\":\"%s\",\"version\":\"" PORT_VERSION "\",\"build\":%d,\"commit\":\"\",\"problem\":\"%s\",\"note\":\"\",\"parts\":[",
		port_report_id, install, PORT_BUILD, port_report_problem ? port_report_problem : "other");
	for (i = 0; i < REPORT_LOGS; i++)
	{
		if (!(log[i] = update_new(REPORT_LOG_MOST))) return failed(WHY_MEMORY);
		if (!(size[i] = report_log(i, log[i]))) continue;
		n += snprintf(manifest + n, sizeof manifest - n, "%s{\"name\":\"session-%d.log\",\"type\":\"log\",\"bytes\":%d}", parts++ ? "," : "", i, size[i]);
		all += size[i];
	}
	if (!parts) return failed(WHY_DRIVE);
	n += snprintf(manifest + n, sizeof manifest - n, "]}\n");
	snprintf(head, sizeof head, form, (unsigned)(5 + n + all));
	if (!call(REPORT_ADDRESS, REPORT_PORT, REPORT_HOST)) return 0;
	if (!put((unsigned char const *)head, strlen(head)) || !put((unsigned char const *)"COR1\n", 5) || !put((unsigned char const *)manifest, n))
		return failed(WHY_CUT);
	for (i = 0, said = 0; i < REPORT_LOGS; i++)
		for (at = 0; at < (size_t)size[i];)
		{
			n = size[i] - at < 2048 ? size[i] - at : 2048;
			if (!put(log[i] + at, n)) return failed(WHY_CUT);
			at += n;
			said += n;
			port_update_done = 900 * (said >> 4) / ((all >> 4) + 1);
		}
	if (!(n = answer(&said))) return 0;
	port_event('I', "report.answer", 0, "http=%d bytes=%u ms=%u", n, (unsigned)all, GetTickCount() - t);
	if (n != 200 && n != 201) return failed(n == 429 ? WHY_BUSY : n >= 500 ? WHY_CLOSED : WHY_REFUSED);
	if (!said || said > REPORT_ANSWER || !get((unsigned char *)back, said)) return failed(WHY_CUT);
	report_value(back, "code=", port_report_code, sizeof port_report_code);
	report_value(back, "message=", port_report_message, sizeof port_report_message);
	if (!port_report_code[0]) return failed(WHY_CLOSED);
	port_event('I', "report.sent", 0, "code=%s problem=%s", port_report_code, port_report_problem);
	network_hang_up();
	port_report_id[0] = 0;
	port_update_done = 1000;
	return port_update_state = UPDATE_SENT;
}
