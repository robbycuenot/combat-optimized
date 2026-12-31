/* What a falling body can touch, four at a time.
 *
 * A body that goes limp moves each of its bones up to ten times in a step, and every one of these small moves is tested against all
 * the balls, rods and plates of the ground around the whole body: some hundreds, spread over 44 KB. Here the numbers that decide
 * whether a move can touch one at all lie side by side, four to a register. They are combined in the same order as in the functions
 * for a single one, so the answer has the same last bit; what remains goes through these functions as before, in the old order. */

#include <xmmintrin.h>

struct limp_packs
{
	__m128 ball[64][4];			/* centre, radius squared */
	__m128 rod[64][8];			/* height vector, base, width squared, height squared */
	__m128 plate[64][5];			/* plane, thickness */
	struct collision_feature_list const *of;	/* the list these were made from */
};

_Static_assert(sizeof(struct limp_packs) <= PORT_LIMP_PACKS_SIZE, "room on the stack");

static struct limp_packs *limp_packs_at;

__declspec(noinline) void port_limp_packs_use(void *packs)
{
	limp_packs_at = packs;
	if (packs) limp_packs_at->of = NULL;
}

__declspec(noinline) void port_limp_packs_make(struct collision_feature_list const *features)
{
	struct limp_packs *p = limp_packs_at;
	int i;

	if (!p) return;
	for (i = 0; i < features->count[_collision_feature_sphere]; i++)
	{
		struct collision_sphere const *s = &features->spheres[i];
		float *to = (float *)p->ball[i >> 2] + (i & 3);

		to[0] = s->center.x, to[4] = s->center.y, to[8] = s->center.z, to[12] = s->radius * s->radius;
	}
	for (i = 0; i < features->count[_collision_feature_cylinder]; i++)
	{
		struct collision_cylinder const *c = &features->cylinders[i];
		float *to = (float *)p->rod[i >> 2] + (i & 3);

		to[0] = c->height.i, to[4] = c->height.j, to[8] = c->height.k, to[12] = c->base.x, to[16] = c->base.y, to[20] = c->base.z;
		to[24] = c->width * c->width, to[28] = magnitude_squared3d(&c->height);
	}
	for (i = 0; i < features->count[_collision_feature_prism]; i++)
	{
		struct collision_prism const *q = &features->prisms[i];
		float *to = (float *)p->plate[i >> 2] + (i & 3);

		to[0] = q->plane.n.i, to[4] = q->plane.n.j, to[8] = q->plane.n.k, to[12] = q->plane.d, to[16] = q->height;
	}
	p->of = features;
}

#define LIMP_DOT(ax, ay, az, bx, by, bz) _mm_add_ps(_mm_add_ps(_mm_mul_ps(ax, bx), _mm_mul_ps(ay, by)), _mm_mul_ps(az, bz))

struct limp_move
{
	__m128 x, y, z, i, j, k, squared;
};

/* a comparison of four, a bit for each. Written out: without the later registers the compiler takes the four apart */
#define LIMP_BITS(name, op) \
	static __forceinline int limp_##name(__m128 a, __m128 b) { int bits; __asm__(op " %2, %1\n\tmovmskps %1, %0" : "=r"(bits), "+x"(a) : "x"(b)); return bits; }
LIMP_BITS(less, "cmpltps") LIMP_BITS(not_more, "cmpleps") LIMP_BITS(not_less, "cmpnltps") LIMP_BITS(other, "cmpneqps")

/* each of these: a bit for every one of the four that may be touched. "Not less" also holds for what is no number, which stays in, as it does in the
functions for a single one */
static __forceinline int limp_balls(__m128 const *b, struct limp_move const *m)
{
	__m128 const none = _mm_setzero_ps();
	__m128 const x = _mm_sub_ps(b[0], m->x), y = _mm_sub_ps(b[1], m->y), z = _mm_sub_ps(b[2], m->z);
	__m128 const distance = _mm_sub_ps(LIMP_DOT(x, y, z, x, y, z), b[3]);
	__m128 const along = LIMP_DOT(x, y, z, m->i, m->j, m->k);

	return limp_not_more(distance, none) | limp_less(none, along) & limp_not_more(_mm_mul_ps(m->squared, distance), _mm_mul_ps(along, along));
}

static __forceinline int limp_rods(__m128 const *r, struct limp_move const *m)
{
	__m128 const none = _mm_setzero_ps();
	__m128 const height_vector = LIMP_DOT(r[0], r[1], r[2], m->i, m->j, m->k);
	__m128 const x = _mm_sub_ps(m->x, r[3]), y = _mm_sub_ps(m->y, r[4]), z = _mm_sub_ps(m->z, r[5]);
	__m128 const vector_w = LIMP_DOT(m->i, m->j, m->k, x, y, z), height_w = LIMP_DOT(r[0], r[1], r[2], x, y, z);
	__m128 const a = _mm_sub_ps(_mm_mul_ps(r[7], m->squared), _mm_mul_ps(height_vector, height_vector));
	__m128 const b = _mm_sub_ps(_mm_mul_ps(height_w, height_vector), _mm_mul_ps(r[7], vector_w));
	__m128 const c = _mm_sub_ps(_mm_mul_ps(_mm_sub_ps(LIMP_DOT(x, y, z, x, y, z), r[6]), r[7]), _mm_mul_ps(height_w, height_w));
	__m128 root = _mm_sub_ps(_mm_mul_ps(b, b), _mm_mul_ps(a, c)), over;
	int const may = limp_not_less(root, none) & limp_other(a, none);

	if (!may) return 0;
	root = _mm_sqrt_ps(root), over = _mm_div_ps(_mm_set1_ps(1.0f), a);

	return may & limp_not_less(_mm_set1_ps(1.0f), _mm_mul_ps(_mm_sub_ps(b, root), over)) & limp_not_less(_mm_mul_ps(_mm_add_ps(b, root), over), none);
}

/* out: leaving the plate on the side it is on. The rest is divided as for a single one, and is out if it enters only behind the end of the move: through the
near face going up, through the far one going down */
static __forceinline int limp_plates(__m128 const *p, struct limp_move const *m)
{
	__m128 const none = _mm_setzero_ps();
	__m128 const d = _mm_sub_ps(LIMP_DOT(m->x, m->y, m->z, p[0], p[1], p[2]), p[3]);
	__m128 const vn = LIMP_DOT(m->i, m->j, m->k, p[0], p[1], p[2]);
	int const up = limp_less(none, vn), down = limp_less(vn, none), may = 15 & ~(up & limp_less(p[4], d) | down & limp_less(d, none));
	__m128 part;

	if (!may) return 0;
	part = _mm_sub_ps(none, _mm_div_ps(_mm_set1_ps(1.0f), vn));

	return may & ~(up & limp_less(_mm_set1_ps(1.0f), _mm_mul_ps(part, d)) | down & limp_less(_mm_set1_ps(1.0f), _mm_mul_ps(part, _mm_sub_ps(d, p[4]))));
}

#define LIMP_CLOSEST(list, test) \
	while (may) \
	{ \
		int const n = i + __builtin_ctz(may); \
		real t; real_plane3d plane; \
		may &= may - 1; \
		if (test(&features->list[n], point, vector, &t, &plane) && closest > t && dot_product3d(vector, &plane.n) < -_real_epsilon) \
			closest = t, collision->plane = plane, hit = (struct collision_feature const *)&features->list[n]; \
	}

__declspec(noinline) static boolean limp_packs_test(struct limp_packs const *p, struct collision_feature_list const *features, real_point3d const *point,
	real_vector3d const *vector, struct collision_plane *collision)
{
	struct collision_feature const *hit = NULL;
	real closest = REAL_MAX;
	struct limp_move m;
	int i, may;

	m.x = _mm_set1_ps(point->x), m.y = _mm_set1_ps(point->y), m.z = _mm_set1_ps(point->z);
	m.i = _mm_set1_ps(vector->i), m.j = _mm_set1_ps(vector->j), m.k = _mm_set1_ps(vector->k);
	m.squared = _mm_set1_ps(magnitude_squared3d(vector));
	for (i = 0; i < features->count[_collision_feature_sphere]; i += 4)
	{
		may = limp_balls(p->ball[i >> 2], &m) & (i + 4 <= features->count[_collision_feature_sphere] ? 15 : (1 << (features->count[_collision_feature_sphere] & 3)) - 1);
		LIMP_CLOSEST(spheres, collision_sphere_test_vector)
	}
	for (i = 0; i < features->count[_collision_feature_cylinder]; i += 4)
	{
		may = limp_rods(p->rod[i >> 2], &m) & (i + 4 <= features->count[_collision_feature_cylinder] ? 15 : (1 << (features->count[_collision_feature_cylinder] & 3)) - 1);
		LIMP_CLOSEST(cylinders, collision_cylinder_test_vector)
	}
	for (i = 0; i < features->count[_collision_feature_prism]; i += 4)
	{
		may = limp_plates(p->plate[i >> 2], &m) & (i + 4 <= features->count[_collision_feature_prism] ? 15 : (1 << (features->count[_collision_feature_prism] & 3)) - 1);
		LIMP_CLOSEST(prisms, collision_prism_test_vector)
	}

	if (!hit)
	{
		collision->t = 1.0f;
		collision->point.x = point->x + vector->i;
		collision->point.y = point->y + vector->j;
		collision->point.z = point->z + vector->k;
		return FALSE;
	}

	collision->t = closest;
	point_from_line3d(point, vector, closest, &collision->point);
	collision->object_index = hit->object_index;
	collision->surface_index = hit->surface_index;
	collision->flags = hit->flags;
	collision->breakable_surface_index = hit->breakable_surface_index;
	collision->material_index = hit->material_index;

	return TRUE;
}

/* collision_move_point comes through here */
__declspec(noinline) boolean port_features_test_vector(struct collision_feature_list const *features, real_point3d const *point, real_vector3d const *vector,
	struct collision_plane *collision)
{
	struct limp_packs const *p = limp_packs_at;

	return p && p->of == features ? limp_packs_test(p, features, point, vector, collision) : collision_features_test_vector(features, point, vector, collision);
}
