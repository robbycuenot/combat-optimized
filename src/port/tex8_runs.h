/* See tex8.h. Included by xbox_texture_cache.c.
   All pieces are numbered one behind the other in the page list of lruv_cache.c. Before each extra piece stands a wall, one page number without memory that is always in use, so no texture
   reaches from one piece into the next. Only the step from page number to address knows about pieces. */
enum { TEX8_RUNS = 16, TEX8_PAGE = 4096, TEX8_SMALLEST = 4 };
static struct tex8_run { char *at; long pages, first; struct bitmap_data wall; } tex8_runs[TEX8_RUNS];
static void *tex8_below;		/* the piece port_tex8_section gave */
static int tex8_count, tex8_listed;	/* known; of these in the page list (fewer only while a film has the memory) */
long port_tex8_pages;
unsigned long port_slim8_at, port_slim8_size;
#ifdef TEX8_TEST	/* offline check: agents/tex8.on.sh */
#define TEX8_ON TEX8_TEST
#define tex8_kind(r, kind) ((void)0)
#define lruv_debug_to_file(...) ((void)0)
#undef XPhysicalProtect
#define XPhysicalProtect(at, size, kind) ((void)0)
#else
#define TEX8_ON (port_opt[O_lend8] || port_opt[O_page8] ? 0 : port_opt[O_tex8_runs])	/* those two give the same memory to the sound cache */
void port_large_pause(void);
/* The disk writes textures past the processor (cache files are opened unbuffered, whole sectors), but a line left over from the memory's former life could be written on top of one later,
   and the chip does not look into the processor's cache: so first the kind of the pages, then everything out of that cache */
static void tex8_kind(struct tex8_run *r, unsigned long kind)
{
	port_large_pause();	/* the level lies under 4 MB pages while the game runs, and the page table it had is not in its place then; they come back with the next picture, where all pages are of one kind */
	XPhysicalProtect(r->at, r->pages * TEX8_PAGE, PAGE_READWRITE | kind);
	__asm__ volatile("wbinvd" : : : "memory");
}
#endif
void __stdcall port_tex8_wait(void) __asm__("?KickOffAndWaitForIdle@D3D@@YGXXZ");
unsigned long port_tags_size(void);
long port_lruv_append(struct lruv_cache *cache, long page_count);
long port_lruv_limit(struct lruv_cache *cache, long page_count);

#ifdef TEX8_TEST
#define port_tex8_wait() (void)(IDirect3DDevice8_KickPushBuffer(global_d3d_device), **(unsigned long **)(*(char **)0x192390 + 0x3f0) = *(unsigned long *)(*(char **)0x192390 + 0x1c))	/* no chip there: it has done everything */
#endif
static char *tex8_address(long offset)
{
	int i;

	for (i = tex8_listed - 1; i >= 0; i--) if (offset >= tex8_runs[i].first * TEX8_PAGE) return tex8_runs[i].at + (offset - tex8_runs[i].first * TEX8_PAGE);
	return (char *)xbox_texture_cache_globals.base_address + offset;
}
/* the known pieces that are not in the list yet */
static void tex8_enter(void)
{
	for (; tex8_listed < tex8_count; tex8_listed++)
	{
		struct tex8_run *r = &tex8_runs[tex8_listed]; long block = port_lruv_append(xbox_texture_cache_globals.cache, r->pages); struct texture_datum *texture;

		if (block == NONE) return;	/* as many textures as there may be: the piece stays unused */
		datum_new_at_index(xbox_texture_cache_globals.textures, block);
		texture = texture_get(block);
		memset(&r->wall, 0, sizeof(r->wall));
		r->wall.cache_block_index = block;
		r->wall.tag_index = global_scenario_index;
		texture->bitmap = &r->wall;
		texture->texture.Common = D3DCOMMON_TYPE_TEXTURE | 1;
		texture->texture.Data = 0;
		texture->texture.Lock = 0;
		texture->available = FALSE;	/* never to be pushed out */
		r->first = (lruv_block_get_address(xbox_texture_cache_globals.cache, block) / TEX8_PAGE) + 1;
		port_tex8_pages += r->pages;
	}
}
/* from this piece on out of the list, with the textures in them */
static void tex8_leave(int from)
{
	int i;

	if (tex8_listed <= from) return;
	port_tex8_wait();	/* the chip may still read there, also what was drawn without the texture's own mark */
	for (i = from; i < tex8_listed; i++) { texture_get(tex8_runs[i].wall.cache_block_index)->available = TRUE; port_tex8_pages -= tex8_runs[i].pages; }
	i = tex8_listed; tex8_listed = from;
	lruv_resize(xbox_texture_cache_globals.cache, tex8_runs[from].first - 1);	/* waits for the disk, texture by texture */
	port_xdk_forget_textures();
}
int port_texture_run_add(void *at, unsigned long size)
{
	unsigned long up = -(unsigned long)at & (TEX8_PAGE - 1);

	if (!TEX8_ON || !xbox_texture_cache_globals.cache || !xbox_texture_cache_globals.textures->valid || tex8_count == TEX8_RUNS) return FALSE;
	if ((unsigned long)at < 0x80000000 || (unsigned long)at + size > 0x84000000 || size < up + TEX8_SMALLEST * TEX8_PAGE) return FALSE;
	tex8_runs[tex8_count].at = (char *)at + up;
	tex8_runs[tex8_count++].pages = (size - up) / TEX8_PAGE;
	port_tex8_wait();	/* what lay there before may still be on its way through the chip */
	tex8_kind(&tex8_runs[tex8_count - 1], PAGE_WRITECOMBINE);
	if (!xbox_texture_cache_globals.stolen_memory) tex8_enter();

	return TRUE;
}
void port_texture_run_back(void *at)
{
	int i;

	port_pace6_finish();	/* copies of a checkpoint may lie in it (disk9) */
	for (i = 0; i < tex8_count; i++)
	{
		if (tex8_runs[i].at == (char *)(((unsigned long)at + TEX8_PAGE - 1) & -TEX8_PAGE))
		{
			tex8_leave(i);
			tex8_kind(&tex8_runs[i], 0);
			for (tex8_count--; i < tex8_count; i++) { tex8_runs[i].at = tex8_runs[i + 1].at; tex8_runs[i].pages = tex8_runs[i + 1].pages; }
			if (!xbox_texture_cache_globals.stolen_memory) tex8_enter();
			return;
		}
	}
}
/* the end of a level: everything back, before anything else is read into it */
static void tex8_close(void)
{
	port_pace6_finish();
	tex8_leave(0);
	while (tex8_count) { tex8_count--; tex8_kind(&tex8_runs[tex8_count], 0); }
	tex8_below = NULL;
}
extern int bsp8_n; extern unsigned bsp8_room_start, bsp8_room_end;	/* bsp8_load.h: the room in front of the sections, the same for all of them */
void port_tex8_level(void)
{
	if (TEX8_ON & 1 && bsp8_n && bsp8_room_end) port_texture_run_add((void *)(0x80000000 | bsp8_room_start), bsp8_room_end - bsp8_room_start);
	if (TEX8_ON & 2 && port_slim8_size) port_texture_run_add((void *)(0x80000000 | port_slim8_at), port_slim8_size);
}
void port_tex8_section(void *start)
{

	if (tex8_below) { port_texture_run_back(tex8_below); tex8_below = NULL; }
	if (start && TEX8_ON & 1 && !bsp8_n)
	{
		unsigned long end = (TAG_CACHE_BASE_ADDRESS + port_tags_size() + TEX8_PAGE - 1) & -TEX8_PAGE;

		if ((unsigned long)start > end && port_texture_run_add((void *)end, ((unsigned long)start & -TEX8_PAGE) - end)) tex8_below = (void *)end;
	}
}
