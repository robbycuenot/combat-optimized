/* option flat_mirrors: how far off is the quick way to draw the reflection on a bumpy wall (mirror_program.h)? Its direction is exact where the wall
   is flat and off by an angle that grows with the square of the slope: about 0.3 degrees at a slope of 5, 1.3 at 10, 3 at 15. What that changes in the
   picture depends on how quickly the mirrored picture changes from one direction to the next, and on how bright the reflection is. All three are
   looked up once for every material, in the pictures themselves. The quick way is only for materials where nothing can be seen of it; the others are
   drawn as before. Part of rasterizer/xbox/rasterizer_xbox_environment.c */
#include "bitmaps/bitmaps.h"
void *_texture_cache_bitmap_get_hardware_format(struct bitmap_data const *bitmap, boolean block, boolean load);
enum { MIRRORS_KEPT = 256, MIRROR_SAMPLES = 256, MIRROR_UNKNOWN = 100000 };
struct mirror_kept { struct shader_environment const *shader; struct bitmap_data const *bump; long offset, picture; int error, slope, change, bright; };
__attribute__((used)) struct mirror_kept port_mirrors_kept[MIRRORS_KEPT];

static struct bitmap_data const *mirror_bitmap(long group, short index)
{
	long n = group == NONE ? 0 : bitmap_group_get(group)->bitmaps.count;
	return n > 0 ? bitmap_group_try_and_get_bitmap(group, (short)((unsigned long)(long)index % (unsigned long)n)) : NULL;
}
/* the first dots of a loaded picture, and how many it has (memory may have forced a smaller one) */
static void const *mirror_dots(struct bitmap_data const *b, long *dots)
{
	unsigned long const *hardware = _texture_cache_bitmap_get_hardware_format(b, FALSE, FALSE);
	if (!hardware) return NULL;
	*dots = 1l << (hardware[3] >> 20 & 15) << (hardware[3] >> 24 & 15);
	return (void const *)(0x80000000ul | hardware[1]);
}
/* the error in hundredths of a step of 255: that of the worst hundredth of the dots, or four times that of the average dot if that is more */
static unsigned char slopes[PIXEL8_MAXIMUM_COLORS];		/* in degrees */
static __attribute__((noinline)) void port_mirror_slopes(void)
{
	static boolean ready; long i;

	if (!ready)
	{
		for (i = 0; i < PIXEL8_MAXIMUM_COLORS; i++)
		{
			pixel32 v = global_vector_palette[i]; float x = (float)(int)(v >> 16 & 255) - 127.5f, y = (float)(int)(v >> 8 & 255) - 127.5f, z = (float)(int)(v & 255) - 127.5f;
			slopes[i] = (unsigned char)(z > 0.f ? (int)(arctangent(square_root(x * x + y * y), z) * 57.29578f + .5f) : 90);
		}
		ready = TRUE;
	}
}
static int port_mirror_error(struct shader_environment const *shader, short permutation)
{
	struct mirror_kept *m = &port_mirrors_kept[((unsigned long)shader >> 4) % MIRRORS_KEPT];
	struct bitmap_data const *b = mirror_bitmap(shader->environment.diffuse.bump_map.index, permutation), *p = mirror_bitmap(shader->environment.reflection.map.index, permutation);
	unsigned short count[91]; long i, k, n, step, sum; float change, bright, c, square, most;

	if (!b || !p) return MIRROR_UNKNOWN;
	if (m->shader == shader && m->bump == b && m->offset == b->pixels_offset && m->picture == p->pixels_offset) return m->error;
	if (b->format != _bitmap_format_p8_bump || (p->format < _bitmap_format_dxt1 && p->format != _bitmap_format_r5g6b5 && p->format != _bitmap_format_x8r8g8b8 && p->format != _bitmap_format_a8r8g8b8) || p->format > _bitmap_format_dxt5)
	{
		m->shader = shader; m->bump = b; m->offset = b->pixels_offset; m->picture = p->pixels_offset; m->slope = -b->format; m->change = -p->format * 100; return m->error = MIRROR_UNKNOWN;
	}
	port_mirror_slopes();
	{
		unsigned long const *from = mirror_dots(b, &n);
		if (!from || (n >>= 2) < 1) return MIRROR_UNKNOWN;
		memset(count, 0, sizeof(count)); step = n > MIRROR_SAMPLES ? n / MIRROR_SAMPLES : 1; sum = 0;
		for (i = k = 0; i < n && k < MIRROR_SAMPLES; i += step, k++) { unsigned long four = from[i + (k * 7) % step]; count[slopes[four & 255]]++; count[slopes[four >> 8 & 255]]++; count[slopes[four >> 16 & 255]]++; count[slopes[four >> 24]]++; sum += 4; }
		for (i = k = 0; i <= 90; i++) k += count[i] * i * i;
		square = (float)k / (float)sum;
		for (i = 90, k = 0; i > 0 && (k += count[i]) * 100 <= sum; i--);		/* 99 of 100 dots are under this */
		most = (float)(i * i) / 75.f; if (most > 5.f) most = 5.f;		/* so far off, it is another place of the picture: no worse further on */
		m->slope = (int)(square_root(square) * 10.f);
	}
	{	/* DXT: every block of 4 x 4 dots names its two outermost colours. Otherwise dots that lie side by side in memory are neighbours in the picture */
		unsigned long const *from = mirror_dots(p, &n); long total = 0, apart = 4, each = p->format == _bitmap_format_dxt1 ? 2 : 4; float side; boolean blocks = p->format >= _bitmap_format_dxt1;
		if (!from) return MIRROR_UNKNOWN;
		for (side = 1.f, i = n; i > 1; i >>= 2) side *= 2.f;
		if (!blocks) { apart = 1; each = p->format == _bitmap_format_r5g6b5 ? 1 : 2; n >>= 1; } else n >>= 4;
		if (n < 1) return MIRROR_UNKNOWN;
		step = n > MIRROR_SAMPLES ? n / MIRROR_SAMPLES : 1;
		for (i = k = 0; i < n && k < MIRROR_SAMPLES; i += step, k++)
		{
			unsigned long const *at = &from[each * (i + (k * 7) % step)]; unsigned long v = at[blocks ? each - 2 : 0], w = v >> 16; long g, r;
			if (!blocks && each == 2) { w = at[1]; g = (long)(v >> 8 & 255) - (long)(w >> 8 & 255); r = (long)(v >> 16 & 255) - (long)(w >> 16 & 255); }
			else { g = ((long)(v >> 5 & 63) - (long)(w >> 5 & 63)) * 4; r = ((long)(v >> 11 & 31) - (long)(w >> 11 & 31)) * 8; }
			if (g < 0) g = -g;
			if (r < 0) r = -r;
			total += g > r ? g : r;
		}
		change = (float)total / (float)k / (float)apart * side / 90.f;		/* steps of 255 per degree */
	}
	bright = 0.f;
	{
		real_rgb_color const *q = &shader->environment.specular.view_perpendicular_color; float a = shader->environment.reflection.view_perpendicular_brightness;
		for (i = 0; i < 2; i++, q = &shader->environment.specular.view_parallel_color, a = shader->environment.reflection.view_parallel_brightness)
		{
			c = a * (q->red > q->green ? (q->red > q->blue ? q->red : q->blue) : (q->green > q->blue ? q->green : q->blue)); if (c > bright) bright = c;
		}
	}
	c = square / 75.f * 4.f; if (most > c) c = most;
	c *= change * bright * 100.f;
	m->error = c > (float)MIRROR_UNKNOWN ? MIRROR_UNKNOWN : (int)c; m->change = (int)(change * 100.f); m->bright = (int)(bright * 100.f);
	m->shader = shader; m->bump = b; m->offset = b->pixels_offset; m->picture = p->pixels_offset;
	return m->error;
}

/* options far_mirrors, plain_mirrors: the same question for every detail level of the bump map, since a wall further away shows a smaller one, and those are much flatter: a
   slope of 7 degrees on average is often 2 in the third level. Two answers: from which level on the quick way will do, and from which on the bumps need not turn the
   direction at all (then it is off by twice the slope). Asked by structure_render.c, which knows how far away the walls are (far_mirrors.h) */
enum { MIRROR_ASK = -1, MIRROR_FULL, MIRROR_QUICK, MIRROR_PLAIN, MIRROR_LEVELS = 10, MIRROR_NEVER = 99 };
int port_mirror_way = MIRROR_ASK;		/* how the reflection that is drawn next is to be drawn */
__attribute__((used)) struct mirror_levels { struct shader_environment const *shader; struct bitmap_data const *bump; long offset, picture; int limits; unsigned char quick, plain, smaller; } port_mirrors_levels[MIRRORS_KEPT];

static __attribute__((noinline)) void port_mirror_look(struct mirror_levels *m, struct bitmap_data const *b, float per_degree)
{
	long dots, level, levels, w, h; unsigned char const *from = mirror_dots(b, &dots); unsigned long format = ((unsigned long const *)_texture_cache_bitmap_get_hardware_format(b, FALSE, FALSE))[3];
	float quick[MIRROR_LEVELS], plain[MIRROR_LEVELS];

	w = 1l << (format >> 20 & 15); h = 1l << (format >> 24 & 15); levels = MIN((long)(format >> 16 & 15), MIRROR_LEVELS);
	for (m->smaller = 0; w << m->smaller < b->width; m->smaller++);
	for (level = 0; level < levels; level++)
	{
		unsigned short count[91]; long n = w * h >> 2, i, k, step, sum = 0; float square, most;
		if (n < 4) { levels = level; break; }		/* too few dots to say anything: as the one before */
		memset(count, 0, sizeof(count)); step = n > MIRROR_SAMPLES ? n / MIRROR_SAMPLES : 1;
		for (i = k = 0; i < n && k < MIRROR_SAMPLES; i += step, k++) { unsigned char const *four = from + 4 * (i + (k * 7) % step); int c; for (c = 0; c < 4; c++) count[slopes[four[c]]]++; sum += 4; }
		for (i = k = 0; i <= 90; i++) k += count[i] * i * i;
		square = (float)k / (float)sum;
		for (i = 90, k = 0; i > 0 && (k += count[i]) * 100 <= sum; i--);
		most = MIN((float)(i * i) / 75.f, 5.f); quick[level] = MAX(most, square / 75.f * 4.f) * per_degree;		/* as in port_mirror_error */
		plain[level] = MAX((float)i * 2.f, square_root(square) * 8.f) * per_degree;
		from += w * h; w = MAX(w >> 1, 1); h = MAX(h >> 1, 1);
	}
	m->quick = m->plain = MIRROR_NEVER;
	for (level = levels - 1; level >= 0 && quick[level] <= (float)port_opt[O_far_mirrors]; level--) m->quick = (unsigned char)level;
	for (level = levels - 1; level >= 0 && plain[level] <= (float)port_opt[O_plain_mirrors]; level--) m->plain = (unsigned char)level;
}
/* how a wall is to be drawn near by, and how once `level` is the largest detail level that is read (counted from the size that the map has on the disc). FALSE: nothing to decide.
   size: dots of the bump map for one unit of the corners' texture coordinates */
boolean port_mirror_ways(struct shader const *any, short permutation, int *near_way, int *far_way, int *level, float *size)
{
	struct shader_environment const *shader; struct mirror_levels *m; struct mirror_kept const *kept; struct bitmap_data const *b, *p; int error, limits = port_opt[O_far_mirrors] << 16 ^ port_opt[O_plain_mirrors];

	if (any->base.type != _shader_type_environment) return FALSE;
	shader = shader_environment_get(any);
	if (shader->environment.reflection.type != _shader_environment_reflection_type_bumped || TEST_FLAG(shader->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) ||
		shader->environment.diffuse.bump_map.index == NONE || shader->environment.reflection.map.index == NONE ||
		!(shader->environment.reflection.view_perpendicular_brightness > 0.f || shader->environment.reflection.view_parallel_brightness > 0.f)) return FALSE;
	error = port_mirror_error(shader, permutation);
	if (error == MIRROR_UNKNOWN) return FALSE;
	kept = &port_mirrors_kept[((unsigned long)shader >> 4) % MIRRORS_KEPT]; m = &port_mirrors_levels[((unsigned long)shader >> 4) % MIRRORS_KEPT];
	b = mirror_bitmap(shader->environment.diffuse.bump_map.index, permutation); p = mirror_bitmap(shader->environment.reflection.map.index, permutation);
	if (m->shader != shader || m->bump != b || m->offset != b->pixels_offset || m->picture != p->pixels_offset || m->limits != limits)
	{
		long dots;
		if (!mirror_dots(b, &dots)) return FALSE;
		port_mirror_look(m, b, (float)kept->change * (float)kept->bright * .01f);
		m->shader = shader; m->bump = b; m->offset = b->pixels_offset; m->picture = p->pixels_offset; m->limits = limits;
	}
	*near_way = m->plain == 0 ? MIRROR_PLAIN : m->quick == 0 || (port_opt[O_flat_mirrors] && (port_opt[O_flat_mirrors] == 1 || error <= port_opt[O_flat_mirrors])) ? MIRROR_QUICK : MIRROR_FULL;
	*far_way = *near_way; *level = 0;
	if (!port_opt[O_far_mirrors]) return TRUE;		/* whole materials only: costs the processor nothing */
	if (*near_way == MIRROR_FULL && m->quick < MIRROR_NEVER && m->quick <= m->plain) { *far_way = MIRROR_QUICK; *level = m->quick; }
	else if (*near_way != MIRROR_PLAIN && m->plain < MIRROR_NEVER) { *far_way = MIRROR_PLAIN; *level = m->plain; }
	*level += m->smaller;
	size[0] = shader->environment.diffuse.runtime_bump_map_scale.i * (float)b->width; size[1] = shader->environment.diffuse.runtime_bump_map_scale.j * (float)b->height;
	return TRUE;
}

/* option light_parts: the steepest dot of a wall's bump map in degrees, 0 without one, 90 if it is not known (yet) or no use. mostly: what 95 of 100 dots stay under. Texture memory is slow to read, so
   the dots of the largest level are looked at a few thousand in a picture; a steep one ends that */
#ifdef LAMP_TEST		/* offline: known at once */
#define LAMP_EACH 60000
#else
#define LAMP_EACH 1024
#endif
__attribute__((noinline)) int port_wall_slope(struct shader const *any, short permutation, boolean mostly)
{
	enum { KEPT = 128, EACH = LAMP_EACH, SAMPLES = 512, STEEP = 24 }; static struct { struct bitmap_data const *bump; long offset; unsigned short at; unsigned char most, usual; } kept[KEPT], *m; static long scene;
	struct shader_environment const *shader; struct bitmap_data const *b; unsigned long const *from; long dots, i, end;

	if (any->base.type != _shader_type_environment) return 90;
	shader = shader_environment_get(any);
	if (shader->environment.diffuse.bump_map.index == NONE) return 0;
	b = mirror_bitmap(shader->environment.diffuse.bump_map.index, permutation);
	if (!b || b->format != _bitmap_format_p8_bump) return 90;
	m = &kept[((unsigned long)b >> 4) % KEPT];
	if (m->bump == b && m->offset == b->pixels_offset && (mostly || m->most >= STEEP || m->at == 0xffff)) return mostly ? m->usual : m->most >= STEEP ? 90 : m->most;
#ifndef LAMP_TEST
	if (scene == render.scene_index) return 90;		/* one look in a picture */
#endif
	port_mirror_slopes();
	if (!(from = mirror_dots(b, &dots)) || (dots >>= 2) < 1) return 90;
	scene = render.scene_index;
	if (m->bump != b || m->offset != b->pixels_offset)
	{
		unsigned short count[91]; long step = dots > SAMPLES ? dots / SAMPLES : 1, sum = 0, k;
		memset(count, 0, sizeof count); m->bump = b; m->offset = b->pixels_offset; m->at = 0; m->most = 0;
		for (i = k = 0; i < dots && k < SAMPLES; i += step, k++) { unsigned long four = from[i + (k * 7) % step]; int c; for (c = 0; c < 4; c++, four >>= 8) { count[slopes[four & 255]]++; sum++; } }
		for (i = 90, k = 0; i > 0 && (k += count[i]) * 20 <= sum; i--);
		m->usual = (unsigned char)i;
		return mostly ? i : 90;
	}
	for (i = m->at * EACH, end = MIN(i + EACH, dots); i < end; i++) { unsigned long four = from[i]; int c; for (c = 0; c < 4; c++, four >>= 8) if (slopes[four & 255] > m->most) m->most = slopes[four & 255]; }
	m->at = end == dots ? 0xffff : m->at + 1;
	return m->most >= STEEP || m->at != 0xffff ? 90 : m->most;
}
