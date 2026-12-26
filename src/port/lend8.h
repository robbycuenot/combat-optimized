/* lend8: the sound cache lives partly in level memory that nothing uses, so that the gap-free memory it had goes to the third screen buffer. Included by cache_files.c.
   O_lend8 (KB, read once at the start, 0: off, 512 to 2048) is what the cache keeps of its own. Behind that, one address after the other, come the free pages of the level that is loaded:
   the run of slim8 (behind the corners of models) and the room of bsp8, or at least the hole between the tags and the lowest section, which every level has. Nothing is taken away from the level and nothing comes
   from the disk later. A level with less free room only gets a smaller sound cache. The address is a 4 MB window of our own with 4 KB pages; the sound chip gets physical pieces (sound8_pages.h).
   Not together with O_page8, whose window has the same address. */
#define L8_AT 0x84400000u
#define L8_WINDOW (((unsigned volatile *)0xC0300000)[L8_AT >> 22])
#define L8_FLUSH() __asm__ volatile("wbinvd; movl %%cr3, %%eax; movl %%eax, %%cr3" : : : "eax", "memory")
unsigned char port_sound_cache_move(void *base, long size); void port_sound_pages_use(void *base, long size);
extern unsigned long port_slim8_at, port_slim8_size;
static unsigned *l8_table; static int l8_own, l8_all;
void *port_lend8_start(void)
{
	int i, kb = port_opt[O_lend8] & ~3; char *own;
	if (kb < 512 || kb > 2048 || port_opt[O_page8] || L8_WINDOW & 1) return 0;
	if (!(own = XPhysicalAlloc(kb * 1024, MAXULONG_PTR, 0, PAGE_READWRITE))) return 0;
	if (!(l8_table = MmAllocateContiguousMemoryEx(4096, 0, 0x3ffb000, 0x1000, 4))) { XPhysicalFree(own); return 0; }
	memset(l8_table, 0, 4096); l8_own = l8_all = kb / 4;
	for (i = 0; i < l8_own; i++) l8_table[i] = ((unsigned)own + i * 4096 & 0x3fff000) | 0x63;
	L8_WINDOW = ((unsigned)l8_table & 0x3fff000) | 0x63; L8_FLUSH();
	port_sound_pages_use((void *)L8_AT, l8_own * 4096);
	return (void *)L8_AT;
}
static void l8_take(unsigned long from, unsigned long to)
{
	from = from + 4095 & ~4095ul; to &= ~4095ul;
	if (from < TAG_CACHE_BASE_ADDRESS || to > TAG_CACHE_BASE_ADDRESS + TAG_CACHE_SIZE) return;
	for (; from < to && l8_all < 1024; from += 4096) l8_table[l8_all++] = (from & 0x3fff000) | 0x63;
}
static void l8_give_back(void) { while (l8_all > l8_own) l8_table[--l8_all] = 0; L8_FLUSH(); }
/* the tags are loaded and packed, no section is, and no sound yet */
static void port_lend8_level(struct scenario *scenario)
{
	unsigned long low = TAG_CACHE_BASE_ADDRESS + TAG_CACHE_SIZE; long i;
	if (!l8_table) return;
	if (port_slim8_size) l8_take(port_slim8_at, port_slim8_at + port_slim8_size);
	if (bsp8_room_end) l8_take(bsp8_room_start, bsp8_room_end);
	else
	{
		for (i = 0; i < scenario->structure_bsp_references.count; i++)
		{
			unsigned long a = (unsigned long)TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, i, struct scenario_structure_bsp_reference)->address;
			if (a < low) low = a;
		}
		l8_take(TAG_CACHE_BASE_ADDRESS + cache_file_globals.header.tags_size, low);
	}
	L8_FLUSH();
	if (!port_sound_cache_move((void *)L8_AT, l8_all * 4096)) { l8_give_back(); port_log("lend8: a sound was in the cache, nothing lent"); return; }
	port_log("lend8: sound cache %d KB, %d KB of them from the level", l8_all * 4, (l8_all - l8_own) * 4);
}
/* the level goes: sound is closed and the last read from the disk has ended */
static void port_lend8_unload(void)
{
	if (!l8_table || l8_all == l8_own) return;
	if (!port_sound_cache_move((void *)L8_AT, l8_own * 4096)) port_log("lend8: STILL A SOUND in lent memory");
	l8_give_back();
}
void port_lend8_end(void) { if (l8_table) { L8_WINDOW = 0; L8_FLUSH(); } }		/* before another program starts */
