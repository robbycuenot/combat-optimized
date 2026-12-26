/* the objects of a cluster that a line or a sphere can touch at all. A step asks for about 3700 objects and 60 of them are near enough; for each of the others the game read three to four lines of
   memory, one after the other (flags and marker, bounding sphere, next sibling). Here the list is followed first, all bounding spheres are fetched ahead, then four at a time are tested with the very sums
   of fast_vector_intersects_sphere and point_in_sphere (all in single precision, as the compiler does those). Objects that pass go through everything as before; objects that fail are not
   touched, not even marked: the mark only keeps an object from being tested twice, and testing a far one twice changes nothing.
   Objects in a cluster's list have no parent, so no next sibling either (objects.c sets one only for objects with a parent, and removes it on the way out). */
#include <xmmintrin.h>
#include "reference_lists.h"
extern struct cluster_partition collideable_object_cluster_partition;
enum { PORT_NEAR_BATCH = 32 };
/* for the check only: mark as the original did (and look whether any of them has a sibling) */
#ifdef PHYS3_MARK
#define PORT_NEAR_MARK_ALL(l, n) { int q; for (q = 0; q < n; q++) { struct object_datum *o = object_get(l.index[q]); if (o->object.next_object_index != NONE || o->object.parent_object_index != NONE) __builtin_trap(); if (o->object.magic_number != global_object_marker) o->object.magic_number = global_object_marker, l.seen[q] = 0; else l.seen[q] = 1; } }
#define PORT_NEAR_MARK(l, j) (!l.seen[j])
#else
#define PORT_NEAR_MARK_ALL(l, n) ((void)0)
#define PORT_NEAR_MARK(l, j) object_mark(l.index[j])
#endif
struct port_near_list { long index[PORT_NEAR_BATCH + 4]; float const *sphere[PORT_NEAR_BATCH + 4]; long next;
#ifdef PHYS3_MARK
	char seen[PORT_NEAR_BATCH];
#endif
};
/* the next up to 32 objects of the list; the spheres are on their way when this returns. How many */
static __forceinline int port_near_gather(struct port_near_list *l)
{
	struct data_reference const *references = (struct data_reference const *)collideable_object_cluster_partition.data_reference_data->data;
	struct object_header_datum const *headers = (struct object_header_datum const *)object_header_data->data; long next = l->next; int n = 0, i;

	while (next != NONE && n < PORT_NEAR_BATCH)
	{
		struct data_reference const *r = &references[DATUM_INDEX_TO_ABSOLUTE_INDEX(next)]; long index = r->datum_index;

		next = r->next_reference_index;
		_mm_prefetch((char const *)&headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(index)].datum, _MM_HINT_T0);
		l->index[n++] = index;
	}
	for (i = 0; i < n; i++)
	{
		float const *sphere = &headers[DATUM_INDEX_TO_ABSOLUTE_INDEX(l->index[i])].datum->object.bounding_sphere_center.x;

		_mm_prefetch((char const *)sphere, _MM_HINT_T0); _mm_prefetch((char const *)sphere + 15, _MM_HINT_T0);
		l->sphere[i] = sphere;
	}
	l->next = next;
	return n;
}
static __forceinline void port_near_four(float const *const *s, __m128 *x, __m128 *y, __m128 *z, __m128 *r)
{
	__m128 a = _mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)s[0]), (__m64 const *)s[1]), b = _mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)s[2]), (__m64 const *)s[3]);
	__m128 c = _mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)(s[0] + 2)), (__m64 const *)(s[1] + 2)), d = _mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)(s[2] + 2)), (__m64 const *)(s[3] + 2));
	*x = _mm_shuffle_ps(a, b, 0x88); *y = _mm_shuffle_ps(a, b, 0xdd); *z = _mm_shuffle_ps(c, d, 0x88); *r = _mm_shuffle_ps(c, d, 0xdd);
}
/* fast_vector_intersects_sphere(point, vector, center, radius) for four: a bit for each that it is true for */
static __forceinline int port_near_line(float const *const *s, real_point3d const *point, real_vector3d const *vector)
{
	__m128 x, y, z, r, c, b, a, disc, na, hit, zero = _mm_setzero_ps(), i = _mm_set1_ps(vector->i), j = _mm_set1_ps(vector->j), k = _mm_set1_ps(vector->k); int m;

	port_near_four(s, &x, &y, &z, &r);
	x = _mm_sub_ps(_mm_set1_ps(point->x), x); y = _mm_sub_ps(_mm_set1_ps(point->y), y); z = _mm_sub_ps(_mm_set1_ps(point->z), z);
	c = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r));
	b = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x, i), _mm_mul_ps(y, j)), _mm_mul_ps(z, k));
	hit = _mm_cmplt_ps(c, zero); x = _mm_cmpnge_ps(b, zero);
	m = _mm_movemask_ps(_mm_or_ps(hit, x)); if (!m) return 0;
	a = _mm_add_ps(_mm_add_ps(_mm_mul_ps(i, i), _mm_mul_ps(j, j)), _mm_mul_ps(k, k));
	disc = _mm_sub_ps(_mm_mul_ps(b, b), _mm_mul_ps(a, c));
	na = _mm_sub_ps(_mm_sub_ps(zero, a), b);
	x = _mm_and_ps(_mm_and_ps(x, _mm_cmpnle_ps(disc, zero)), _mm_or_ps(_mm_cmplt_ps(na, zero), _mm_cmplt_ps(_mm_mul_ps(na, na), disc)));
	return _mm_movemask_ps(_mm_or_ps(hit, x));
}
/* point_in_sphere(center, object's center, object's radius + radius) for four */
static __forceinline int port_near_sphere(float const *const *s, real_point3d const *center, real radius)
{
	__m128 x, y, z, r;

	port_near_four(s, &x, &y, &z, &r);
	x = _mm_sub_ps(x, _mm_set1_ps(center->x)); y = _mm_sub_ps(y, _mm_set1_ps(center->y)); z = _mm_sub_ps(z, _mm_set1_ps(center->z)); r = _mm_add_ps(r, _mm_set1_ps(radius));
	return _mm_movemask_ps(_mm_cmple_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)), _mm_mul_ps(z, z)), _mm_mul_ps(r, r)));
}
