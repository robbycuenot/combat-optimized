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
static int port_mirror_error(struct shader_environment const *shader, short permutation)
{
	static unsigned char slopes[PIXEL8_MAXIMUM_COLORS]; static boolean ready;
	struct mirror_kept *m = &port_mirrors_kept[((unsigned long)shader >> 4) % MIRRORS_KEPT];
	struct bitmap_data const *b = mirror_bitmap(shader->environment.diffuse.bump_map.index, permutation), *p = mirror_bitmap(shader->environment.reflection.map.index, permutation);
	unsigned short count[91]; long i, k, n, step, sum; float change, bright, c, square, most;

	if (!b || !p) return MIRROR_UNKNOWN;
	if (m->shader == shader && m->bump == b && m->offset == b->pixels_offset && m->picture == p->pixels_offset) return m->error;
	if (b->format != _bitmap_format_p8_bump || (p->format < _bitmap_format_dxt1 && p->format != _bitmap_format_r5g6b5 && p->format != _bitmap_format_x8r8g8b8 && p->format != _bitmap_format_a8r8g8b8) || p->format > _bitmap_format_dxt5)
	{
		m->shader = shader; m->bump = b; m->offset = b->pixels_offset; m->picture = p->pixels_offset; m->slope = -b->format; m->change = -p->format * 100; return m->error = MIRROR_UNKNOWN;
	}
	if (!ready)
	{
		for (i = 0; i < PIXEL8_MAXIMUM_COLORS; i++)
		{
			pixel32 v = global_vector_palette[i]; float x = (float)(int)(v >> 16 & 255) - 127.5f, y = (float)(int)(v >> 8 & 255) - 127.5f, z = (float)(int)(v & 255) - 127.5f;
			slopes[i] = (unsigned char)(z > 0.f ? (int)(arctangent(square_root(x * x + y * y), z) * 57.29578f + .5f) : 90);
		}
		ready = TRUE;
	}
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
