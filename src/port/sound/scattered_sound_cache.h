/* scattered_sound_cache: the sound cache in scattered 4 KB pages. The sound chip reads physical addresses, but the sound library cuts each
   packet (2.3 to 9 KB) into up to 16 pieces that are gap-free in physical memory (CMcpxStream::MapPacket), so the cache as a whole need not
   be. One thing is missing there: sound comes in blocks of 36 bytes (72 with two channels), 4096 is no multiple of that, and a block that
   lies across the end of a page whose neighbour is elsewhere fits in no piece: the old function then maps nothing more and the sound stands
   still for good. So when a sound has arrived, the 72 bytes around each such end are copied to a table (the "seams"), and the chip is given
   that copy as a piece of its own. A sound starts at the start of a page; what the copy at a page's end begins with is therefore a block of
   two channels, and contains the block of one channel whole. Costs 74 KB of seams for 4 MB (in scattered pages too) and about 60 copies of
   72 bytes for a sound of 256 KB. */
#pragma once
extern unsigned char port_sound_scattered;
void *port_sound_pages_allocate(void);
void port_sound_seams_fill(unsigned char *start, long size);
void port_sound_pages_free(void);
void port_sound_pages_use(void *base, long size); /* the cache and its seams share size bytes from here on; use port_sound_cache_move */
unsigned char port_sound_cache_move(void *base, long size);
void port_physical_memory_set_sound_cache(void *base);
#ifdef SOUND_PAGES_CODE
enum { SEAM = 72, SEAMS_IN_PAGE = 4096 / SEAM, SEAM_PAGES = (PORT_SOUND_CACHE / 4096 + SEAMS_IN_PAGE - 1) / SEAMS_IN_PAGE };
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
unsigned char port_sound_scattered;
static unsigned char *sound_pages_base, *sound_pages_seams,
	sound_pages_before[PORT_SOUND_CACHE / 4096]; /* how much of the seam lies before the page's end */
static unsigned char *sound_pages_seam(u32 page) { return sound_pages_seams + page / SEAMS_IN_PAGE * 4096 + page % SEAMS_IN_PAGE * SEAM; }
__declspec(dllimport) long __stdcall NtAllocateVirtualMemory(void **, u32, u32 *, u32, u32);
__declspec(dllimport) long __stdcall NtFreeVirtualMemory(void **, u32 *, u32);
void *port_sound_pages_allocate(void)
{
	void *at = 0;
	u32 size = port_sound_cache_bytes + SEAM_PAGES * 4096;

	if (NtAllocateVirtualMemory(&at, 0, &size, 0x3000 /* reserve, commit */, 4 /* read, write */) < 0) at = 0;
	if (at)
	{
		sound_pages_base = at;
		sound_pages_seams = sound_pages_base + port_sound_cache_bytes;
		port_sound_scattered = 1;
	}
	return at;
}
void port_sound_pages_use(void *base, long size)
{
	long pages = MIN(size / 4096, PORT_SOUND_CACHE / 4096 + SEAM_PAGES), seams = (pages + SEAMS_IN_PAGE) / (SEAMS_IN_PAGE + 1);

	sound_pages_base = base;
	port_sound_cache_bytes = (pages - seams) * 4096;
	sound_pages_seams = sound_pages_base + port_sound_cache_bytes;
	port_sound_scattered = 1;
}
void port_sound_pages_free(void)
{
	void *at = sound_pages_base;
	u32 size = 0;
	NtFreeVirtualMemory(&at, &size, 0x8000);
	port_sound_scattered = 0;
}
void port_sound_seams_fill(unsigned char *start, long size)
{
	u32 page = (u32)(start - sound_pages_base) >> 12;
	long end;

	for (end = 4096; end < size; end += 4096, page++)
	{
		long from = end - end % SEAM, n = MIN(SEAM, size - from);

		sound_pages_before[page] = end - from;
		if (end != from) memcpy(sound_pages_seam(page), start + from, n);
	}
}
__attribute__((naked)) static u32 __fastcall sound_pages_old_map(char *stream, u32 unused, u32 which, u32 *packet)
{
	__asm__("pushl %ebp; movl %esp, %ebp; subl $0x28, %esp; movl $0x199a88, %eax; jmp *%eax");
}
#define SOUND_PAGES_REG(a) (*(volatile u32 *)(a))
#define SOUND_PAGES_ROOM() \
	do \
		; \
	while (SOUND_PAGES_REG(0xfe820010) < 4)
#ifndef SOUND_PAGES_ALWAYS
#define SOUND_PAGES_ALWAYS 0
#endif
/* CMcpxStream::MapPacket(which of the two lists, packet), as it was, and with the seams. The packet: +8 address, +0xc size, +0x20 how much
   of it is mapped already */
__attribute__((used)) u32 __fastcall sound_pages_MapPacket(char *stream, u32 unused, u32 which, u32 *packet)
{
	u32 *list = (u32 *)(stream + 0x158 + 16 * which), at, size, done = 0, most;
	u32(__fastcall * bytes_of)(char *, u32, u32) = (void *)0x19643e, (__fastcall * samples_of)(char *, u32, u32) = (void *)0x198cea;
	u32(__stdcall * physical)(u32, u32, u32 *, u32 *) = (void *)0x19acdd;

	if (!port_sound_scattered && !SOUND_PAGES_ALWAYS) return sound_pages_old_map(stream, 0, which, packet);
	at = packet[2] + packet[8];
	size = packet[3] - packet[8];
	most = bytes_of(stream, 0, 0xffff);
	while (done < size && list[2] < 16)
	{
		u32 run, where = physical(at + done, MIN(size - done, most), 0, &run), samples = samples_of(stream, 0, run), i,
				 voices = ((*(unsigned short *)(*(u32 *)(*(u32 *)(stream + 0xe0) + 0x10) + 2) - 1) >> 1) + 1;
		u32 step = *(unsigned short *)(*(u32 *)(*(u32 *)(stream + 0x148) + 0x10) + 0xe) * 2 / 8;

		if (!samples)
		{
			u32 here = at + done - (u32)sound_pages_base, before = 4096 - (here & 4095), page = here >> 12, block = bytes_of(stream, 0, 64);

			if (here >= (u32)port_sound_cache_bytes || block > SEAM || before >= block || size - done < block ||
				before > sound_pages_before[page])
				break;
			where = physical((u32)sound_pages_seam(page) + sound_pages_before[page] - before, block, 0, &run);
			samples = 64;
		}
		run = bytes_of(stream, 0, samples);
		for (i = 0; i < voices; i++)
		{
			u32 place = ((*(u32 *)(stream + 0x10 + 4 * i) * 2 + which) << 4) + list[2];

			SOUND_PAGES_ROOM();
			SOUND_PAGES_REG(0xfe820190) = (place >> 6 & 0xffff) << 6;
			SOUND_PAGES_ROOM();
			SOUND_PAGES_REG(0xfe820600 + (place & 63) * 8) = where;
			SOUND_PAGES_ROOM();
			SOUND_PAGES_REG(0xfe820604 + (place & 63) * 8) = (*(u32 *)(stream + 0x154) & 0xffff0000) | samples;
			where += step;
		}
		done += run;
		list[3] += run;
		list[2]++;
	}
	if (done < size)
		packet[8] += done;
	else
	{
		u32 *last;

		((void(__stdcall *)(u32 *))0x194b7b)(packet);
		last = (u32 *)list[1];
		packet[1] = (u32)last;
		packet[0] = (u32)list;
		last[0] = (u32)packet;
		list[1] = (u32)packet;
	}
	return done;
}
#endif
