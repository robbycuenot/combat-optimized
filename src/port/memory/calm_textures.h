/* 1920x1080: a view that needs a little more texture memory than there is. Whoever finds no free place pushes out what was not used for the
   longest time; if everything was used in the last picture, that is a texture this picture still needs. It is read again, pushes out the
   next one, and so on: one new texture on the screen can cost a dozen reads of 10 to 15 ms each. O_calm_textures (KB, 0: off, 512 is meant)
   ends that:
   - Textures used in the last two pictures are not pushed out. A new one that would need such a place comes without its finest level (or
     two or three, softer_textures.h), so it finds a small one.
   - Between two pictures, as long as less than so many KB are free of textures in use, one of these gives up its finest level. That needs
     no disk: the finest level lies first in memory, so the texture simply begins later and the pages in front of it are free. The largest
     go first, bump maps before pictures of the same size.
   - A whole texture is only read again when more than twice as much is free, or giving up and reading would take turns for ever.
   What differs: in such a view some large textures have half as many dots each way; close by they look softer. Where memory is enough nothing
   is different. Part of cache/xbox_texture_cache.c, included by softer_textures.h */
enum { CALM_AGE = 3, CALM_RUN = 16 /* pages: shorter gaps do not count as room */, CALM_LEAST = 32768 };
#define CALM_ON (PORT_1080 && port_opt[O_calm_textures] > 0 && !xbox_texture_cache_globals.stolen_memory && !port_loan_count)
#define CALM_PAGES (port_opt[O_calm_textures] / 4)
unsigned long port_lruv_room(struct lruv_cache *cache, long run, unsigned long age);
void port_lruv_trim(struct lruv_cache *cache, long block_index, long pages);
int calm_halved, calm_small; /* for tests: how often */
static int calm_loading;
static long calm_room; /* pages free of what is in use, at the last look */

/* inside softer_load: is there no place for this size but one of a texture in use, and a smaller size left to try? */
static boolean calm_smaller(struct bitmap_data const *bitmap, int more)
{
	return calm_loading && more && port_lruv_hole_age(xbox_texture_cache_globals.cache, bitmap->pixels_size) < CALM_AGE;
}
/* a texture that is drawn now and not there. TRUE: it was loaded smaller; FALSE: load it as ever */
static boolean calm_load(struct bitmap_data *bitmap)
{
	boolean loaded;

	if (!CALM_ON || port_lruv_hole_age(xbox_texture_cache_globals.cache, bitmap->pixels_size) >= CALM_AGE) return FALSE;
	calm_loading = TRUE;
	loaded = softer_load(bitmap);
	calm_loading = FALSE;
	calm_small += loaded;
	return loaded;
}
/* a texture that is not drawn, only asked for ahead (load is PORT_AHEAD): it comes when it is drawn, if it would push out one in use */
static boolean calm_not_now(struct bitmap_data const *bitmap, int load)
{
	return load == PORT_AHEAD && CALM_ON && port_lruv_hole_age(xbox_texture_cache_globals.cache, bitmap->pixels_size) < CALM_AGE;
}
/* may a whole texture of this size come back? */
static boolean calm_may_grow(long size) { return !CALM_ON || calm_room >= 2 * CALM_PAGES + (size >> 12); }
static struct softer_texture *softer_unused(void)
{
	int i;

	for (i = 0; i < SOFTER_KEPT; i++)
		if (!softer[i].bitmap && softer[i].copy.cache_block_index == NONE) return &softer[i];
	return NULL;
}
static struct texture_datum *calm_choose(void)
{
	struct data_iterator iterator;
	struct texture_datum *texture, *best = NULL;
	long most = 0;
	int i;

	data_iterator_new(&iterator, xbox_texture_cache_globals.textures);
	while ((texture = data_iterator_next(&iterator)))
	{
		struct bitmap_data *bitmap = texture->bitmap;
		long finest;

		if (!texture->available || !texture->postprocessed || !bitmap || bitmap->type != _bitmap_type_2d ||
			TEST_FLAG(bitmap->flags, _bitmap_linear_bit) || bitmap->mipmap_count < 2 || MIN(bitmap->width, bitmap->height) < 128)
			continue;
		finest = bitmap_mipmap_get_pixel_data_size(bitmap, 0);
		if (finest < CALM_LEAST || finest & 4095) continue;
		if (bitmap->format == _bitmap_format_p8_bump) finest *= 2;
		if (finest <= most) continue;
		for (i = 0; i < SOFTER_KEPT && softer[i].bitmap != bitmap && &softer[i].copy != bitmap; i++);
		if (i < SOFTER_KEPT) continue; /* small already */
		best = texture;
		most = finest;
	}
	return best;
}
/* the chip is done with it. Returns the pages that are free now */
static long calm_halve(struct softer_texture *e, struct texture_datum *texture)
{
	struct bitmap_data *bitmap = texture->bitmap;
	long finest = bitmap_mipmap_get_pixel_data_size(bitmap, 0);
	short width = bitmap->width, height = bitmap->height, levels = bitmap->mipmap_count;

	port_lruv_trim(xbox_texture_cache_globals.cache, bitmap->cache_block_index, finest / 4096);
	bitmap->base_address = (char *)bitmap->base_address + finest;
	bitmap->width /= 2;
	bitmap->height /= 2;
	bitmap->mipmap_count--;
	texture_cache_initialize_hardware_format(bitmap, &texture->texture);
	bitmap->width = width;
	bitmap->height = height;
	bitmap->mipmap_count = levels;
	e->bitmap = bitmap;
	e->block = bitmap->cache_block_index;
	e->fewer = 1;
	calm_halved++;
	return finest / 4096;
}
/* between two pictures */
static void calm_idle(void)
{
	struct softer_texture *e;
	struct texture_datum *texture;
	int waited = FALSE;

	if (!CALM_ON) return;
	calm_room = port_lruv_room(xbox_texture_cache_globals.cache, CALM_RUN, CALM_AGE);
	while (calm_room < CALM_PAGES && (e = softer_unused()) && (texture = calm_choose()))
	{
		if (!waited)
		{
			port_texture_let_go();
			waited = TRUE;
		}
		calm_room += calm_halve(e, texture);
	}
#ifndef PORT_PLAYER
	if (waited) port_log("!texture memory tight: %d textures without their finest level so far, %d KB of room", calm_halved, (int)calm_room * 4);
#endif
}
