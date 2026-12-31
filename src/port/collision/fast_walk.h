/* the two walks down a collision tree (a line, a sphere) without calls of themselves, with one branch per node instead of five, and a third of the instructions.
   Everything is computed by the same sums in the same order and precision as before (single, as the compiler did them), only for the plane's distance and direction, or for both ends of the
   line, at the same time. What was a call of itself is an entry on a small stack; the order of the visits is the same. */
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0
#endif
#define FAST_WALK (PORT_OFFCHECK || port_opt[O_fast_tree_walk])
#ifndef FAST_WALK_FETCH
#define FAST_WALK_FETCH 1
#endif
#ifndef FAST_WALK_TABLE
#define FAST_WALK_TABLE 1
#endif
/* the level's tree in a form of its own, made once per level: a node and its plane together (24 bytes instead of 12 + 16 in two places), a parent directly followed by the child with the larger part
   of the tree. No addresses in it: it could be kept on the hard disk. child: where the node is, in units of 8 bytes; or PORT_TREE_LEAF + leaf, + PORT_TREE_TWO_SIDED if its flag says so; or PORT_TREE_SOLID. The top 8 bits of the two hold the
   number of the plane (low half in the first). Only when there is room (480 lines); otherwise the level's own nodes and planes are walked */
/* can all surfaces' "is the point inside" tests be trusted for points well outside (see surface_spheres.h)? Only then may a box around the corners be used instead */
static int port_collision_regular_list(struct collision_bsp const *bsp, long child, long plane)
{
	struct port_surface s;

	while (!(child & LONG_MIN))
	{
		struct bsp2d_node const *n = COL_NODE2D(&bsp->bsp2d.nodes, child);

		if (!port_collision_regular_list(bsp, COL_NODE2D_CHILD(n, 0), plane)) return 0;
		child = COL_NODE2D_CHILD(n, 1);
	}
	return (port_surface_new(bsp, child & LONG_MAX, plane, &s) & 16383) != 0;
}
int port_collision_regular(struct collision_bsp const *bsp)
{
	long i;

	for (i = 0; i < bsp->bsp2d_references.count; i++)
	{
		struct bsp2d_reference const *r = COL_REF(&bsp->bsp2d_references, i);

		if (COL_REF_ROOT(r) == NONE || !port_collision_regular_list(bsp, COL_REF_ROOT(r), COL_REF_PLANE(r))) return 0;
	}
	return 1;
}
enum { PORT_TREE_LEAF = 0x800000, PORT_TREE_TWO_SIDED = 0x400000, PORT_TREE_SOLID = 0xffffff, PORT_TREE_CHILD = 0xffffff };
struct port_tree_node { float i, j, k, d; unsigned long child[2]; };
static struct port_tree_node *port_tree; static unsigned long port_tree_level, port_tree_room; static int port_tree_ready;
/* behind the tree: the sphere around each surface of the level (surface_spheres.h keeps 1024 of them, and had to work out about 90 anew in every step, from nine lines of memory each) */
static struct port_surface *port_tree_surfaces;
#define PORT_TREE_PLANE(n) ((n)->child[0] >> 24 | (n)->child[1] >> 24 << 8)
#if PORT_OFFCHECK
static struct port_tree_node port_tree_check[42300 + 15000] __attribute__((aligned(32)));
#else
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
__declspec(dllimport) void __stdcall MmFreeContiguousMemory(void *);
#endif
/* the surfaces of one plane's list. A surface that is in several lists only counts if every list can trust it */
static int port_tree_surface_list(struct collision_bsp const *bsp, long child, long plane)
{
	struct port_surface s, *t;

	while (!(child & LONG_MIN))
	{
		struct bsp2d_node const *n = COL_NODE2D(&bsp->bsp2d.nodes, child);

		if (!port_tree_surface_list(bsp, COL_NODE2D_CHILD(n, 0), plane)) return 0;
		child = COL_NODE2D_CHILD(n, 1);
	}
	child &= LONG_MAX; if (child >= bsp->surfaces.count) return child == LONG_MAX;
	t = &port_tree_surfaces[child]; port_surface_new(bsp, child, plane, &s); s.tag &= 16383;
	if (t->tag == ~0ul) *t = s; else if (!s.tag) t->tag = 0;
	return 1;
}
static __attribute__((noinline)) void port_tree_make(struct collision_bsp const *bsp, unsigned long level)
{
	void const *nodes = bsp->bsp3d.nodes.address; real_plane3d const *planes = (real_plane3d const *)bsp->bsp3d.planes.address; long count = bsp->bsp3d.nodes.count, used = 0, i, k;
	struct { long node; unsigned long *from; } later[MAXIMUM_BSP3D_DEPTH * 2]; int waiting = 0; unsigned long size = count * sizeof(struct port_tree_node) + count / 8 + 1, spheres = size + 31 & ~31ul; unsigned long *below;

	port_tree_level = level; port_tree_ready = 0;
	if (count <= 0 || count > MAXIMUM_NODES_PER_BSP3D || bsp->bsp3d.planes.count > 65536 || bsp->leaves.count > 65536) return;
#if PORT_OFFCHECK
	size = spheres + bsp->surfaces.count * sizeof(struct port_surface);
	if (count > 42000 || size > sizeof port_tree_check) return;
	port_tree = port_tree_check; port_tree_room = sizeof port_tree_check;
#else
	if (PORT_OUT_H > 540) return;
	size = spheres + bsp->surfaces.count * sizeof(struct port_surface);
	if (size > port_tree_room)
	{
		if (port_tree) MmFreeContiguousMemory(port_tree);
		port_tree_room = 0; port_tree = MmAllocateContiguousMemoryEx(size, 0, 0x3ffb000, 0x1000, 4);
		if (!port_tree) return;
		port_tree_room = size;
	}
#endif
	/* how much is below each node: for this the first words of the new table are used. A child always comes after its parent in the level's own list; if not (never seen), no table */
	below = (unsigned long *)port_tree;
	for (i = count - 1; i >= 0; i--)
	{
		unsigned long n = 1;

		if ((unsigned long)COL_NODE_PLANE(COL_NODE_AT(nodes, i)) >= (unsigned long)bsp->bsp3d.planes.count) return;
		for (k = 0; k < 2; k++)
		{
			long c = COL_NODE_CHILD(COL_NODE_AT(nodes, i), k);

			if (c >= 0) { if (c <= i || c >= count) return; n += below[c]; }
			else if (c != NONE && (c & LONG_MAX) >= bsp->leaves.count) return;
		}
		below[i] = n;
	}
	/* the order needs `below` while the nodes are written over it: so first note in a bit for each node which child goes first */
	{
		unsigned char *first = (unsigned char *)(port_tree + count); long node = 0; unsigned long *from = 0;

		for (i = 0; i < count; i++)
		{
			long a = COL_NODE_CHILD(COL_NODE_AT(nodes, i), 0), b = COL_NODE_CHILD(COL_NODE_AT(nodes, i), 1); int second = (b >= 0 ? below[b] : 0) > (a >= 0 ? below[a] : 0);

			if (!(i & 7)) first[i >> 3] = 0;
			first[i >> 3] |= second << (i & 7);
		}
		for (;;)
		{
			struct port_tree_node *t = &port_tree[used]; struct bsp3d_node const *n = COL_NODE_AT(nodes, node); real_plane3d const *p = &planes[COL_NODE_PLANE(n)]; int f = first[node >> 3] >> (node & 7) & 1;

			if (used >= count) return;		/* a node with two parents: no table */
			if (from) *from |= used * 3;
			used++;
			t->i = p->n.i; t->j = p->n.j; t->k = p->n.k; t->d = p->d;
			t->child[0] = (unsigned long)(COL_NODE_PLANE(n) & 255) << 24; t->child[1] = (unsigned long)(COL_NODE_PLANE(n) >> 8) << 24;
			for (k = 0; k < 2; k++) if (COL_NODE_CHILD(n, k) < 0) t->child[k] |= COL_NODE_CHILD(n, k) == NONE ? PORT_TREE_SOLID : PORT_TREE_LEAF | (COL_NODE_CHILD(n, k) & LONG_MAX) | (TEST_FLAG(COL_LEAF_FLAGS(COL_LEAF(&bsp->leaves, COL_NODE_CHILD(n, k) & LONG_MAX)), _collision_leaf_contains_two_sided_bit) ? PORT_TREE_TWO_SIDED : 0);
			if (COL_NODE_CHILD(n, !f) >= 0) { if (waiting == NUMBEROF(later)) return; later[waiting].node = COL_NODE_CHILD(n, !f); later[waiting++].from = &t->child[!f]; }
			if (COL_NODE_CHILD(n, f) >= 0) { from = &t->child[f]; node = COL_NODE_CHILD(n, f); }
			else if (waiting) { node = later[--waiting].node; from = later[waiting].from; }
			else break;
		}
	}
	port_tree_surfaces = (struct port_surface *)((char *)port_tree + spheres);
	for (i = 0; i < bsp->surfaces.count; i++) port_tree_surfaces[i].tag = ~0ul;
	for (i = 0; i < bsp->bsp2d_references.count; i++)
	{
		struct bsp2d_reference const *r = COL_REF(&bsp->bsp2d_references, i);

		if (!port_tree_surface_list(bsp, COL_REF_ROOT(r), COL_REF_PLANE(r))) return;
	}
	for (i = 0; i < bsp->surfaces.count; i++) if (port_tree_surfaces[i].tag == ~0ul) port_tree_surfaces[i].tag = 0;		/* in no list: the full test */
	port_tree_ready = 1;
}
/* is there a table for this level? */
static __forceinline int port_tree_use(struct collision_bsp const *bsp)
{
	unsigned long level = port_surface_level(bsp);

	if (level != port_tree_level) port_tree_make(bsp, level);
	return port_tree_ready;
}
static unsigned long port_tree_times;		/* counts levels left: for kept_ground_tree.h */
void port_tree_forget(void) { port_tree_times++; port_tree_level = 0; port_tree_ready = 0; }
void port_tree_make_level(void) { port_tree_forget(); if (global_collision_bsp) port_tree_use(global_collision_bsp); }
/* port_start_new (start_node.h) in the table */
static __attribute__((noinline)) long port_tree_start_new(struct port_start *s, float size)
{
	float x = s->x * size, y = s->y * size, z = s->z * size, reach = 1.5f * size + .02f; unsigned long child = 0;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d = n->i * x + n->j * y + n->k * z - n->d;

		if (d > reach) child = n->child[1] & PORT_TREE_CHILD; else if (d < -reach) child = n->child[0] & PORT_TREE_CHILD; else break;
	}
	return s->node = child;
}
static __forceinline long port_tree_start(float x, float y, float z, float reach)
{
	static float const size[3] = { 1.f, 4.f, 16.f }, per[3] = { 1.f, .25f, .0625f }; int level = reach <= .6f ? 0 : reach <= 2.4f ? 1 : 2, i, j, k; struct port_start *s; unsigned long id = port_tree_level ^ 0x7ab1e;

	if (!(reach <= 9.6f)) return 0;
	i = _mm_cvtss_si32(_mm_set_ss(x * per[level])); j = _mm_cvtss_si32(_mm_set_ss(y * per[level])); k = _mm_cvtss_si32(_mm_set_ss(z * per[level]));
	if ((unsigned)(i + 32000) > 64000u || (unsigned)(j + 32000) > 64000u || (unsigned)(k + 32000) > 64000u) return 0;
	s = &port_starts[(i * 73 + j * 151 + k * 283 + level * 97) & 1023];
	if (s->x == i && s->y == j && s->z == k && s->level == level && s->level_id == id) return s->node;
	s->x = i; s->y = j; s->z = k; s->level = level; s->level_id = id;
	return port_tree_start_new(s, size[level]);
}
/* bsp3d_test_point from the root of the level's tree */
long port_tree_point(real_point3d const *point)
{
	unsigned long child = POINT_STARTS(2) ? port_tree_start(point->x, point->y, point->z, 0.f) : 0; float const x = point->x, y = point->y, z = point->z;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8);

		_mm_prefetch((char const *)n + 32, _MM_HINT_T0);
		child = n->child[n->i * x + n->j * y + n->k * z - n->d >= 0.f] & PORT_TREE_CHILD;
	}
	return child == PORT_TREE_SOLID ? NONE : (long)(child & 0xffff);
}
/* a plane whose number does not fit: only the leaf, nothing is noted */
static __attribute__((noinline)) long port_tree_point_far(real_point3d const *point, float sizes[3], long noted[2])
{
	sizes[0] = sizes[1] = sizes[2] = 0.f; noted[0] = noted[1] = -1;
	return port_tree_point(point);
}
/* see point_starts.h */
long port_tree_point_near(real_point3d const *point, float sizes[3], long noted[2])
{
	float const x = point->x, y = point->y, z = point->z; float nearest = 60.f, second = 60.f, third = 60.f, skipped; long plane0 = -1, plane1 = -1; unsigned long child = port_tree_start(x, y, z, 0.f);

	if (child)
	{	/* from the middle of the cube to the planes above it: more than 1.5 (port_tree_start_new) */
		float dx = x - _mm_cvtss_si32(_mm_set_ss(x)), dy = y - _mm_cvtss_si32(_mm_set_ss(y)), dz = z - _mm_cvtss_si32(_mm_set_ss(z));
		skipped = 1.5f - __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
	}
	else skipped = 60.f;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d, size; int front;

		_mm_prefetch((char const *)n + 32, _MM_HINT_T0);
		d = n->i * x + n->j * y + n->k * z - n->d; size = __builtin_fabsf(d); front = d >= 0.f;
		child = n->child[front] & PORT_TREE_CHILD;
		if (size < third)
		{
			long plane = n->child[0] >> 24 | n->child[1] >> 24 << 8;

			if (plane > 0x7fff) return port_tree_point_far(point, sizes, noted);
			plane |= (long)front << 15;
			if (size < nearest) { third = second; second = nearest; plane1 = plane0; nearest = size; plane0 = plane; }
			else if (size < second) { third = second; second = size; plane1 = plane; }
			else third = size;
		}
	}
	sizes[0] = nearest < skipped ? nearest : skipped; sizes[1] = second; sizes[2] = third < skipped ? third : skipped;
	noted[0] = plane0; noted[1] = plane1 < 0 ? plane0 : plane1;
	return child == PORT_TREE_SOLID ? NONE : (long)(child & 0xffff);
}
int port_tree_there(void) { return FAST_WALK && FAST_WALK_TABLE && port_tree_use(global_collision_bsp); }
static __forceinline void port_tree_fetch(struct port_tree_node const *n)
{
#if FAST_WALK_FETCH & 1
	_mm_prefetch((char const *)n + 32, _MM_HINT_T0);
#endif
#if FAST_WALK_FETCH & 2
	if (!(n->child[0] & PORT_TREE_LEAF)) _mm_prefetch((char const *)port_tree + (n->child[0] & PORT_TREE_CHILD) * 8, _MM_HINT_T0);
	if (!(n->child[1] & PORT_TREE_LEAF)) _mm_prefetch((char const *)port_tree + (n->child[1] & PORT_TREE_CHILD) * 8, _MM_HINT_T0);
#endif
#if FAST_WALK_FETCH & 4
	_mm_prefetch((char const *)port_tree + (n->child[0] & 0x7fffff) * 8, _MM_HINT_T0);
	_mm_prefetch((char const *)port_tree + (n->child[1] & 0x7fffff) * 8, _MM_HINT_T0);
#endif
}
/* the signs of four sums at once (as an instruction of its own: the compiler takes it apart otherwise) */
static __forceinline int port_walk_front(__m128 both)
{
	int front; __m128 zero = _mm_setzero_ps();

	__asm__("cmpleps %2, %1\n\tmovmskps %1, %0" : "=r"(front), "+x"(zero) : "x"(both));
	return front;
}
#ifndef PORT_WALK_COUNT
#define PORT_WALK_COUNT		/* for a test */
#endif
struct port_walk_later { long child; long plane; float t, end; };

static boolean port_walk_leaf(struct test_vector_data *data, long leaf_index, byte contents, real t0);

static __forceinline __m128 port_walk_two(float a, float b) { return _mm_unpacklo_ps(_mm_set_ss(a), _mm_set_ss(b)); }

/* in both walks `table` is the form of the tree: 0 as on the disc, 1 the table above, 2 half the room (packed_bsp_nodes.h). In 1 and 2 the places of children, leaves and solid are coded in the same way */
#define COL_WALK_PLANE (table ? (long)((unsigned short const *)node)[3] : *(long const *)node)
#define COL_WALK_CHILD(k) (table == 2 ? *(unsigned long const *)((char const *)node + (k) * 3) : children[k])
static __forceinline unsigned long port_walk_code(struct collision_bsp const *bsp, long start)
{
	return start >= 0 ? start : start == NONE ? PORT_TREE_SOLID : PORT_TREE_LEAF | (start & 0xffff) | (COL_LEAF_FLAGS(COL_LEAF(&bsp->leaves, start & LONG_MAX)) & 1 ? PORT_TREE_TWO_SIDED : 0);
}
static __forceinline boolean port_walk_line(struct test_vector_data *data, unsigned long child, real t0, real t1, int const table)
{
	struct port_walk_later later[MAXIMUM_BSP3D_DEPTH * 2], *top = later;
	char const *nodes = (char const *)data->bsp->bsp3d.nodes.address; real_plane3d const *planes = (real_plane3d const *)data->bsp->bsp3d.planes.address; char const *tree = (char const *)port_tree;
	__m128 const x = port_walk_two(data->point->x, data->vector->i), y = port_walk_two(data->point->y, data->vector->j), z = port_walk_two(data->point->z, data->vector->k); __m128 ends = port_walk_two(t0, t1);

	for (;;)
	{
		while (table ? !(child & PORT_TREE_LEAF) : (long)child >= 0)
		{
			struct bsp3d_node const *node; struct port_tree_node const *own; float const *p; unsigned long const *children; __m128 i, j, k; int front;
			PORT_WALK_COUNT

			if (table == 1) { own = (struct port_tree_node const *)(tree + child * 8); p = &own->i; children = own->child; port_tree_fetch(own); }
			else { node = (struct bsp3d_node const *)(nodes + child * (table ? 8 : 12)); p = &planes[COL_WALK_PLANE].n.i; children = (unsigned long const *)node + 1; }
			/* low: distance of the start, high: the vector's part along the normal */
			i = _mm_load_ss(p); j = _mm_load_ss(p + 1); k = _mm_load_ss(p + 2);
			i = _mm_mul_ps(_mm_shuffle_ps(i, i, 0), x); j = _mm_mul_ps(_mm_shuffle_ps(j, j, 0), y); k = _mm_mul_ps(_mm_shuffle_ps(k, k, 0), z);
			i = _mm_sub_ps(_mm_add_ps(_mm_add_ps(i, j), k), _mm_load_ss(p + 3));
			front = port_walk_front(_mm_add_ps(_mm_shuffle_ps(i, i, 0), _mm_mul_ps(_mm_shuffle_ps(i, i, 0x55), ends)));		/* bit 0: the start is in front, bit 1: the end is */
			if ((front + 1) & 2)
			{
				float distance = _mm_cvtss_f32(i), direction = _mm_cvtss_f32(_mm_shuffle_ps(i, i, 0x55)), t = -distance / direction; int entering_positive = direction > 0.f;

				top->child = COL_WALK_CHILD(entering_positive); top->plane = table == 1 ? PORT_TREE_PLANE(own) : COL_WALK_PLANE; top->t = t; _mm_store_ss(&top->end, _mm_shuffle_ps(ends, ends, 0x55)); top++;
				child = COL_WALK_CHILD(!entering_positive); ends = _mm_unpacklo_ps(ends, _mm_set_ss(t));
			}
			else
			{
				child = COL_WALK_CHILD(front & 1);
			}
			if (table) child &= PORT_TREE_CHILD;
		}
		{
			long leaf = NONE; byte contents = _contents_solid;

			if (child != (table ? PORT_TREE_SOLID : (unsigned long)NONE))
			{
				leaf = child & (table ? 0xffff : LONG_MAX);
				contents = (table ? child & PORT_TREE_TWO_SIDED : TEST_FLAG(COL_LEAF_FLAGS(COL_LEAF(&data->bsp->leaves, leaf)), _collision_leaf_contains_two_sided_bit)) ? _contents_semi_empty : _contents_empty;
			}
			if (port_walk_leaf(data, leaf, contents, _mm_cvtss_f32(ends))) return TRUE;
		}
		{
			real best = data->result->t;

			do
			{
				if (top == later) return FALSE;
				--top;
			}
			while (best <= top->t);
		}
		data->last_plane_index = top->plane; child = top->child; ends = _mm_unpacklo_ps(_mm_load_ss(&top->t), _mm_load_ss(&top->end));
		if (table) child &= PORT_TREE_CHILD;
	}
}
static __attribute__((noinline)) boolean port_walk_line_table(struct test_vector_data *data, unsigned long child, real t1) { return port_walk_line(data, child, 0.f, t1, 1); }
static __attribute__((noinline)) boolean port_walk_line_own(struct test_vector_data *data, unsigned long child, real t1) { return port_walk_line(data, child, 0.f, t1, 0); }
static __attribute__((noinline)) boolean port_walk_line_half(struct test_vector_data *data, long child, real t1) { return port_walk_line(data, port_walk_code(data->bsp, child), 0.f, t1, 2); }

/* for a sphere: the planes cut on the way are looked for by every surface list of a leaf, nearly always in vain. `sign` holds a bit for each (plane, side) on the stack, by the plane's lowest five
   bits: only when that bit is set the stack is searched */
struct port_sphere_later { unsigned long child; long depth; };
struct port_sphere_sign { unsigned long bits[2]; };

static __forceinline void port_walk_sphere_leaf(struct test_sphere_data *data, long leaf_index, struct port_sphere_sign const *sign, int const table)
{
	int const packed_bsp_n = table == 1 ? packed_bsp_now() : table == 2;
	struct collision_bsp const *bsp = data->bsp; struct collision_leaf const *leaf = COL_LEAF(&bsp->leaves, leaf_index);
	struct bsp2d_reference const *reference = COL_REF(&bsp->bsp2d_references, COL_LEAF_FIRST(leaf)), *end = PACKED_BSP_AT(bsp2d_reference, reference, COL_LEAF_COUNT(leaf), 8, 4);
	long const depth = data->stack_depth;

	if (data->result->leaf_count < MAXIMUM_COLLISION_LEAVES_PER_TEST)
	{
		data->result->leaf_indices[data->result->leaf_count++] = leaf_index;
	}

	for (; reference < end; reference = PACKED_BSP_AT(bsp2d_reference, reference, 1, 8, 4))
	{
		long const designator = COL_REF_PLANE(reference); long j; real_plane3d const *plane; real distance; real_point3d center_projected_on_plane;

		if (!(sign->bits[(unsigned long)designator >> 31] >> (designator & 31) & 1)) continue;
		for (j = 0; j < depth && data->plane_stack[j] != designator; j++) ;
		if (j == depth) continue;
		if (table == 1 && (COL_REF_ROOT(reference) & LONG_MIN) && port_surface_far_from(data, &port_tree_surfaces[COL_REF_ROOT(reference) & LONG_MAX])) continue;
		if (table != 1 && data->level && (COL_REF_ROOT(reference) & LONG_MIN) && port_surface_far(data, COL_REF_ROOT(reference) & LONG_MAX, designator)) continue;

		plane = (real_plane3d const *)bsp->bsp3d.planes.address + (designator & LONG_MAX);
		distance = plane3d_distance_to_point(plane, data->center);
		data->plane_designator = designator;
		point_from_line3d(data->center, &plane->n, -distance, &center_projected_on_plane);
		data->projection_axis = projection_from_vector3d(&plane->n);
		data->projection_sign = projection_sign_from_vector3d(&plane->n, data->projection_axis) != ((designator & LONG_MIN) != 0);
		project_point3d(&center_projected_on_plane, data->projection_axis, data->projection_sign, &data->center2d);
		bsp2d_test_sphere_recursive(data, COL_REF_ROOT(reference));
	}
}

static __forceinline void port_walk_sphere(struct test_sphere_data *data, unsigned long child, int const table)
{
	struct port_sphere_later later[MAXIMUM_BSP3D_DEPTH], *top = later; struct port_sphere_sign sign[MAXIMUM_BSP3D_DEPTH + 1]; long depth = 0;
	char const *nodes = (char const *)data->bsp->bsp3d.nodes.address; real_plane3d const *planes = (real_plane3d const *)data->bsp->bsp3d.planes.address;
	char const *tree = (char const *)port_tree; float const x = data->center->x, y = data->center->y, z = data->center->z, radius = data->radius;

	sign[0].bits[0] = sign[0].bits[1] = 0;
	for (;;)
	{
		while (table ? !(child & PORT_TREE_LEAF) : (long)child >= 0)
		{
			struct bsp3d_node const *node; struct port_tree_node const *own; float const *p; unsigned long const *children; float d;

			if (table == 1) { own = (struct port_tree_node const *)(tree + child * 8); p = &own->i; children = own->child; port_tree_fetch(own); }
			else { node = (struct bsp3d_node const *)(nodes + child * (table ? 8 : 12)); p = &planes[COL_WALK_PLANE].n.i; children = (unsigned long const *)node + 1; }
			d = p[0] * x + p[1] * y + p[2] * z - p[3];
			if (__builtin_fabsf(d) < radius)
			{
				long plane = table == 1 ? PORT_TREE_PLANE(own) : COL_WALK_PLANE;

				top->child = COL_WALK_CHILD(1); top->depth = depth; top++;
				data->plane_stack[depth] = plane | LONG_MIN;
				sign[depth + 1].bits[0] = sign[depth].bits[0]; sign[depth + 1].bits[1] = sign[depth].bits[1] | 1ul << (plane & 31);
				depth++; child = COL_WALK_CHILD(0);
			}
			else
			{
				child = COL_WALK_CHILD(d > -radius);
			}
			if (table) child &= PORT_TREE_CHILD;
		}
		if (child != (table ? PORT_TREE_SOLID : (unsigned long)NONE))
		{
			data->stack_depth = depth;
			port_walk_sphere_leaf(data, child & (table ? 0xffff : LONG_MAX), &sign[depth], table);
		}
		if (top == later) break;
		--top; child = top->child; depth = top->depth;
		if (table) child &= PORT_TREE_CHILD;
		{
			long plane = data->plane_stack[depth] &= LONG_MAX;

			sign[depth + 1].bits[0] = sign[depth].bits[0] | 1ul << (plane & 31); sign[depth + 1].bits[1] = sign[depth].bits[1]; depth++;
		}
	}
	data->stack_depth = 0;
}
static __attribute__((noinline)) void port_walk_sphere_table(struct test_sphere_data *data, unsigned long child) { port_walk_sphere(data, child, 1); }
static __attribute__((noinline)) void port_walk_sphere_own(struct test_sphere_data *data, unsigned long child) { port_walk_sphere(data, child, 0); }
static __attribute__((noinline)) void port_walk_sphere_half(struct test_sphere_data *data, long child) { port_walk_sphere(data, port_walk_code(data->bsp, child), 2); }
