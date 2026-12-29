/* included by kernel_glue.c */
#include "port/system/library.h"
#include "port/memory/idle_memory.h"
void port_log(char const *, ...);
void *port_idle_memory_stack(unsigned long at, unsigned long size)
{
	unsigned long top, bottom, here;

	if (!(port_opt[O_idle_memory] & IDLE_MEMORY_STACK)) return 0;
	__asm__ volatile("movl %%fs:4, %0; movl %%fs:8, %1; movl %%esp, %2" : "=r"(top), "=r"(bottom), "=r"(here));
	/* only the main thread has the room: 512 KB less the few bytes above its first frame */
	if (bottom & 4095 || top <= bottom || top - bottom < 0x7f000 || here <= bottom + IDLE_MEMORY_SHARED || here > top ||
		at + size > IDLE_MEMORY_SHARED)
	{
		port_log("!state8: no room in the stack %08X-%08X", bottom, top);
		return 0;
	}
	return (void *)(bottom + at);
}
/* the sections of the xbe whose code only runs while a film plays. The kernel counts who wants a section; it was loaded at start, so
   letting go once throws it away */
struct idle_memory_section {
	unsigned long flags, address, size, file, file_size;
	char const *name;
	long wanted;
	unsigned short *head, *tail;
	unsigned char digest[20];
};
__declspec(dllimport) long EXP XeLoadSection(struct idle_memory_section *);
__declspec(dllimport) long EXP XeUnloadSection(struct idle_memory_section *);
int port_idle_memory_films(int on)
{
	static int here = 1;
	struct idle_memory_section *s = *(struct idle_memory_section **)XBE_SECTIONS;
	int i, n = XBE_SECTION_COUNT, ok = 1;

	if (!(port_opt[O_idle_memory] & IDLE_MEMORY_FILMS) || on == here) return 1;
	for (i = 0; i < n; i++)
	{
		if (s[i].address < BINK_SECTIONS || s[i].address >= BINK_SECTIONS_END) continue; /* BINKDATA stays, it remembers the allocator */
		if (on ? s[i].wanted == 0 && XeLoadSection(&s[i]) < 0 : s[i].wanted > 0 && XeUnloadSection(&s[i]) < 0)
		{
			port_log("!state8: section %s: failed", s[i].name);
			ok = 0;
		}
	}
	if (on && !ok)
	{
		here = 1;
		port_idle_memory_films(0);
		return 0;
	}
	here = on;
	return ok;
}

#ifndef PORT_PLAYER
/* How much of the main thread's stack does a picture need? With port_stack_watch at 1 the stack below render_frame, down to the memory that
   is lent, is filled before every picture and looked at after it */
int port_stack_watch;
unsigned long port_stack_most; /* the most bytes used, counted from the top of the stack */
unsigned long port_stack_pictures, port_stack_lent; /* pictures looked at; those that reached the lent memory */
enum { STACK_WATCH_WORD = 0x5afe57ac };
__attribute__((noinline)) void port_stack_fill(void)
{
	unsigned long bottom, here;
	unsigned long volatile *p;

	if (!port_stack_watch) return;
	__asm__ volatile("movl %%fs:8, %0; movl %%esp, %1" : "=r"(bottom), "=r"(here));
	for (p = (unsigned long volatile *)(bottom + IDLE_MEMORY_SHARED); (unsigned long)p < here - 256; p++) *p = STACK_WATCH_WORD;
	port_stack_watch = 2;
}
__attribute__((noinline)) void port_stack_look(void)
{
	unsigned long top, bottom, here;
	unsigned long volatile *p;

	if (port_stack_watch != 2) return;
	__asm__ volatile("movl %%fs:4, %0; movl %%fs:8, %1; movl %%esp, %2" : "=r"(top), "=r"(bottom), "=r"(here));
	for (p = (unsigned long volatile *)(bottom + IDLE_MEMORY_SHARED); (unsigned long)p < here && *p == STACK_WATCH_WORD; p++) {}
	port_stack_pictures++;
	if ((unsigned long)p == bottom + IDLE_MEMORY_SHARED) port_stack_lent++;
	if (top - (unsigned long)p > port_stack_most)
	{
		port_stack_most = top - (unsigned long)p;
		port_log("stack: a picture needs %u KB, there are %u KB", port_stack_most + 1023 >> 10, (top - bottom - IDLE_MEMORY_SHARED) >> 10);
	}
}
#endif
