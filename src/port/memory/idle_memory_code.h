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
		port_log("state8: no room in the stack %08X-%08X", bottom, top);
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
		if (s[i].address < 0x1b6c80 || s[i].address >= 0x1cf4cc) continue; /* BINK to BINK32M; BINKDATA stays, it remembers the allocator */
		if (on ? s[i].wanted == 0 && XeLoadSection(&s[i]) < 0 : s[i].wanted > 0 && XeUnloadSection(&s[i]) < 0)
		{
			port_log("state8: section %s: failed", s[i].name);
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
