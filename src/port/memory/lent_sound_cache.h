/* lent_sound_cache: the sound cache lives partly in level memory that nothing uses, so that the gap-free memory it had goes to the third
   screen buffer. Included by cache_files.c. O_lent_sound_cache (KB, read once at the start, 0: off, 512 to 2048) is what the cache keeps of
   its own. Behind that, one address after the other, come the free pages of the level that is loaded: the run of slim_corners (behind the
   corners of models) and the room of packed_bsp, or at least the hole between the tags and the lowest section, which every level has.
   Nothing is taken away from the level and nothing comes from the disk later. A level with less free room only gets a smaller sound cache.
   The address is a 4 MB window of our own with 4 KB pages; the sound chip gets physical pieces (scattered_sound_cache.h). Not together with
   O_cold_pages, whose window has the same address. */
#include "port/system/library.h"
#define LENT_AT 0x84400000u
#define LENT_WINDOW (PAGE_DIRECTORY[LENT_AT >> 22])
/* in one piece: another thread may change the directory (large_pages_guard.h) */
#define LENT_FLUSH() __asm__ volatile("wbinvd; pushfl; cli; movl %%cr3, %%eax; movl %%eax, %%cr3; popfl" : : : "eax", "memory")
unsigned char port_sound_cache_move(void *base, long size);
void port_sound_pages_use(void *base, long size);
extern unsigned long port_slim_at, port_slim_size;
static unsigned *lent_table;
static int lent_own, lent_all;
void *port_lent_sound_start(void)
{
	int i, kb = port_opt[O_lent_sound_cache] & ~3;
	char *own;
	if (kb < 512 || kb > 2048 || port_opt[O_cold_pages] || LENT_WINDOW & 1) return 0;
	if (!(own = XPhysicalAlloc(kb * 1024, MAXULONG_PTR, 0, PAGE_READWRITE))) return 0;
	if (!(lent_table = MmAllocateContiguousMemoryEx(4096, 0, PHYSICAL_END, 0x1000, 4)))
	{
		XPhysicalFree(own);
		return 0;
	}
	memset(lent_table, 0, 4096);
	lent_own = lent_all = kb / 4;
	for (i = 0; i < lent_own; i++) lent_table[i] = ((unsigned)own + i * 4096 & 0x3fff000) | 0x63;
	LENT_WINDOW = ((unsigned)lent_table & 0x3fff000) | 0x63;
	LENT_FLUSH();
	port_sound_pages_use((void *)LENT_AT, lent_own * 4096);
	return (void *)LENT_AT;
}
static void lent_take(unsigned long from, unsigned long to)
{
	from = from + 4095 & ~4095ul;
	to &= ~4095ul;
	if (from < TAG_CACHE_BASE_ADDRESS || to > TAG_CACHE_BASE_ADDRESS + TAG_CACHE_SIZE) return;
	for (; from < to && lent_all < 1024; from += 4096) lent_table[lent_all++] = (from & 0x3fff000) | 0x63;
}
static void lent_give_back(void)
{
	while (lent_all > lent_own) lent_table[--lent_all] = 0;
	LENT_FLUSH();
}
/* the tags are loaded and packed, no section is, and no sound yet */
static void port_lent_sound_level(struct scenario *scenario)
{
	unsigned long low = TAG_CACHE_BASE_ADDRESS + TAG_CACHE_SIZE;
	long i;
	if (!lent_table) return;
	if (port_slim_size) lent_take(port_slim_at, port_slim_at + port_slim_size);
	if (packed_bsp_room_end)
		lent_take(packed_bsp_room_start, packed_bsp_room_end);
	else
	{
		for (i = 0; i < scenario->structure_bsp_references.count; i++)
		{
			unsigned long a =
				(unsigned long)TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, i, struct scenario_structure_bsp_reference)
					->address;
			if (a < low) low = a;
		}
		lent_take(TAG_CACHE_BASE_ADDRESS + cache_file_globals.header.tags_size, low);
	}
	LENT_FLUSH();
	if (!port_sound_cache_move((void *)LENT_AT, lent_all * 4096))
	{
		lent_give_back();
		port_log("lend8: a sound was in the cache, nothing lent");
		return;
	}
	port_log("lend8: sound cache %d KB, %d KB of them from the level", lent_all * 4, (lent_all - lent_own) * 4);
}
/* the level goes: sound is closed and the last read from the disk has ended */
static void port_lent_sound_unload(void)
{
	if (!lent_table || lent_all == lent_own) return;
	if (!port_sound_cache_move((void *)LENT_AT, lent_own * 4096)) port_log("!lend8: STILL A SOUND in lent memory");
	lent_give_back();
}
void port_lent_sound_end(void) /* before another program starts */
{
	if (lent_table)
	{
		LENT_WINDOW = 0;
		LENT_FLUSH();
	}
}
