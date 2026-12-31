/* A square of falling snow is a picture with a few flakes in it and nothing between them. Several hundred of them are in view, and together they cover the screen five times or more: nearly
   all of the dots that the chip looks up are empty. Here each square is drawn as a few small rectangles around what is in it. They are found out once per picture (sparse_look): from the
   dots that are not empty, one box around every group of them, then boxes joined two by two, those first that grow least by it. All stages are kept, and a square takes the one that costs
   least at its size: many boxes near the eye, one or two far away.
   Boxes never touch each other, so no dot is drawn twice, and what is left out has an opacity of exactly 0 in every size of the picture that the chip may use there.
   Option snow_pieces: how many dots a further rectangle has to save (0: off, 400 suggested). Included by render_sprite.c */
enum { SPARSE_CELLS = 64, SPARSE_BOXES = 32, SPARSE_MOST = 16, SPARSE_STAGES = 8, SPARSE_RECTANGLES = 56, SPARSE_MORE = 640 /* rectangles more than squares */ };
struct sparse_box { signed char x0, y0, x1, y1; };		/* cells, the ends are not in it any more */
struct sparse_stage { float area; short first, count; };		/* area: share of the whole square */
static struct sparse_picture
{
	struct bitmap_data const *bitmap; long pixels; IDirect3DBaseTexture8 const *texture; unsigned long data; int state;		/* 0: not looked at, 1: known, -1: nothing for it */
	struct sparse_stage stages[2][SPARSE_STAGES]; int stage_count[2]; __m128 rectangles[2][SPARSE_RECTANGLES];		/* [0]: enlarged, only the full size is used; [1]: any size. x0 x1 y0 y1 */
	float width;		/* of the picture as it is loaded */
} sparse_pictures[2] __attribute__((aligned(16)));
static int sparse_next; static float sparse_price; static int sparse_short;		/* the room for corners did not suffice in this window */
static struct build_sprite_data const *sparse_data; static struct bitmap_data const *sparse_bitmap; static struct sparse_picture const *sparse_known;		/* asked for last in this window */
__attribute__((used)) volatile int sparse_said[6];		/* of the last window: squares, rectangles; share of the squares that is drawn, 1/1000; rectangles refused; price; pictures looked at */
static float sparse_dots, sparse_dots_drawn;

/* marks what the texels from a to b (in cells, b not included) can show; over the edge it goes on at the other side */
static void sparse_mark(unsigned long (*cells)[2], int x0, int y0, int x1, int y1)
{
	int x, y;
	for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) cells[y & (SPARSE_CELLS - 1)][x >> 5 & 1] |= 1ul << (x & 31);
}
static int sparse_floor(float v) { return (int)(v + 128.f) - 128; }
static int sparse_set(unsigned long const (*cells)[2], int x, int y) { return x >= 0 && y >= 0 && x < SPARSE_CELLS && y < SPARSE_CELLS && (cells[y][x >> 5] >> (x & 31) & 1); }
static int sparse_joined(struct sparse_box const *a, struct sparse_box const *b, struct sparse_box *both)		/* how much larger one box around both is */
{
	both->x0 = MIN(a->x0, b->x0); both->y0 = MIN(a->y0, b->y0); both->x1 = MAX(a->x1, b->x1); both->y1 = MAX(a->y1, b->y1);
	return (both->x1 - both->x0) * (both->y1 - both->y0) - (a->x1 - a->x0) * (a->y1 - a->y0) - (b->x1 - b->x0) * (b->y1 - b->y0);
}
static int sparse_touch(struct sparse_box const *a, struct sparse_box const *b) { return a->x0 <= b->x1 && b->x0 <= a->x1 && a->y0 <= b->y1 && b->y0 <= a->y1; }
/* the boxes around every group of cells that hang together, also by a corner. Clears the cells */
static int sparse_groups(unsigned long (*cells)[2], struct sparse_box *boxes)
{
	static short todo[SPARSE_CELLS * SPARSE_CELLS]; int count = 0, x, y;
	for (y = 0; y < SPARSE_CELLS; y++) for (x = 0; x < SPARSE_CELLS; x++) if (sparse_set((unsigned long const (*)[2])cells, x, y))
	{
		struct sparse_box b = { x, y, x + 1, y + 1 }; int n = 0, i, k, best = 0, least = 1 << 30;
		todo[n++] = y << 6 | x; cells[y][x >> 5] &= ~(1ul << (x & 31));
		while (n)
		{
			int const at = todo[--n], cx = at & 63, cy = at >> 6;
			b.x0 = MIN(b.x0, cx); b.x1 = MAX(b.x1, cx + 1); b.y0 = MIN(b.y0, cy); b.y1 = MAX(b.y1, cy + 1);
			for (k = 0; k < 9; k++) { int const nx = cx + k % 3 - 1, ny = cy + k / 3 - 1; if (sparse_set((unsigned long const (*)[2])cells, nx, ny)) { cells[ny][nx >> 5] &= ~(1ul << (nx & 31)); todo[n++] = ny << 6 | nx; } }
		}
		if (count < SPARSE_BOXES) { boxes[count++] = b; continue; }
		for (i = 0; i < count; i++) { struct sparse_box both; int const more = sparse_joined(&boxes[i], &b, &both); if (more < least) { least = more; best = i; } }
		sparse_joined(&boxes[best], &b, &boxes[best]);
	}
	return count;
}
/* returns how many stages there are */
static int sparse_stages(struct sparse_box *boxes, int count, struct sparse_stage *stages, __m128 *rectangles)
{
	int n = 0, used = 0, i, j, last = 1000;
	while (count)
	{
		int a = -1, b = -1, least = 1 << 30; struct sparse_box both;
		for (i = 0; i < count && a < 0; i++) for (j = i + 1; j < count; j++) if (sparse_touch(&boxes[i], &boxes[j])) { a = i; b = j; break; }
		if (a < 0)
		{
			if (count <= SPARSE_MOST && (count * 4 <= last * 3 || count == 1) && n < SPARSE_STAGES && used + count <= SPARSE_RECTANGLES)
			{
				int area = 0; float const size = 1.f / SPARSE_CELLS;
				for (i = 0; i < count; i++) { area += (boxes[i].x1 - boxes[i].x0) * (boxes[i].y1 - boxes[i].y0); rectangles[used + i] = _mm_setr_ps(boxes[i].x0 * size, boxes[i].x1 * size, boxes[i].y0 * size, boxes[i].y1 * size); }
				stages[n].area = area * size * size; stages[n].first = used; stages[n].count = count; n++; used += count; last = count;
			}
			if (count == 1) break;
			for (i = 0; i < count; i++) for (j = i + 1; j < count; j++) { int const more = sparse_joined(&boxes[i], &boxes[j], &both); if (more < least) { least = more; a = i; b = j; } }
		}
		sparse_joined(&boxes[a], &boxes[b], &boxes[a]); boxes[b] = boxes[--count];
	}
	return n;
}
/* the picture has to be DXT3 (opacity in 4 bits per texel), square, one sprite in all of it */
static __attribute__((noinline)) void sparse_look(struct sparse_picture *p, struct bitmap_data const *bitmap, IDirect3DBaseTexture8 const *texture)
{
	unsigned long cells[2][SPARSE_CELLS][2]; struct sparse_box boxes[SPARSE_BOXES]; byte const *data = (byte const *)(texture->Data | 0x80000000);
	int const size = 1 << (texture->Format >> 20 & 15), high = 1 << (texture->Format >> 24 & 15), levels = texture->Format >> 16 & 15; int level, x, y, i, k;

	p->bitmap = bitmap; p->pixels = bitmap->pixels_offset; p->texture = texture; p->data = texture->Data; p->state = -1; p->width = size; sparse_said[5]++;
	if (size != high || size < 64 || size > 256) return;
	memset(cells, 0, sizeof cells);
	for (level = 0; level < levels && size >> level >= 4; level++)
	{
		int const n = size >> level; float const cell = (float)SPARSE_CELLS / n;
		for (y = 0; y < n; y += 4) for (x = 0; x < n; x += 4, data += 16)
		{
			unsigned long const m = port_trim_block((unsigned long const *)data, TRUE);
			for (i = 0; m >> i; i++) if (m >> i & 1)
			{	/* half a texel more on every side: the smoothing reads that far */
				int const x0 = sparse_floor((x + (i & 3) - .5f) * cell), y0 = sparse_floor((y + (i >> 2) - .5f) * cell), x1 = -sparse_floor((x + (i & 3) + 1.5f) * -cell), y1 = -sparse_floor((y + (i >> 2) + 1.5f) * -cell);
				for (k = level != 0; k < 2; k++) sparse_mark(cells[k], x0, y0, x1, y1);
			}
		}
	}
	for (k = 0; k < 2; k++) p->stage_count[k] = sparse_stages(boxes, sparse_groups(cells[k], boxes), p->stages[k], p->rectangles[k]);
	if (p->stage_count[0] && p->stage_count[1]) p->state = 1;
}
static struct sparse_picture const *sparse_get(struct bitmap_data const *bitmap)
{
	IDirect3DBaseTexture8 const *texture = _texture_cache_bitmap_get_hardware_format(bitmap, FALSE, FALSE); struct sparse_picture *p; int i;
	if (!texture) return 0;
	for (i = 0; i < 2; i++) { p = &sparse_pictures[i]; if (p->state && p->bitmap == bitmap && p->pixels == bitmap->pixels_offset && p->texture == texture && p->data == texture->Data) return p->state > 0 ? p : 0; }
	p = &sparse_pictures[sparse_next++ & 1]; sparse_look(p, bitmap, texture);
	return p->state > 0 ? p : 0;
}

/* between build_sprites_begin and the first sprite */
void sparse_begin(struct build_sprite_data const *data, short orientation)
{
	struct shader_effect const *shader = data->shader; static int tags; extern int port_tags_changed;
	if (tags != port_tags_changed) { tags = port_tags_changed; sparse_pictures[0].state = sparse_pictures[1].state = 0; }		/* another map can have other pictures at the same addresses */
	sparse_data = 0; sparse_bitmap = 0; sparse_short = 0; sparse_dots = sparse_dots_drawn = 0.f; sparse_said[0] = sparse_said[1] = sparse_said[3] = 0;
	if (!port_opt[O_snow_pieces] || orientation != _build_sprite_normal || debug_sprites || port_opt[O_test_effect_groups] || !shader || shader->effect.framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_blend ||
		shader->effect.secondary_map.index != NONE || !port_opt[O_effect_alpha_cut] || data->flags & (FLAG(_build_sprites_first_person_bit) | FLAG(_build_sprites_screen_space_bit)) || port_thin > 0.f) return;
	{ extern void port_corner_pictures(void); port_corner_pictures(); }
	sparse_data = data; sparse_price = MAX(sparse_price, (real)port_opt[O_snow_pieces]);
}
/* rectangles more than squares that the group may have; asked by build_sprite_get_group. The corners of a window are limited, and an effect that finds none is not drawn: what everything
   else took in the window before stays free, and 2048 more */
static long sparse_corners, sparse_picture_index;		/* what the snow kept in the window before, and when that was */
static short sparse_room(struct build_sprite_data const *data)
{
	extern long port_dynamic_vertices_left(short type); long more;
	if (sparse_data != data || data->group_count > 1) return 0;		/* the first picture only; the count already has this one */
	if (render.frame_index - sparse_picture_index > 1ul) sparse_corners = 0;
	more = (port_dynamic_vertices_left(_rasterizer_vertex_type_dynamic_unlit) + sparse_corners - 2048) / NUMBER_OF_VERTICES_PER_SPRITE - data->maximum_sprite_count;
	return PIN(more, 0, SPARSE_MORE);
}
/* The same as build_sprite for one that faces the viewer. left: how many may still come after it. FALSE: build_sprite has to do it */
boolean sparse_sprite(struct build_sprite_data *data, short sequence_index, short sprite_index, real_point3d const *position, real rotation, real scale, real_argb_color const *color, real fade, long left)
{
	struct render_frustum const *f = &render.frustum; struct bitmap_group const *bitmap_group; struct bitmap_group_sequence const *sequence; struct bitmap_group_sprite const *sprite; struct bitmap_data *bitmap; struct build_sprite_group *group; struct sparse_picture const *p;
	real sine = 0.f, cosine = 1.f, z, coverage, color_alpha, dots, least = 1e30f; __m128 origin4, px, py, zz, low, high, sides, a, c; pixel32 color_pixel; byte alpha; int g, i, k, best = 0, quads = 0;

	if (sparse_data != data || data->sprite_count >= data->maximum_sprite_count || scale == 0.f) return FALSE;
	bitmap_group = bitmap_group_get(data->bitmap_group_index);
	if ((unsigned long)(long)sequence_index >= (unsigned long)bitmap_group->sequences.count) return FALSE;
	sequence = (struct bitmap_group_sequence const *)bitmap_group->sequences.address + sequence_index;
	if (sequence->first_bitmap_index == NONE || (unsigned long)(long)sprite_index >= (unsigned long)sequence->sprites.count) return FALSE;
	sprite = (struct bitmap_group_sprite const *)sequence->sprites.address + sprite_index; bitmap = (struct bitmap_data *)bitmap_group->bitmaps.address + sprite->bitmap_index;
	for (g = 0; g < data->group_count && data->groups[g].bitmap != bitmap; g++) ;
	if (g == data->group_count) return FALSE;		/* the first of every picture makes the group */
	group = &data->groups[g];
	if (!group->vertices || bitmap->format != _bitmap_format_dxt3 || sprite->bounds.x0 != 0.f || sprite->bounds.y0 != 0.f || sprite->bounds.x1 != 1.f || sprite->bounds.y1 != 1.f ) return FALSE;
	if (bitmap != sparse_bitmap) { sparse_known = sparse_get(bitmap); sparse_bitmap = bitmap; }
	if (!(p = sparse_known)) return FALSE;
	if (group->sprite_count >= data->maximum_sprite_count + PORT_ROOM(data, g)) return TRUE;

	origin4 = port_transform(&f->world_to_view, position); z = _mm_cvtss_f32(_mm_movehl_ps(origin4, origin4));
	if (z >= 0.f) return FALSE;
	if (rotation != 0.f) port_sine_cosine(rotation, &sine, &cosine);
	scale *= bitmap->width; zz = _mm_shuffle_ps(origin4, origin4, _MM_SHUFFLE(2, 2, 2, 2));
	smoke_corners_get(sprite, _mm_loadu_ps(&sprite->bounds.x0), origin4, 0, scale, sine, cosine, &px, &py);
	a = _mm_unpacklo_ps(px, py); c = _mm_unpackhi_ps(px, py);
	low = _mm_min_ps(_mm_min_ps(a, c), PORT_SPLAT(global_null_rectangle3d->x0)); high = _mm_max_ps(_mm_max_ps(a, c), PORT_SPLAT(global_null_rectangle3d->x1));
	low = _mm_min_ps(low, _mm_movehl_ps(low, low)); high = _mm_max_ps(high, _mm_movehl_ps(high, high));
	coverage = port_view_fraction(f, _mm_shuffle_ps(low, zz, _MM_SHUFFLE(0, 0, 1, 0)), _mm_shuffle_ps(high, zz, _MM_SHUFFLE(0, 0, 1, 0)), &sides);
	color_pixel = port_color(color, &color_alpha); alpha = (byte)(color_alpha * fade); color_pixel = (color_pixel & 0x00ffffff) | (unsigned long)alpha << 24;

	if (coverage > 0.f && alpha)
	{
		real const pixel = scale * f->projection_world_to_screen.i / (-p->width * z);		/* pixels of 480 lines per texel. Above 1.4 the full size is used, as for the trimmed squares */
		struct sparse_stage const *stages; __m128 const *r; int const near_eye = pixel > 1.4f, room = data->maximum_sprite_count + PORT_ROOM(data, g) - group->sprite_count - left;

		k = !near_eye; stages = p->stages[k]; dots = scale * f->projection_world_to_screen.i / z; dots = dots * dots * (PORT_OUT_H / 480.f) * (PORT_OUT_H / 480.f);
		for (i = 0; i < p->stage_count[k]; i++)		/* from many to one */
		{
			real const cost = stages[i].area * dots + stages[i].count * sparse_price;
			if (cost >= least) continue;
			if (stages[i].count > room && i + 1 < p->stage_count[k]) { sparse_short = 1; sparse_said[3]++; continue; }
			least = cost; best = i;
		}
		quads = stages[best].count; r = p->rectangles[k] + stages[best].first;
		{
			byte *to = (byte *)group->vertices + sizeof(struct dynamic_unlit_vertex) * NUMBER_OF_VERTICES_PER_SPRITE * group->sprite_count; __m128 const color4 = _mm_load_ss((float const *)&color_pixel);
			for (i = 0; i < quads; i++, to += 96)
			{
				__m128 const b = r[i], u = _mm_shuffle_ps(b, b, _MM_SHUFFLE(0, 1, 1, 0)), v = _mm_shuffle_ps(b, b, _MM_SHUFFLE(2, 2, 3, 3)), e = _mm_unpacklo_ps(zz, u), h = _mm_unpackhi_ps(zz, u), upper = _mm_unpacklo_ps(v, color4), lower = _mm_unpacklo_ps(_mm_movehl_ps(v, v), color4);
				smoke_corners_get(sprite, b, origin4, 0, scale, sine, cosine, &px, &py); a = _mm_unpacklo_ps(px, py); c = _mm_unpackhi_ps(px, py);
				/* straight through write-combined memory, nothing skipped */
				_mm_storel_pi((__m64 *)to, a); _mm_storel_pi((__m64 *)(to + 8), e); _mm_storel_pi((__m64 *)(to + 16), upper);
				_mm_storeh_pi((__m64 *)(to + 24), a); _mm_storeh_pi((__m64 *)(to + 32), e); _mm_storel_pi((__m64 *)(to + 40), upper);
				_mm_storel_pi((__m64 *)(to + 48), c); _mm_storel_pi((__m64 *)(to + 56), h); _mm_storel_pi((__m64 *)(to + 64), lower);
				_mm_storeh_pi((__m64 *)(to + 72), c); _mm_storeh_pi((__m64 *)(to + 80), h); _mm_storel_pi((__m64 *)(to + 88), lower);
			}
		}
		sparse_said[0]++; sparse_said[1] += quads; sparse_dots += dots; sparse_dots_drawn += dots * stages[best].area;
	}
	/* what build_sprite counts */
	_mm_storel_pi((__m64 *)&data->centroid.x, _mm_add_ps(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)&data->centroid.x), origin4)); data->centroid.z += z;
	data->sprite_count++; build_sprite_globals.screen_coverage += coverage;
	if (coverage > BIG_SPRITE_SCREEN_COVERAGE && build_sprite_globals.big_sprite_count++ > MAXIMUM_BIG_SPRITES) { data->sprite_count--; return TRUE; }
	group->sprite_count += quads;
	return TRUE;
}
/* before build_sprites_end: corners that were not used can be had by the next group. Always whole squares: the second picture of the replaced depth is laid by the number of the corner */
void sparse_end(struct build_sprite_data *data)
{
	extern long port_dynamic_vertices_give_back(long index, long used);
	if (sparse_data != data) return;
	sparse_corners = 0; sparse_picture_index = render.frame_index;
	if (data->group_count == 1 && data->groups[0].vertices) sparse_corners = port_dynamic_vertices_give_back(data->groups[0].vertex_buffer_index, NUMBER_OF_VERTICES_PER_SPRITE * MAX(data->groups[0].sprite_count, 1));
	/* too little room: fewer rectangles for all from the next picture on, not none for the last ones */
	sparse_price = sparse_short ? MIN(sparse_price * 1.25f, 20000.f) : MAX(sparse_price * .98f, (real)port_opt[O_snow_pieces]);
	sparse_said[2] = sparse_dots > 0.f ? (int)(1000.f * sparse_dots_drawn / sparse_dots) : 0; sparse_said[4] = (int)sparse_price; sparse_data = 0;
}
