/* See texture_pieces.h. Included by xbox_texture_cache.c.
   All pieces are numbered one behind the other in the page list of lruv_cache.c. Before each extra piece stands a wall, one page number
   without memory that is always in use, so no texture reaches from one piece into the next. Only the step from page number to address knows
   about pieces. */
#include "port/system/library.h"
enum { TEXMEM_RUNS = 16, TEXMEM_PAGE = 4096, TEXMEM_SMALLEST = 4 };
static struct texmem_run {
	char *at;
	long pages, first;
	struct bitmap_data wall;
} texmem_runs[TEXMEM_RUNS];
static void *texmem_below; /* the piece port_texmem_section gave */
static int texmem_count, texmem_listed; /* known; of these in the page list (fewer only while a film has the memory) */
long port_texmem_pages;
unsigned long port_slim_at, port_slim_size;
#ifdef TEXMEM_TEST /* for an offline check that is not in the repository */
#define TEXMEM_ON TEXMEM_TEST
#define texmem_kind(r, kind) ((void)0)
#define lruv_debug_to_file(...) ((void)0)
#undef XPhysicalProtect
#define XPhysicalProtect(at, size, kind) ((void)0)
#else
/* those two give the same memory to the sound cache */
#define TEXMEM_ON (port_opt[O_lent_sound_cache] || port_opt[O_cold_pages] ? 0 : port_opt[O_texture_pieces])
void port_large_pause(void);
/* The disk writes textures past the processor (cache files are opened unbuffered, whole sectors), but a line left over from the memory's
   former life could be written on top of one later, and the chip does not look into the processor's cache: so first the kind of the pages,
   then everything out of that cache */
static void texmem_kind(struct texmem_run *r, unsigned long kind)
{
	port_large_pause(); /* the level lies under 4 MB pages while the game runs, and the page table it had is not in its place then; they
	                       come back with the next picture, where all pages are of one kind */
	XPhysicalProtect(r->at, r->pages * TEXMEM_PAGE, PAGE_READWRITE | kind);
	__asm__ volatile("wbinvd" : : : "memory");
}
#endif
void __stdcall port_texmem_wait(void) __asm__("?KickOffAndWaitForIdle@D3D@@YGXXZ");
unsigned long port_tags_size(void);
long port_lruv_append(struct lruv_cache *cache, long page_count);
long port_lruv_limit(struct lruv_cache *cache, long page_count);

#ifdef TEXMEM_TEST
/* no chip there: it has done everything */
#define port_texmem_wait() (void)(IDirect3DDevice8_KickPushBuffer(global_d3d_device), D3D_CHIP_TIME = D3D_NEW_TIME)
#endif
/* Direct3D calls a texture busy as long as it is set for drawing, also when the chip has long been done with it, and nobody hands over the
   commands of the picture that is being made: whoever waits for a texture to be free would wait forever. So none stays set, and the chip
   gets everything. Only between two pictures */
static void port_texture_let_go(void)
{
	extern void port_xdk_forget(void);
	int i;

	for (i = 0; i < 4; i++) IDirect3DDevice8_SetTexture(global_d3d_device, i, NULL);
	port_xdk_forget();
	port_texmem_wait();
}
static char *texmem_address(long offset)
{
	int i;

	for (i = texmem_listed - 1; i >= 0; i--)
		if (offset >= texmem_runs[i].first * TEXMEM_PAGE) return texmem_runs[i].at + (offset - texmem_runs[i].first * TEXMEM_PAGE);
	return (char *)xbox_texture_cache_globals.base_address + offset;
}
/* the known pieces that are not in the list yet */
static void texmem_enter(void)
{
	for (; texmem_listed < texmem_count; texmem_listed++)
	{
		struct texmem_run *r = &texmem_runs[texmem_listed];
		long block = port_lruv_append(xbox_texture_cache_globals.cache, r->pages);
		struct texture_datum *texture;

		if (block == NONE) return; /* as many textures as there may be: the piece stays unused */
		datum_new_at_index(xbox_texture_cache_globals.textures, block);
		texture = texture_get(block);
		memset(&r->wall, 0, sizeof(r->wall));
		r->wall.cache_block_index = block;
		r->wall.tag_index = global_scenario_index;
		texture->bitmap = &r->wall;
		texture->texture.Common = D3DCOMMON_TYPE_TEXTURE | 1;
		texture->texture.Data = 0;
		texture->texture.Lock = 0;
		texture->available = FALSE; /* never to be pushed out */
		r->first = (lruv_block_get_address(xbox_texture_cache_globals.cache, block) / TEXMEM_PAGE) + 1;
		port_texmem_pages += r->pages;
	}
}
/* from this piece on out of the list, with the textures in them */
static void texmem_leave(int from)
{
	int i;

	if (texmem_listed <= from) return;
	port_texmem_wait(); /* the chip may still read there, also what was drawn without the texture's own mark */
	for (i = from; i < texmem_listed; i++)
	{
		texture_get(texmem_runs[i].wall.cache_block_index)->available = TRUE;
		port_texmem_pages -= texmem_runs[i].pages;
	}
	i = texmem_listed;
	texmem_listed = from;
	lruv_resize(xbox_texture_cache_globals.cache, texmem_runs[from].first - 1); /* waits for the disk, texture by texture */
	port_xdk_forget_textures();
}
int port_texture_run_add(void *at, unsigned long size)
{
	unsigned long up = -(unsigned long)at & (TEXMEM_PAGE - 1);

	if (!TEXMEM_ON || !xbox_texture_cache_globals.cache || !xbox_texture_cache_globals.textures->valid || texmem_count == TEXMEM_RUNS)
		return FALSE;
	if ((unsigned long)at < 0x80000000 || (unsigned long)at + size > 0x84000000 || size < up + TEXMEM_SMALLEST * TEXMEM_PAGE) return FALSE;
	texmem_runs[texmem_count].at = (char *)at + up;
	texmem_runs[texmem_count++].pages = (size - up) / TEXMEM_PAGE;
	port_texmem_wait(); /* what lay there before may still be on its way through the chip */
	texmem_kind(&texmem_runs[texmem_count - 1], PAGE_WRITECOMBINE);
	if (!xbox_texture_cache_globals.stolen_memory) texmem_enter();

	return TRUE;
}
void port_texture_run_back(void *at)
{
	int i;

	port_stall_finish(); /* copies of a checkpoint may lie in it (wait_log) */
	for (i = 0; i < texmem_count; i++)
	{
		if (texmem_runs[i].at == (char *)(((unsigned long)at + TEXMEM_PAGE - 1) & -TEXMEM_PAGE))
		{
			texmem_leave(i);
			texmem_kind(&texmem_runs[i], 0);
			for (texmem_count--; i < texmem_count; i++)
			{
				texmem_runs[i].at = texmem_runs[i + 1].at;
				texmem_runs[i].pages = texmem_runs[i + 1].pages;
			}
			if (!xbox_texture_cache_globals.stolen_memory) texmem_enter();
			return;
		}
	}
}
static void texmem_spare(unsigned long at, unsigned long size)
{
	int i;

	if (!at) return;
	for (i = 0; i < texmem_count; i++)
		if (texmem_runs[i].at == (char *)at) return;
	port_texture_run_add((void *)at, size);
}
/* 1920x1080: textures find no room for a while, so the second screen buffer gives its memory to them until the level ends. Not taken again
   earlier: taking it pushes out textures that are in use. A single picture does not count: where a film cuts to another view the textures of
   both are in use for a moment, with one screen buffer too */
static int texmem_short, texmem_closed_at;
enum { TEXMEM_SETTLED = 60 /* pictures: while a level begins, the pieces are not all there yet */, TEXMEM_MISSING = 30 };
struct texmem_lack {
	int last, pictures, longest;
} texmem_lacks; /* pictures in a row in which a texture was missing. One that is only softer does not count */
static void texmem_no_room(void)
{
	extern int port_pictures;
	struct texmem_lack *l = &texmem_lacks;

	if (l->last == port_pictures || port_pictures - texmem_closed_at < TEXMEM_SETTLED) return;
	l->pictures = port_pictures - l->last <= 2 ? l->pictures + 1 : 1;
	l->last = port_pictures;
	if (l->pictures > l->longest) l->longest = l->pictures;
	if (port_second_screen && l->pictures >= TEXMEM_MISSING) texmem_short = 1;
}
/* 1920x1080: the memory of the second screen buffer (output.h), once no picture is shown from it any more, and what row_ends.h got. Asked
   once in every picture: the end of a level takes all pieces back */
void port_texmem_screen(void)
{
	int second = texmem_short ? 0 : port_opt[O_second_screen_1080] == 1 || port_opt[O_second_screen_1080] == 2 ? port_opt[O_second_screen_1080] : 0, i;

	if (!port_spare_screen || port_presents < 8 || xbox_texture_cache_globals.stolen_memory) return;
	texmem_spare(port_spare_ends, port_spare_ends_size);
	for (i = 0; i < texmem_count; i++)
		if (texmem_runs[i].at == (char *)port_spare_screen) break;
	if (second != port_second_screen)
	{ /* a second screen buffer instead: second_screen.h */
		if (i < texmem_count) port_texture_run_back((void *)port_spare_screen);
		if (second && !port_second_screen)
		{
			struct texmem_run screen = { (char *)port_spare_screen, port_spare_screen_size / TEXMEM_PAGE };

			texmem_kind(&screen, PAGE_WRITECOMBINE);
		}
		port_second_screen_set(second);
		return;
	}
	if (i < texmem_count || port_second_screen) return;
	port_texture_run_add((void *)port_spare_screen, port_spare_screen_size);
}
/* the end of a level: everything back, before anything else is read into it */
static void texmem_close(void)
{
	{
		extern int port_pictures;

		texmem_short = 0;
		texmem_closed_at = port_pictures;
	}
	port_stall_finish();
	texmem_leave(0);
	while (texmem_count)
	{
		texmem_count--;
		texmem_kind(&texmem_runs[texmem_count], 0);
	}
	texmem_below = NULL;
}
extern int packed_bsp_n;
extern unsigned packed_bsp_room_start,
	packed_bsp_room_end; /* packed_bsp_load.h: the room in front of the sections, the same for all of them */
void port_texmem_level(void)
{
	port_texmem_screen();
	if (TEXMEM_ON & 1 && packed_bsp_n && packed_bsp_room_end)
		port_texture_run_add((void *)(0x80000000 | packed_bsp_room_start), packed_bsp_room_end - packed_bsp_room_start);
	if (TEXMEM_ON & 2 && port_slim_size) port_texture_run_add((void *)(0x80000000 | port_slim_at), port_slim_size);
}
/* O_texture_room, bit 1, for levels with packed collision data. port_texmem_level takes the room in front of the largest section, which is
   there all the time. A smaller section leaves more, up to 6 MB (the one of a10's film in space), and that is one piece here, always the last
   of all. Before another section is read the piece gives back what that one needs; the rest stays, with its textures. Afterwards it grows up
   to the new section */
#define TEXMEM_SECTIONS (PORT_1080 && port_opt[O_texture_room] & 1 && TEXMEM_ON & 1 && packed_bsp_n && packed_bsp_room_end)
enum { TEXMEM_SECTION_LEAST = 16 }; /* pages: less is not worth a piece */
static struct texmem_run *texmem_section_run(void) /* NULL: there is none, or it is not the last one in the list */
{
	struct texmem_run *r = &texmem_runs[texmem_count - 1];

	return texmem_below && texmem_count && texmem_listed == texmem_count && r->at == texmem_below && !xbox_texture_cache_globals.stolen_memory
		? r
		: NULL;
}
void port_texmem_section_next(unsigned long low)
{
	struct texmem_run *r = texmem_section_run(), gone;
	long pages;

	if (PORT_1080 && packed_bsp_n && texmem_below) port_texture_let_go(); /* only O_texture_room makes this piece. What is still set for drawing would count as busy for ever */
	if (!r || !TEXMEM_SECTIONS || low < (unsigned long)r->at + TEXMEM_SECTION_LEAST * TEXMEM_PAGE)
	{
		port_texmem_section(NULL);
		return;
	}
	pages = (low - (unsigned long)r->at) / TEXMEM_PAGE;
	if (pages >= r->pages) return;
	port_stall_finish(); /* copies of a checkpoint may lie in it */
	gone = *r;
	gone.at += pages * TEXMEM_PAGE;
	gone.pages -= pages;
	lruv_resize(xbox_texture_cache_globals.cache, r->first + pages); /* waits for the disk, texture by texture */
	port_xdk_forget_textures();
	port_texmem_pages -= gone.pages;
	r->pages = pages;
	texmem_kind(&gone, 0);
}
static void texmem_section_grow(unsigned long end)
{
	struct texmem_run *r = texmem_section_run(), more;

	end &= -TEXMEM_PAGE;
	if (!texmem_below)
	{
		if (end >= packed_bsp_room_end + TEXMEM_SECTION_LEAST * TEXMEM_PAGE &&
			port_texture_run_add((void *)packed_bsp_room_end, end - packed_bsp_room_end))
			texmem_below = (void *)packed_bsp_room_end;
	}
	else if (r && end > (unsigned long)r->at + r->pages * TEXMEM_PAGE)
	{
		more = *r;
		more.at += r->pages * TEXMEM_PAGE;
		more.pages = (end - (unsigned long)more.at) / TEXMEM_PAGE;
		port_texmem_wait(); /* the section that lay there may still be on its way through the chip */
		texmem_kind(&more, PAGE_WRITECOMBINE);
		r->pages += more.pages;
		port_texmem_pages += more.pages;
		port_lruv_limit(xbox_texture_cache_globals.cache, r->first + r->pages);
	}
	port_log("textures: %d KB with this section", (int)(port_texture_pages * 16 + port_texmem_pages * 4));
}
void port_texmem_section(void *start)
{
	if (start && TEXMEM_SECTIONS)
	{
		texmem_section_grow((unsigned long)start);
		return;
	}
	if (texmem_below)
	{
		port_texture_run_back(texmem_below);
		texmem_below = NULL;
	}
	if (start && TEXMEM_ON & 1 && !packed_bsp_n)
	{
		unsigned long end = (TAG_CACHE_BASE_ADDRESS + port_tags_size() + TEXMEM_PAGE - 1) & -TEXMEM_PAGE;

		if ((unsigned long)start > end && port_texture_run_add((void *)end, ((unsigned long)start & -TEXMEM_PAGE) - end))
			texmem_below = (void *)end;
	}
}
