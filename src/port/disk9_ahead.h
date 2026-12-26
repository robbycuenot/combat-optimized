/* Two sorts of textures were always asked for only when the picture already waited for them, one after the other, about 13 ms each (option disk9_ahead; found in agents/disk9.md). Included by xbox_texture_cache.c.
   1: the rifle's compass and ammunition numbers are a bitmap of their own for each direction and each number, 2.7 KB, one behind the other in the file: with the first one all of them are read.
   2: grenades: nothing announces the picture of the grenade that is thrown first. Looked at every 120 pictures (texture_cache_idle).
   Only into memory whose textures were not used for 60 pictures, so nothing is pushed out that is wanted. The game itself is not touched. */
#include "scenario.h"
#include "game_globals.h"
#include "model_definitions.h"
#include "object_definitions.h"
#include "shader_definitions.h"
enum { AHEAD9_ONE = 4096, AHEAD9_LEAST = 4, AHEAD9_MOST = 64, AHEAD9_ALL = 160 * 1024, AHEAD9_AGE = 60 };
long port_ahead9[2];	/* textures asked for early: of 1, of 2 */
/* TRUE: it is there or on its way, or there is room for it */
static boolean ahead9_one(struct bitmap_data *bitmap, int why)
{
	if (!TEST_FLAG(bitmap->flags, _bitmap_cached_bit)) return FALSE;
	if (bitmap->cache_block_index != NONE) { lruv_block_touch(xbox_texture_cache_globals.cache, bitmap->cache_block_index); return TRUE; }
	if (port_lruv_hole_age(xbox_texture_cache_globals.cache, bitmap->pixels_size) < AHEAD9_AGE) return FALSE;
	port_ahead9[why]++;
	return texture_cache_start_loading_bitmap(bitmap, FALSE);
}
static __attribute__((noinline, cold)) void ahead9_group(struct bitmap_data const *first)
{
	struct bitmap_group *group; long i, all = 0;

	if (!(DISK9_AHEAD & 1) || xbox_texture_cache_globals.stolen_memory || first->pixels_size > AHEAD9_ONE || first->tag_index == NONE) return;
	group = bitmap_group_get(first->tag_index);
	if (group->bitmaps.count < AHEAD9_LEAST || group->bitmaps.count > AHEAD9_MOST) return;
	for (i = 0; i < group->bitmaps.count; i++)
	{
		struct bitmap_data *b = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, i, struct bitmap_data);

		if (b->pixels_size > AHEAD9_ONE) return;
		all += b->pixels_size;
	}
	if (all > AHEAD9_ALL) return;
	for (i = 0; i < group->bitmaps.count; i++) if (!ahead9_one(TAG_BLOCK_GET_ELEMENT(&group->bitmaps, i, struct bitmap_data), 0)) return;
}
static void ahead9_map(struct tag_reference const *map)
{
	if (map->index != NONE && bitmap_group_get(map->index)->bitmaps.count == 1) ahead9_one(TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(map->index)->bitmaps, 0, struct bitmap_data), 1);
}
static void ahead9_object(long definition)
{
	struct model *model; long i;

	if (definition == NONE || object_definition_get(definition)->object.model.index == NONE) return;
	model = model_definition_get(object_definition_get(definition)->object.model.index);
	for (i = 0; i < model->shaders.count && i < 8; i++)
	{
		long shader = TAG_BLOCK_GET_ELEMENT(&model->shaders, i, struct model_shader_reference)->shader.index;

		if (shader == NONE || shader_definition_get(shader)->base.type != _shader_type_model) continue;
		ahead9_map(&((struct shader_model *)shader_definition_get(shader))->model.base_map);
		ahead9_map(&((struct shader_model *)shader_definition_get(shader))->model.multipurpose_map);
	}
}
__attribute__((noinline, cold)) void ahead9_look(void)
{
	long i;

	if (xbox_texture_cache_globals.stolen_memory || global_scenario_index == NONE || !global_game_globals) return;
	for (i = 0; i < global_game_globals->grenades.count && i < 4; i++)
	{
		struct game_globals_grenade *grenade = TAG_BLOCK_GET_ELEMENT(&global_game_globals->grenades, i, struct game_globals_grenade);

		ahead9_object(grenade->projectile.index);
		ahead9_object(grenade->item.index);
	}
}
