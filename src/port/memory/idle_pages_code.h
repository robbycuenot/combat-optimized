/* included by kernel_glue.c */
#include "port/memory/idle_pages.h"
void port_log(char const *, ...);
__declspec(dllimport) long EXP NtAllocateVirtualMemory(void **, unsigned long, unsigned long *, unsigned long, unsigned long);
__declspec(dllimport) long EXP NtFreeVirtualMemory(void **, unsigned long *, unsigned long);
int port_idle_pages_give(struct idle_pages *p)
{
	void *at = p->at;
	unsigned long size = p->size;
	long r;

	if (p->gone) return 1;
	if (((unsigned long)at | size) & (IDLE_PAGES_SIZE - 1)) return 0;
	if ((r = NtFreeVirtualMemory(&at, &size, 0x4000 /* MEM_DECOMMIT */)) < 0)
	{
		port_log("idle pages: %p stays, %08X", p->at, r);
		return 0;
	}
	return p->gone = 1;
}
int port_idle_pages_take(struct idle_pages *p)
{
	void *at = p->at;
	unsigned long size = p->size;
	long r;

	if (!p->gone) return 1;
	if ((r = NtAllocateVirtualMemory(&at, 0, &size, 0x1000 /* MEM_COMMIT */, 4 /* PAGE_READWRITE */)) < 0)
	{
		port_log("!idle pages: no memory for %p, %08X", p->at, r);
		return 0;
	}
	p->gone = 0;
	return 1;
}
void port_idle_pages_start(void)
{
	if (port_opt[O_idle_pages] & IDLE_PAGES_MENUS) port_idle_pages_give(&port_idle_menus);
	if (port_opt[O_idle_pages] & IDLE_PAGES_LIMP) port_idle_pages_give(&port_idle_limp);
}
