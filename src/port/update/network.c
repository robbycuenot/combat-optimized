/* An ordinary connection to the internet, only while the update page is open. The game's own library speaks nothing but the encrypted
   protocol of system link; it starts the network chip and keeps it. This borrows its two ends for whole Ethernet frames, with lwIP on top:
   what arrives still goes to the game as well. All of this is in the sections .upd*, which are loaded for the page (update.c). */
#include "network.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/etharp.h"
#include "lwip/init.h"
#include "lwip/pbuf.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include <string.h>
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
#define EXP __attribute__((stdcall))
u32 EXP GetTickCount(void);
void EXP Sleep(u32);
int EXP XNetRandom(u8 *, unsigned);
__declspec(dllimport) u8 EXP KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) void __attribute__((fastcall)) KfLowerIrql(u8);

/* the library's network object, null when it did not start, and its function that sends a frame (CXnEnet::EnetXmit) */
#define LIBRARY (*(u8 **)0x262A78)
struct packet {
	u8 *data;
	u16 size, flags;
	struct packet *next;
	void (__attribute__((fastcall)) *done)(void *, int, struct packet *);
};
typedef void (__attribute__((fastcall)) *send_function)(void *, int, struct packet *, u32);
enum { SENDING = 16, ARRIVED = 64, FRAME = 1514, WITH_HEADER = 0x800, MAC_AT = 0x1c0 };
static struct {
	struct packet p;
	int volatile busy;
	u8 bytes[FRAME + 2];
} g_send[SENDING];
static struct {
	u16 size;
	u8 bytes[FRAME];
} *g_arrived; /* of ARRIVED */
unsigned char *update_heap; /* lwipopts.h */
void *update_new(size_t);
static unsigned volatile g_in, g_out;
static struct netif g_netif;
extern void (*volatile port_update_receive)(u8 const *frame, int size);

unsigned update_random(void)
{
	unsigned r;
	XNetRandom((u8 *)&r, sizeof r);
	return r;
}
u32_t sys_now(void) { return GetTickCount(); }

/* called in the network chip's interrupt */
static void arrived(u8 const *frame, int size)
{
	if (size > FRAME || g_in - g_out >= ARRIVED) return;
	memcpy(g_arrived[g_in % ARRIVED].bytes, frame, size);
	g_arrived[g_in % ARRIVED].size = (u16)size;
	__asm__ volatile("" ::: "memory");
	g_in++;
}
static void __attribute__((fastcall)) sent(void *library, int unused, struct packet *p) { *(int volatile *)(p + 1) = 0; }
static err_t send_frame(struct netif *n, struct pbuf *b)
{
	int i;
	u8 level;
	if (!LIBRARY) return ERR_IF;
	if (b->tot_len > FRAME) return ERR_BUF;
	for (i = 0; i < SENDING && g_send[i].busy; i++);
	if (i == SENDING) return ERR_MEM;
	g_send[i].busy = 1;
	memset(g_send[i].bytes, 0, 60);
	pbuf_copy_partial(b, g_send[i].bytes, b->tot_len, 0);
	g_send[i].p.data = g_send[i].bytes + 14;
	g_send[i].p.size = b->tot_len < 60 ? 46 : b->tot_len - 14;
	g_send[i].p.flags = WITH_HEADER;
	g_send[i].p.next = 0;
	g_send[i].p.done = sent;
	level = KeRaiseIrqlToDpcLevel();
	((send_function)0x1b3fe9)(LIBRARY, 0, &g_send[i].p, 0);
	KfLowerIrql(level);
	return ERR_OK;
}
static err_t start(struct netif *n)
{
	n->name[0] = 'x';
	n->name[1] = 'b';
	n->mtu = 1500;
	n->hwaddr_len = 6;
	memcpy(n->hwaddr, LIBRARY + MAC_AT, 6);
	n->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_LINK_UP;
	n->output = etharp_output;
	n->linkoutput = send_frame;
	return ERR_OK;
}
static int volatile *g_stop;
int volatile *network_skip;
/* one round of the network's work; 0: the player wants to stop */
static int round(void)
{
	int any = 0;
	while (g_out != g_in)
	{
		int i = g_out % ARRIVED;
		struct pbuf *b = pbuf_alloc(PBUF_RAW, g_arrived[i].size, PBUF_POOL);
		if (b)
		{
			pbuf_take(b, g_arrived[i].bytes, g_arrived[i].size);
			if (g_netif.input(b, &g_netif) != ERR_OK) pbuf_free(b);
		}
		g_out++;
		any = 1;
	}
	sys_check_timeouts();
	if (!any) Sleep(1);
	return !*g_stop && !(network_skip && *network_skip);
}

/* ---- one connection */
static struct tcp_pcb *g_tcp;
static struct pbuf *g_waiting; /* arrived and not read yet */
static u16 g_taken; /* read already of the first of them */
static int g_state; /* 0 on the way, 1 open, 2 the other side has closed, -1 lost */
static int g_found; /* the server's address: 0 asked, 1 known, -1 no such name */
static ip_addr_t g_server;
static void lost(void *unused, err_t e)
{
	g_tcp = 0;
	g_state = -1;
}
static err_t open_now(void *unused, struct tcp_pcb *t, err_t e)
{
	g_state = 1;
	return ERR_OK;
}
static err_t data(void *unused, struct tcp_pcb *t, struct pbuf *b, err_t e)
{
	if (!b) g_state = 2;
	else if (g_waiting) pbuf_cat(g_waiting, b);
	else g_waiting = b;
	return ERR_OK;
}
static void found(char const *name, ip_addr_t const *a, void *unused)
{
	if (a) g_server = *a;
	g_found = a ? 1 : -1;
}
int network_send(void *unused, unsigned char const *from, size_t n)
{
	u32 t = GetTickCount();
	while (g_state == 1 && round())
	{
		u16 room = tcp_sndbuf(g_tcp);
		if (room)
		{
			if (n > room) n = room;
			if (tcp_write(g_tcp, from, (u16)n, TCP_WRITE_FLAG_COPY) == ERR_OK)
			{
				tcp_output(g_tcp);
				return (int)n;
			}
		}
		if (GetTickCount() - t > NETWORK_PATIENCE) break;
	}
	return -1;
}
int network_receive(void *unused, unsigned char *to, size_t n)
{
	u32 t = GetTickCount();
	while (!g_waiting)
	{
		if (g_state == 2) return 0;
		if (g_state < 0 || !round() || GetTickCount() - t > NETWORK_PATIENCE) return -1;
	}
	if (n > (size_t)(g_waiting->len - g_taken)) n = g_waiting->len - g_taken;
	memcpy(to, (u8 *)g_waiting->payload + g_taken, n);
	g_taken += (u16)n;
	if (g_taken == g_waiting->len)
	{
		struct pbuf *rest = g_waiting->next;
		g_waiting->next = 0; /* pbuf_dechain would free the rest too */
		pbuf_free(g_waiting);
		g_waiting = rest;
		g_taken = 0;
	}
	if (g_tcp) tcp_recved(g_tcp, (u16)n);
	return (int)n;
}
int network_open(char const *host, int port, int volatile *stop)
{
	static int up; /* the sections come fresh from the disc file each time */
	u32 t = GetTickCount();
	g_stop = stop;
	if (!LIBRARY) return NETWORK_NONE;
	if (!up)
	{
		if (!(g_arrived = update_new(ARRIVED * sizeof *g_arrived)) || !(update_heap = update_new(MEM_SIZE + 64))) return NETWORK_MEMORY;
		lwip_init();
		if (!netif_add(&g_netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4, 0, start, ethernet_input)) return NETWORK_NONE;
		netif_set_default(&g_netif);
		netif_set_up(&g_netif);
		port_update_receive = arrived;
		dhcp_start(&g_netif);
		up = 1;
	}
	while (!dhcp_supplied_address(&g_netif))
		if (!round() || GetTickCount() - t > 2 * NETWORK_PATIENCE) return NETWORK_ADDRESS;
	g_state = g_found = 0;
	switch (dns_gethostbyname(host, &g_server, found, 0))
	{
	case ERR_OK: g_found = 1; break;
	case ERR_INPROGRESS: break;
	default: return NETWORK_NAME;
	}
	for (t = GetTickCount(); !g_found;)
		if (!round() || GetTickCount() - t > NETWORK_PATIENCE) return NETWORK_NAME;
	if (g_found < 0) return NETWORK_NAME;
	if (!(g_tcp = tcp_new())) return NETWORK_SERVER;
	tcp_err(g_tcp, lost);
	tcp_recv(g_tcp, data);
	if (tcp_connect(g_tcp, &g_server, (u16)port, open_now) != ERR_OK) return NETWORK_SERVER;
	for (t = GetTickCount(); !g_state;)
		if (!round() || GetTickCount() - t > NETWORK_PATIENCE) return NETWORK_SERVER;
	return g_state == 1 ? NETWORK_OK : NETWORK_SERVER;
}
int network_wait(void) { return round(); }
void network_hang_up(void)
{
	if (g_tcp)
	{
		tcp_recv(g_tcp, 0);
		tcp_err(g_tcp, 0);
		tcp_abort(g_tcp);
		g_tcp = 0;
	}
	if (g_waiting) pbuf_free(g_waiting);
	g_waiting = 0;
	g_taken = 0;
}
int network_quiet(void)
{
	int i;
	for (i = 0; i < SENDING && !g_send[i].busy; i++);
	return i == SENDING;
}
/* 0: the chip still has a frame of ours, so this code must stay in memory */
int network_close(void)
{
	int i, wait, no = 0;
	network_hang_up();
	g_stop = &no;
	for (i = 0; port_update_receive && i < 20; i++) round();
	port_update_receive = 0; /* the address stays the console's: the game's library has it too */
	Sleep(20);
	for (wait = 0; wait < 100; wait++, Sleep(10))
		if (network_quiet()) return 1;
	return 0;
}
/* the compiler asks for this by name: the rest of a division of 64-bit numbers. Hardly used here, so short rather than fast */
unsigned long long __umoddi3(unsigned long long a, unsigned long long b)
{
	unsigned long long r = 0;
	int i;
	for (i = 63; i >= 0; i--)
	{
		int over = (int)(r >> 63);
		r = r << 1 | (a >> i & 1);
		if (over || r >= b) r -= b;
	}
	return r;
}
