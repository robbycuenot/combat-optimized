/* When the texture memory is full, a texture that is needed now is loaded without its finest level, or without two: a quarter or a sixteenth of the place, only softer. Before, the game's
   striped stand-in was drawn. As soon as there is a place where nothing was drawn for two seconds, the whole texture is read beside it, without waiting, and takes over.
   Part of cache/xbox_texture_cache.c. Its descriptor always says what the whole texture is; only the loaded one is smaller. */
enum { SMALL12_KEPT = 48 };
static struct small12_texture
{
	struct bitmap_data *bitmap;		/* NULL: free as soon as copy has no block */
	long block;				/* the small one */
	struct bitmap_data copy;		/* first the whole texture on its way, after the exchange the small one, until its place is needed */
} small12[SMALL12_KEPT];
extern int port_pictures, sharp10_rest; int small12_made, small12_whole;

/* the texture without its finest level(s), read at once; FALSE: not even that fits, or it has no smaller one */
static boolean small12_load(struct bitmap_data *bitmap)
{
	struct small12_texture *e = NULL; short width = bitmap->width, height = bitmap->height, levels = bitmap->mipmap_count; long size = bitmap->pixels_size, offset = bitmap->pixels_offset; int i, k; boolean loaded = FALSE;

	if (!port_opt[O_small12] || bitmap->type != _bitmap_type_2d || TEST_FLAG(bitmap->flags, _bitmap_linear_bit)) return FALSE;
	for (i = 0; i < SMALL12_KEPT; i++) if (!small12[i].bitmap && small12[i].copy.cache_block_index == NONE) { e = &small12[i]; break; }
	if (!e) return FALSE;
	sharp10_rest = port_pictures + 1200;		/* the redrawn pictures of the HUD make room */
	for (k = 0; k < 2 && !loaded && bitmap->mipmap_count > 1 && MIN(bitmap->width, bitmap->height) >= 64; k++)
	{
		long finest = bitmap_mipmap_get_pixel_data_size(bitmap, 0);

		if (finest & 511) break;
		bitmap->width /= 2; bitmap->height /= 2; bitmap->mipmap_count--; bitmap->pixels_size -= finest; bitmap->pixels_offset += finest;
		loaded = texture_cache_start_loading_bitmap(bitmap, TRUE);
	}
	if (loaded)
	{
		e->bitmap = bitmap; e->block = bitmap->cache_block_index; small12_made++;
#ifndef PORT_PLAYER
		port_log("texture memory full: %s %dx%d instead of %dx%d", tag_get_name(bitmap->tag_index), bitmap->width, bitmap->height, width, height);
#endif
	}
	bitmap->width = width; bitmap->height = height; bitmap->mipmap_count = levels; bitmap->pixels_size = size; bitmap->pixels_offset = offset;

	return loaded;
}

/* once in every picture */
static void small12_idle(void)
{
	static int when; int i, busy = FALSE;

	for (i = 0; i < SMALL12_KEPT; i++)
	{
		struct small12_texture *e = &small12[i]; struct texture_datum *whole;

		if (!e->bitmap) continue;
		if (e->bitmap->cache_block_index != e->block) { e->bitmap = NULL; continue; }		/* the small one was pushed out: the next time all of it is read as ever */
		if (e->copy.cache_block_index == NONE) continue;
		busy = TRUE; whole = texture_get(e->copy.cache_block_index); lruv_block_touch(xbox_texture_cache_globals.cache, e->copy.cache_block_index);
		if (!whole->available) continue;
		{
			long block = e->copy.cache_block_index; void *at = e->copy.base_address; struct texture_datum *little = texture_get(e->block);

			e->copy.cache_block_index = e->block; e->copy.base_address = e->bitmap->base_address; little->bitmap = &e->copy;
			e->bitmap->cache_block_index = block; e->bitmap->base_address = at; whole->bitmap = e->bitmap; whole->postprocessed = TRUE;
			e->bitmap = NULL; small12_whole++;
		}
	}
	if (busy || port_pictures < when || xbox_texture_cache_globals.stolen_memory || port_loan_count) return;
	for (i = 0; i < SMALL12_KEPT; i++)
	{
		struct small12_texture *e = &small12[i];

		if (!e->bitmap || port_lruv_hole_age(xbox_texture_cache_globals.cache, e->bitmap->pixels_size) < 120) continue;
		when = port_pictures + 10; e->copy = *e->bitmap; e->copy.cache_block_index = NONE; e->copy.base_address = NULL;
		if (!texture_cache_start_loading_bitmap(&e->copy, FALSE)) e->copy.cache_block_index = NONE;
		return;
	}
}

void small12_forget(void)		/* another level */
{
	int i; for (i = 0; i < SMALL12_KEPT; i++) { small12[i].bitmap = NULL; if (small12[i].copy.cache_block_index != NONE && small12[i].copy.tag_index) lruv_block_delete(xbox_texture_cache_globals.cache, small12[i].copy.cache_block_index); small12[i].copy.cache_block_index = NONE; }
}
