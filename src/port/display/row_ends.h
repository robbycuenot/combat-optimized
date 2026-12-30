/* 1920x1080: memory at the ends of the picture's rows. A tiled area is as wide as the chip's list of line lengths allows: 8192 bytes for the
   7680 of 1920 dots (6144 for the 5760 of a 4:3 picture). In memory a tiled area is a row of blocks of 256 bytes x 16 lines, and each block
   is exactly one page of 4 KB. So two of 32 pages in every row (one of 24) belong to dots that are never drawn: 544 KB (272 KB). The kernel
   gets those pages back: the picture's memory is given back and taken again in pieces, without them, at the same place. The kernel hands
   them out as ordinary memory, and the textures get one gap-free piece of the same size instead.
   Which pages they are is not assumed but looked up: marks are written over the whole drawn part through the window at F0000000, where the
   lines lie as the chip sees them, and only a page of the plain memory without any mark is given away. If one row does not come out as
   expected, nothing changes. Only the picture has this: the depth buffer is lent to films as plain memory. Included by output.h, once at the
   start, before anything is drawn. O_texture_room, bit 2 */
#define ROW_ENDS_TILE 4096ul
#define ROW_ENDS_MARK 0x5AA5C33Cul
enum { ROW_ENDS_ROWS = 68, ROW_ENDS_WIDEST = 32 };
__declspec(dllimport) void __stdcall MmFreeContiguousMemory(void *);
unsigned long port_spare_ends, port_spare_ends_size; /* texture_pieces_code.h takes it with the spare screen */
static unsigned char row_ends_free[ROW_ENDS_ROWS]; /* a bit for each of the last blocks of a row, from row_ends_from(wide, used) on */

/* the chip mixes the order of blocks only within groups of four */
static int row_ends_from(int used) { return used & ~3; }
/* 1: in every row just as many pages are without a mark as there are blocks that are not drawn */
static int row_ends_look(char *at, int wide, int used, int rows, unsigned long drawn)
{
	unsigned long pitch = wide * 256ul, x, y;
	char *window = (char *)(PHYSICAL(at) | 0xF0000000ul);
	int from = row_ends_from(used), row, column, i;

	__asm__ volatile("sfence");
	for (y = 0; y < rows * 16ul; y++)
		for (x = 0; x < drawn; x += 64) *(unsigned long volatile *)(window + y * pitch + x) = ROW_ENDS_MARK;
	(void)*(unsigned long volatile *)window; /* all of it has arrived */
	for (row = 0; row < rows; row++)
	{
		int without = 0;

		row_ends_free[row] = 0;
		for (column = from; column < wide; column++)
		{
			unsigned long volatile const *page = (unsigned long volatile const *)(at + (row * wide + column) * ROW_ENDS_TILE);

			for (i = 0; i < 1024 && !page[i]; i++);
			if (i == 1024)
			{
				row_ends_free[row] |= 1 << (column - from);
				without++;
			}
		}
		if (without != wide - used) return 0;
	}
	return 1;
}
/* The runs of pages between the ones given away, in order: the first `most` of them are taken again, exactly where they were, or given back.
   Returns how many */
static int row_ends_runs(char *at, int wide, int from, int pages, int take, int most)
{
	int page, first = 0, runs = 0;

	for (page = 0; page <= pages && runs < most; page++)
	{
		int column = page % wide - from;
		char *run = at + first * ROW_ENDS_TILE;
		unsigned long size = (page - first) * ROW_ENDS_TILE;

		if (page < pages && !(column >= 0 && row_ends_free[page / wide] >> column & 1)) continue;
		first = page + 1;
		if (!size) continue;
		if (!take)
			MmFreeContiguousMemory(run);
		else if (MmAllocateContiguousMemoryEx(size, PHYSICAL(run), PHYSICAL(run) + size - 1, 0x1000, 0x404) != run)
			return -1 - runs;
		runs++;
	}
	return runs;
}
/* at: the picture's memory, all zero, tiled already. drawn: bytes of a line that are drawn. 0: it is lost */
static int row_ends_give(char *at, unsigned long pitch, unsigned long size, unsigned long drawn)
{
	int wide = pitch / 256, used = (drawn + 255) / 256, rows = size / (pitch * 16), from = row_ends_from(used), pages = wide * rows, runs, fits;

	if (used >= wide || !(used & 3) || rows > ROW_ENDS_ROWS || wide > ROW_ENDS_WIDEST || pitch * 16 * rows != size) return 1;
	fits = row_ends_look(at, wide, used, rows, drawn);
	memset(at, 0, size);
	__asm__ volatile("sfence");
	if (!fits)
	{
		port_log("!1080: the picture's rows lie otherwise in memory, their ends stay");
		return 1;
	}
	MmFreeContiguousMemory(at);
	runs = row_ends_runs(at, wide, from, pages, 1, pages);
	if (runs < 0)
	{ /* nobody else asks for memory at this moment, so this should not happen */
		void *again;

		row_ends_runs(at, wide, from, pages, 0, -1 - runs);
		again = MmAllocateContiguousMemoryEx(size, PHYSICAL(at), PHYSICAL(at) + size - 1, 0x4000, 0x404);
		port_log("!1080: the ends of the picture's rows stay, its memory is %s", again == at ? "whole again" : "LOST");
		return again == at;
	}
	port_spare_ends_size = (wide - used) * rows * ROW_ENDS_TILE;
	port_spare_ends = (unsigned long)CHIP_MEMORY(port_spare_ends_size, 0x4000);
	port_log("1080: %u KB at the ends of the picture's rows, for textures at %08X", port_spare_ends_size >> 10, port_spare_ends);
	return 1;
}
