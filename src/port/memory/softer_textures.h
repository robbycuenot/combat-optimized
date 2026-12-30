/* When the texture memory is full, a texture that is needed now is loaded without its finest level, or without two: a quarter or a
   sixteenth of the place, only softer. Before, the game's striped stand-in was drawn. As soon as there is a place where nothing was drawn
   for two seconds, the whole texture is read beside it, without waiting, and takes over. Part of cache/xbox_texture_cache.c. Its descriptor
   always says what the whole texture is; only the loaded one is smaller. */
#define SOFTER_CAN(bitmap) ((bitmap)->mipmap_count > 1 && MIN((bitmap)->width, (bitmap)->height) >= 64)
enum { SOFTER_KEPT = 128 };
static struct softer_texture {
	struct bitmap_data *bitmap; /* NULL: free as soon as copy has no block */
	long block; /* the small one */
	int fewer; /* levels it goes without */
	struct bitmap_data copy; /* first the whole texture on its way, after the exchange the small one, until its place is needed */
} softer[SOFTER_KEPT];
extern int port_pictures, hud_sharp_rest;
int softer_made, softer_whole, softer_gave_way;
/* What was drawn without its texture in this picture. Pieces of the HUD and of the menus come last, when every texture is in use, and have no
   smaller level to load instead: without this they were missing as long as the view stayed */
enum { SOFTER_MISSING = 32 };
static struct bitmap_data const *softer_missing[SOFTER_MISSING];
static int softer_missed;
static void softer_miss(struct bitmap_data const *bitmap)
{
	int i;
	texmem_no_room(); /* the second screen buffer of 1080 lines gives way: texture_pieces_code.h */
	for (i = 0; i < softer_missed; i++)
		if (softer_missing[i] == bitmap) return;
	if (softer_missed < SOFTER_MISSING) softer_missing[softer_missed++] = bitmap;
}

#include "port/memory/calm_textures.h"

/* the texture without its finest level(s), read at once; FALSE: not even that fits, or it has no smaller one */
static boolean softer_load(struct bitmap_data *bitmap)
{
	struct softer_texture *e = NULL;
	short width = bitmap->width, height = bitmap->height, levels = bitmap->mipmap_count;
	long size = bitmap->pixels_size, offset = bitmap->pixels_offset;
	int i, k;
	boolean loaded = FALSE;

	if (!port_opt[O_softer_textures] || bitmap->type != _bitmap_type_2d || TEST_FLAG(bitmap->flags, _bitmap_linear_bit)) return FALSE;
	for (i = 0; i < SOFTER_KEPT; i++)
		if (!softer[i].bitmap && softer[i].copy.cache_block_index == NONE)
		{
			e = &softer[i];
			break;
		}
	if (!e) return FALSE;
	hud_sharp_rest = port_pictures + 1200; /* the redrawn pictures of the HUD make room */
	for (k = 0; k < (PORT_1080 ? 4 : 2) && !loaded && SOFTER_CAN(bitmap); k++)
	{
		long finest = bitmap_mipmap_get_pixel_data_size(bitmap, 0);

		if (finest & 511) break;
		bitmap->width /= 2;
		bitmap->height /= 2;
		bitmap->mipmap_count--;
		bitmap->pixels_size -= finest;
		bitmap->pixels_offset += finest;
		if (calm_smaller(bitmap, k < 3 && SOFTER_CAN(bitmap))) continue;
		loaded = texture_cache_start_loading_bitmap(bitmap, TRUE);
	}
	if (loaded)
	{
		e->bitmap = bitmap;
		e->block = bitmap->cache_block_index;
		e->fewer = k;
		softer_made++;
#ifndef PORT_PLAYER
		port_log("!texture memory full: %s %dx%d instead of %dx%d", tag_get_name(bitmap->tag_index), bitmap->width, bitmap->height, width,
			height);
#endif
	}
	bitmap->width = width;
	bitmap->height = height;
	bitmap->mipmap_count = levels;
	bitmap->pixels_size = size;
	bitmap->pixels_offset = offset;

	return loaded;
}

/* For the processor, which reads the light on the ground from the textures: is this one in memory? With a full cache the game's own question
   answers yes for a stand-in too, and then it read where the file happened to point. A small one is described in room as it is */
boolean port_texture_readable(struct bitmap_data **asked, struct bitmap_data *room)
{
	struct bitmap_data const *bitmap = *asked;
	int i, k;

	if (bitmap->cache_block_index == NONE || !bitmap->base_address) return FALSE;
	for (i = 0; i < SOFTER_KEPT; i++)
		if (softer[i].bitmap == bitmap && softer[i].block == bitmap->cache_block_index)
		{
			*room = *bitmap;
			for (k = 0; k < softer[i].fewer; k++)
			{
				room->pixels_size -= bitmap_mipmap_get_pixel_data_size(room, 0);
				room->width /= 2;
				room->height /= 2;
				room->mipmap_count--;
			}
			*asked = room;
			break;
		}

	return TRUE;
}

/* asked for without waiting: only what has no smaller level, the rest is loaded smaller when it is drawn */
static void softer_miss_small(struct bitmap_data const *bitmap)
{
	if (!SOFTER_CAN(bitmap)) softer_miss(bitmap);
}
/* between two pictures: one large texture is read again without its finest level, and its place is there for what was missing. The smallest that
   is enough, else the largest there is; then the next picture asks again */
static void softer_give_way(void)
{
	struct data_iterator iterator;
	struct texture_datum *texture;
	struct bitmap_data *best = NULL;
	long wanted = 0, most = 0;
	int i;

	for (i = 0; i < softer_missed; i++)
		if (softer_missing[i]->cache_block_index == NONE) wanted += softer_missing[i]->pixels_size + 4095 & ~4095;
	softer_missed = 0;
	if (!wanted || !(port_opt[O_softer_textures] & 2) || xbox_texture_cache_globals.stolen_memory || port_loan_count) return;
	data_iterator_new(&iterator, xbox_texture_cache_globals.textures);
	while ((texture = data_iterator_next(&iterator)))
	{
		struct bitmap_data *bitmap = texture->bitmap;
		long finest;

		if (!texture->available || !texture->postprocessed || !bitmap || bitmap->type != _bitmap_type_2d ||
			TEST_FLAG(bitmap->flags, _bitmap_linear_bit) || bitmap->mipmap_count < 2 || MIN(bitmap->width, bitmap->height) < 128)
			continue;
		finest = bitmap_mipmap_get_pixel_data_size(bitmap, 0);
		if (finest & 511) continue;
		for (i = 0; i < SOFTER_KEPT && softer[i].bitmap != bitmap && &softer[i].copy != bitmap; i++);
		if (i < SOFTER_KEPT) continue; /* small already */
		if (best && (most >= wanted ? finest < wanted || finest >= most : finest <= most)) continue;
		best = bitmap;
		most = finest;
	}
	if (!best) return;
	port_texture_let_go();
	lruv_block_delete(xbox_texture_cache_globals.cache, best->cache_block_index);
	softer_load(best);
	softer_gave_way++;
#ifndef PORT_PLAYER
	port_log("!texture memory full: %d KB missing, %d KB from %s", (int)(wanted >> 10), (int)(most >> 10), tag_get_name(best->tag_index));
#endif
}

/* once in every picture */
static void softer_idle(void)
{
	static int when;
	int i, busy = FALSE;

	softer_give_way();
	calm_idle();
	for (i = 0; i < SOFTER_KEPT; i++)
	{
		struct softer_texture *e = &softer[i];
		struct texture_datum *whole;

		if (!e->bitmap) continue;
		if (e->bitmap->cache_block_index != e->block)
		{ /* the small one was pushed out: the next time all of it is read as ever */
			e->bitmap = NULL;
			continue;
		}
		if (e->copy.cache_block_index == NONE) continue;
		busy = TRUE;
		whole = texture_get(e->copy.cache_block_index);
		lruv_block_touch(xbox_texture_cache_globals.cache, e->copy.cache_block_index);
		if (!whole->available) continue;
		{
			long block = e->copy.cache_block_index;
			void *at = e->copy.base_address;
			struct texture_datum *little = texture_get(e->block);

			e->copy.cache_block_index = e->block;
			e->copy.base_address = e->bitmap->base_address;
			little->bitmap = &e->copy;
			e->bitmap->cache_block_index = block;
			e->bitmap->base_address = at;
			whole->bitmap = e->bitmap;
			whole->postprocessed = TRUE;
			e->bitmap = NULL;
			softer_whole++;
		}
	}
	if (busy || port_pictures < when || xbox_texture_cache_globals.stolen_memory || port_loan_count) return;
	for (i = 0; i < SOFTER_KEPT; i++)
	{
		struct softer_texture *e = &softer[i];

		if (!e->bitmap || !calm_may_grow(e->bitmap->pixels_size) || port_lruv_hole_age(xbox_texture_cache_globals.cache, e->bitmap->pixels_size) < 120) continue;
		when = port_pictures + 10;
		e->copy = *e->bitmap;
		e->copy.cache_block_index = NONE;
		e->copy.base_address = NULL;
		if (!texture_cache_start_loading_bitmap(&e->copy, FALSE)) e->copy.cache_block_index = NONE;
		return;
	}
}

void softer_forget(void) /* another level */
{
	int i;
	softer_missed = 0;
	for (i = 0; i < SOFTER_KEPT; i++)
	{
		softer[i].bitmap = NULL;
		if (softer[i].copy.cache_block_index != NONE && softer[i].copy.tag_index)
			lruv_block_delete(xbox_texture_cache_globals.cache, softer[i].copy.cache_block_index);
		softer[i].copy.cache_block_index = NONE;
	}
}
