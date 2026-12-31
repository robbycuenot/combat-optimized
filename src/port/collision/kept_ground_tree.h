/* the ground around a biped, kept from step to step. A biped asks for the level around it 30 times per second, and moves a tenth of a unit between: the walk down the tree went through the same planes and
   surface lists again (some 25 leaves, a few hundred list entries, to find one or two surfaces). Here the walk is done once for a larger sphere, and what it finds is written down in a small tree of
   its own; as long as the asked sphere lies inside the larger one only that is walked. It gives the same surfaces, edges and corners in the same order. (Included in collision_bsp.c after fast_walk.h)
   What is left out, and why nothing changes:
   - planes the larger sphere does not cut (by .02 at least): the smaller one is on the same side of them;
   - list entries whose plane is not cut on the way to the leaf: the smaller sphere cuts fewer planes, and only entries of cut planes are looked at. For the others "cut by the smaller one" is the same
     question the walk asks about that plane, so it is asked once more instead of keeping a stack;
   - surfaces that are too far even for the larger sphere (nearby_surface_far), and lists of which all surfaces are;
   - parts of the tree without entries and with open leaves of one and the same cluster only: one of the leaves stands for all. The caller needs the leaves only to know which clusters are touched, in which
     order the first time. Only if the larger sphere has no more leaves than a result can hold. Where there is solid ground in such a part too, the smaller sphere may touch
     no open leaf (mixed): then, unless the cluster is known already, the level's own tree is asked for this part.
   Level data never changes while it is loaded; whether a surface is broken is looked up in the full test, as before. */
#include "structure_bsp_definitions.h"
#ifndef NEARBY_FORCE
#define NEARBY_GROUND port_opt[O_kept_ground_tree]
#else
#define NEARBY_GROUND NEARBY_FORCE
#endif
/* the small trees packed closer, and made with less work: a third less to write and read (more of them fit), a plane is found on the stack at once, a surface that lies in several leaves is worked out and tested once.
   `lean` below is a constant in each copy of a function: which of the two forms */
#ifndef LEAN_GROUND
#define LEAN_GROUND (port_opt[O_lean_ground] != 0)
#endif
#ifndef NEARBY_LEAD
#define NEARBY_LEAD .85f
#endif
#ifndef NEARBY_LEAN_MARGIN
#define NEARBY_LEAN_MARGIN .35f
#endif
#ifndef NEARBY_MARGIN
#define NEARBY_MARGIN .35f
#endif
#ifndef CROWD_GROUND
#define CROWD_GROUND (port_opt[O_crowd_ground] && LEAN_GROUND)
#endif
/* a small tree lies in the order it is walked: a plane, what is behind it, what is before it; a leaf, its entries. A place in it is counted in units of 4 bytes from its start: >= 0 a plane, ~ a leaf, NEARBY_SOLID.
   At its start is one open leaf without entries, for all such leaves of the first cluster */
enum { NEARBY_PLACES = 32, NEARBY_WORDS = 384, NEARBY_SOLID = 0x7fff };
#define NEARBY_LEVEL (port_tree_level + port_tree_times * 2654435761ul + LEAN_GROUND)
struct nearby_node { float i, j, k, d; short child[2]; };
struct nearby_leaf { long leaf; unsigned long mixed; long count; };                       /* mixed: 0, or the place in the level's tree + 1; count: entries that follow */
struct nearby_entry { float i, j, k, d; long root; short node, back; };                   /* out of reach if (i, j, k) * middle > d + radius; node: the one with its plane */
/* lean: a leaf is { leaf + count * 65536 + low half of its cluster * 2^24, mixed + high half * 2^24 }, an entry { i, j, k, d, node + back * 1024 + (a surface, not a list) * 2048 + root * 4096 }.
   And the trees are as long as they need to be, up to 1023 words, one after the other in the same room; when its end is reached those still in use are moved together. A quarter of all trees did not fit into 384 words
   (among broken ground and in buildings) and were made a second time for a smaller sphere, some in vain */
#define NEARBY_LEAF_SIZE (lean ? 8 : sizeof(struct nearby_leaf))
#define NEARBY_ENTRY_SIZE (lean ? 20 : sizeof(struct nearby_entry))
#define NEARBY_LEAF_LEAF(l) (lean ? (l)->leaf & 0xffff : (l)->leaf)
#define NEARBY_LEAF_COUNT(l) (lean ? (long)((unsigned long)(l)->leaf >> 16 & 255) : (l)->count)
#define NEARBY_LEAF_MIXED(l) (lean ? (l)->mixed & 0xffffff : (l)->mixed)
#define NEARBY_CLUSTER(w) ((short)((w)[0] >> 24 | (w)[1] >> 24 << 8))		/* lean */
#define NEARBY_ENTRY_ROOT(e) (lean ? (long)((unsigned long)(e)->root >> 12 | ((e)->root & 2048) << 20) : (e)->root)
#define NEARBY_ENTRY_NODE(e) (lean ? (e)->root & 1023 : (e)->node)
#define NEARBY_ENTRY_BACK(e) (lean ? (e)->root >> 10 & 1 : (e)->back)
#define NEARBY_ENTRY_NEXT(e) ((struct nearby_entry const *)((char const *)(e) + NEARBY_ENTRY_SIZE))
struct nearby_place { float x, y, z, reach; long key; unsigned long level; long time; short used, root; short size; byte bad, several; };
/* the places with their answers (kept_ground_answers.h), or those of crowd_ground.h */
static byte ground_room[64 * 224] __attribute__((aligned(32)));
#define nearby_places ((struct nearby_place *)ground_room)
static unsigned long nearby_words[NEARBY_PLACES][NEARBY_WORDS] __attribute__((aligned(32))); static byte nearby_place_of[256]; static short nearby_clock;
struct nearby_making { struct nearby_place *p; struct test_sphere_data *data; struct structure_leaf const *cluster; unsigned long *base; long seen, first, at, room; long stack[MAXIMUM_BSP3D_DEPTH]; short node[MAXIMUM_BSP3D_DEPTH]; };
enum { NEARBY_LONGEST = 1023, NEARBY_ROWS = 64 };
static struct { short place, start; } nearby_rows[NEARBY_ROWS]; static int nearby_row_count, nearby_end, nearby_form; static short nearby_start[NEARBY_PLACES]; static unsigned long nearby_rows_level;		/* lean: the trees in the order they lie in */
#define NEARBY_BASE(p) (LEAN_GROUND ? &nearby_words[0][0] + nearby_start[(p) - nearby_places] : nearby_words[(p) - nearby_places])
#define NEARBY_AT(base, place, type) ((struct type *)((base) + (place)))

/* a direction and a distance d: every point p of the surface has direction * p <= d - .055. So if direction * middle > d + radius, everything of the surface is more than radius + .055 away: what
   port_surface_far_from finds out with a sphere around the surface, and as sure. The direction from the nearest point of the surface to the middle of the larger sphere is the best for all spheres near.
   1: out of reach for the larger sphere */
static int nearby_surface_far(struct test_sphere_data const *data, long surface_index, float *way)
{
	struct collision_bsp const *bsp = data->bsp; struct port_surface const *s = &port_tree_surfaces[surface_index]; real_point3d const *p[8]; float x = data->center->x, y = data->center->y, z = data->center->z, best = 1e9f, wx = 0.f, wy = 0.f, wz = 0.f, top; int n = 0, k, inside;
	real_vector3d normal; struct collision_surface const *surface; long e, first;

	way[0] = way[1] = way[2] = 0.f; way[3] = 1e9f;
	if (!(s->tag & 16383)) return 0;		/* always the full test */
	if (port_surface_far_from(data, s)) return 1;
	surface = COL_SURF(&bsp->surfaces, surface_index); e = first = COL_SURF_EDGE(surface);
	do
	{
		struct collision_edge const *edge = COL_EDGE(&bsp->edges, e); int side = COL_EDGE_SURFACE(edge, 1) == surface_index;

		if (n == 8) return 0;
		p[n++] = &((struct collision_vertex const *)bsp->vertices.address + COL_EDGE_VERTEX(edge, side))->point; e = COL_EDGE_EDGE(edge, side);
	}
	while (e != first);
	normal = ((real_plane3d const *)bsp->bsp3d.planes.address)[COL_SURF_PLANE(surface) & LONG_MAX].n;
	for (k = 0, inside = 0; k < n; k++)
	{
		real_point3d const *a = p[k], *b = p[k + 1 == n ? 0 : k + 1]; float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z, vx = x - a->x, vy = y - a->y, vz = z - a->z, t = ux * vx + uy * vy + uz * vz, l = ux * ux + uy * uy + uz * uz, d;

		inside += (uy * vz - uz * vy) * normal.i + (uz * vx - ux * vz) * normal.j + (ux * vy - uy * vx) * normal.k > 0.f ? 1 : -1;
		t = t <= 0.f || !(l > 0.f) ? 0.f : t >= l ? 1.f : t / l; vx -= ux * t; vy -= uy * t; vz -= uz * t; d = vx * vx + vy * vy + vz * vz;
		if (d < best) { best = d; wx = vx; wy = vy; wz = vz; }
	}
	if (inside == n || inside == -n)		/* right above or below it: along the plane's normal */
	{
		float d = (x - p[0]->x) * normal.i + (y - p[0]->y) * normal.j + (z - p[0]->z) * normal.k;

		wx = normal.i * d; wy = normal.j * d; wz = normal.k * d; best = wx * wx + wy * wy + wz * wz;
	}
	if (!(best > 1e-4f)) return 0;
	best = .9999f / __builtin_sqrtf(best); wx *= best; wy *= best; wz *= best;		/* a little shorter than 1: never more than the true distance */
	top = wx * p[0]->x + wy * p[0]->y + wz * p[0]->z;
	for (k = 1; k < n; k++) { float d = wx * p[k]->x + wy * p[k]->y + wz * p[k]->z; if (d > top) top = d; }
	way[0] = wx; way[1] = wy; way[2] = wz; way[3] = top + .055f;
	return wx * x + wy * y + wz * z > way[3] + data->radius;
}
/* are all surfaces of this list out of reach? */
static int nearby_list_far(struct test_sphere_data const *data, long child)
{
	float way[4];

	while (!(child & LONG_MIN))
	{
		struct bsp2d_node const *n = COL_NODE2D(&data->bsp->bsp2d.nodes, child);

		if (!nearby_list_far(data, COL_NODE2D_CHILD(n, 0))) return 0;
		child = COL_NODE2D_CHILD(n, 1);
	}
	return nearby_surface_far(data, child & LONG_MAX, way);
}
static __inline int nearby_room(struct nearby_making *m, int bytes)
{
	int at = m->at;

	if (at + bytes / 4 > m->room) { m->p->bad = 1; return -1; }
	m->at = at + bytes / 4;
	return at;
}
static int nearby_make(struct nearby_making *m, unsigned long child, int depth, unsigned long back, unsigned long front)      /* back, front: bits of the planes on the stack, as sign in port_walk_sphere */
{
	struct nearby_place *p = m->p; struct collision_bsp const *bsp = m->data->bsp;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d = n->i * p->x + n->j * p->y + n->k * p->z - n->d, square = n->i * n->i + n->j * n->j + n->k * n->k;

		if (!(square < 1.002f)) { p->bad = 1; return NEARBY_SOLID; }
		if (__builtin_fabsf(d) < p->reach)
		{
			int at, a, b; struct nearby_node *t; long plane = PORT_TREE_PLANE(n);

			if (depth == MAXIMUM_BSP3D_DEPTH || (at = nearby_room(m, sizeof *t)) < 0) { p->bad = 1; return NEARBY_SOLID; }
			t = NEARBY_AT(m->base, at, nearby_node); t->i = n->i; t->j = n->j; t->k = n->k; t->d = n->d;
			m->node[depth] = at; m->stack[depth] = plane | LONG_MIN;
			a = nearby_make(m, n->child[0] & PORT_TREE_CHILD, depth + 1, back | 1ul << (plane & 31), front); if (p->bad) return NEARBY_SOLID;
			m->stack[depth] = plane;
			b = nearby_make(m, n->child[1] & PORT_TREE_CHILD, depth + 1, back, front | 1ul << (plane & 31)); if (p->bad) return NEARBY_SOLID;
			if (a == NEARBY_SOLID && b == NEARBY_SOLID) { m->at = at; return NEARBY_SOLID; }
			if (a == NEARBY_SOLID || a < 0 && !NEARBY_AT(m->base, ~a, nearby_leaf)->count)
				if (b == NEARBY_SOLID || b < 0 && !NEARBY_AT(m->base, ~b, nearby_leaf)->count)
				{
					struct nearby_leaf la, lb;

					if (a < 0) la = *NEARBY_AT(m->base, ~a, nearby_leaf); if (b < 0) lb = *NEARBY_AT(m->base, ~b, nearby_leaf);
					if (a >= 0) la = lb, la.mixed = child + 1;
					else if (b >= 0) la.mixed = child + 1;
					else if (m->cluster[la.leaf].cluster_index != m->cluster[lb.leaf].cluster_index) goto both;
					else if (la.mixed || lb.mixed) la.mixed = child + 1;
					if (!la.mixed && m->cluster[la.leaf].cluster_index == m->first) { m->at = at; return ~0; }
					*NEARBY_AT(m->base, at, nearby_leaf) = la; m->at = at + sizeof la / 4;
					return ~at;
				}
			both:
			t->child[0] = a; t->child[1] = b;
			return at;
		}
		child = n->child[d > 0.f] & PORT_TREE_CHILD;
	}
	if (child == PORT_TREE_SOLID) return NEARBY_SOLID;
	{
		long index = child & 0xffff, i; struct collision_leaf const *leaf = COL_LEAF(&bsp->leaves, index); struct nearby_leaf *t; int at = nearby_room(m, sizeof *t);
		struct bsp2d_reference const *r = COL_REF(&bsp->bsp2d_references, COL_LEAF_FIRST(leaf));

		if (at < 0 || ++m->seen > MAXIMUM_COLLISION_LEAVES_PER_TEST) { p->bad = 1; return NEARBY_SOLID; }
		if (m->first == NONE) m->first = m->cluster[index].cluster_index; else if (m->first != m->cluster[index].cluster_index) p->several = 1;
		t = NEARBY_AT(m->base, at, nearby_leaf); t->leaf = index; t->count = 0; t->mixed = 0; if (m->seen == 1) *NEARBY_AT(m->base, 0, nearby_leaf) = *t;
		for (i = COL_LEAF_COUNT(leaf); i > 0; i--, r = PACKED_BSP_AT(bsp2d_reference, r, 1, 8, 4))
		{
			int j, k; struct nearby_entry *e; long root = COL_REF_ROOT(r), designator = COL_REF_PLANE(r); float way[4];

			if (!((designator < 0 ? back : front) >> (designator & 31) & 1)) continue;
			for (j = 0; j < depth && m->stack[j] != designator; j++) ;
			if (j == depth) continue;
			if (root & LONG_MIN) { if (nearby_surface_far(m->data, root & LONG_MAX, way)) continue; }
			else { if (nearby_list_far(m->data, root)) continue; way[0] = way[1] = way[2] = 0.f; way[3] = 1e9f; }
			if ((k = nearby_room(m, sizeof *e)) < 0) return NEARBY_SOLID;
			e = NEARBY_AT(m->base, k, nearby_entry); t->count++; e->i = way[0]; e->j = way[1]; e->k = way[2]; e->d = way[3]; e->root = root; e->back = designator < 0; e->node = m->node[j];
		}
		if (!t->count && m->cluster[index].cluster_index == m->first) { m->at = at; return ~0; }
		return ~at;
	}
}
/* nearby_make for the lean form. at: for each low byte of a plane's number the last place on the stack with it (+ 1), before: the one before that */
struct nearby_near { long surface, far; float way[4]; };
struct nearby_lean { struct nearby_making m; byte at[256], before[MAXIMUM_BSP3D_DEPTH]; struct nearby_near near[8]; };
static int nearby_make_lean(struct nearby_lean *l, unsigned long child, int depth)
{
	struct nearby_making *m = &l->m; struct nearby_place *p = m->p; struct collision_bsp const *bsp = m->data->bsp; int const lean = 1;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d, square;

		_mm_prefetch((char const *)n + 32, _MM_HINT_T0);
		d = n->i * p->x + n->j * p->y + n->k * p->z - n->d; square = n->i * n->i + n->j * n->j + n->k * n->k;
		if (!(square < 1.002f)) { p->bad = 1; return NEARBY_SOLID; }
		if (__builtin_fabsf(d) < p->reach)
		{
			int at, a, b; struct nearby_node *t; long plane = PORT_TREE_PLANE(n);

			if (depth == MAXIMUM_BSP3D_DEPTH || (at = nearby_room(m, sizeof *t)) < 0) { p->bad = 1; return NEARBY_SOLID; }
			t = NEARBY_AT(m->base, at, nearby_node); t->i = n->i; t->j = n->j; t->k = n->k; t->d = n->d;
			m->node[depth] = at; m->stack[depth] = plane | LONG_MIN; l->before[depth] = l->at[plane & 255]; l->at[plane & 255] = depth + 1;
			a = nearby_make_lean(l, n->child[0] & PORT_TREE_CHILD, depth + 1); if (p->bad) return NEARBY_SOLID;
			m->stack[depth] = plane;
			b = nearby_make_lean(l, n->child[1] & PORT_TREE_CHILD, depth + 1); if (p->bad) return NEARBY_SOLID;
			l->at[plane & 255] = l->before[depth];
			if (a == NEARBY_SOLID && b == NEARBY_SOLID) { m->at = at; return NEARBY_SOLID; }
			if ((a == NEARBY_SOLID || a < 0 && !NEARBY_LEAF_COUNT(NEARBY_AT(m->base, ~a, nearby_leaf))) && (b == NEARBY_SOLID || b < 0 && !NEARBY_LEAF_COUNT(NEARBY_AT(m->base, ~b, nearby_leaf))))
			{
				unsigned long const *la = &m->base[~(a < 0 ? a : b)], *lb = &m->base[~(b < 0 ? b : a)]; unsigned long w0 = la[0], w1 = la[1], *w = m->base + at;		/* as in nearby_make: one leaf stands for both */

				if (NEARBY_CLUSTER(la) != NEARBY_CLUSTER(lb)) goto both;
				if (a == NEARBY_SOLID || b == NEARBY_SOLID || (w1 | lb[1]) & 0xffffff) w1 = w1 & 0xff000000ul | child + 1;
				if (!(w1 & 0xffffff) && NEARBY_CLUSTER(la) == m->first) { m->at = at; return ~0; }
				w[0] = w0; w[1] = w1; m->at = at + 2;
				return ~at;
			}
			both:
			t->child[0] = a; t->child[1] = b;
			return at;
		}
		child = n->child[d > 0.f] & PORT_TREE_CHILD;
	}
	if (child == PORT_TREE_SOLID) return NEARBY_SOLID;
	{
		long index = child & 0xffff, i, count = 0; struct collision_leaf const *leaf = COL_LEAF(&bsp->leaves, index); unsigned long *t; int at = nearby_room(m, 8), found, k;
		struct bsp2d_reference const *r; short const *cluster = &m->cluster[index].cluster_index; struct { long root, what; } near[16];

		_mm_prefetch((char const *)cluster, _MM_HINT_T0);
		if (at < 0 || ++m->seen > MAXIMUM_COLLISION_LEAVES_PER_TEST) { p->bad = 1; return NEARBY_SOLID; }
		r = COL_REF(&bsp->bsp2d_references, COL_LEAF_FIRST(leaf)); i = COL_LEAF_COUNT(leaf);
		do
		{
			/* first those of planes on the stack, so that their spheres come from memory together */
			for (found = 0; i > 0 && found < (int)NUMBEROF(near); i--, r = PACKED_BSP_AT(bsp2d_reference, r, 1, 8, 4))
			{
				long const designator = COL_REF_PLANE(r); int j;

				for (j = l->at[designator & 255]; j && m->stack[j - 1] != designator; j = l->before[j - 1]) ;
				if (!j) continue;
				near[found].root = COL_REF_ROOT(r); near[found].what = m->node[j - 1] | (designator < 0 ? 1024 : 0); _mm_prefetch((char const *)&port_tree_surfaces[near[found].root & 0x1ffff], _MM_HINT_T0); found++;
			}
			for (k = 0; k < found; k++)
			{
				struct nearby_entry *e; int place; long const root = near[k].root, surface = root & LONG_MAX; float const *way; static float const always[4] = { 0.f, 0.f, 0.f, 1e9f };

				if (!(root & LONG_MIN)) { if (nearby_list_far(m->data, root)) continue; way = always; }
				else if (port_tree_surfaces[surface].tag & 16383)
				{
					struct nearby_near *n = &l->near[surface & 7];

					if (port_surface_far_from(m->data, &port_tree_surfaces[surface])) continue;
					if (n->surface != surface) { n->surface = surface; n->far = nearby_surface_far(m->data, surface, n->way); }
					if (n->far) continue;
					way = n->way;
				}
				else way = always;
				if ((place = nearby_room(m, 20)) < 0) return NEARBY_SOLID;
				if (surface >= 1 << 20) { p->bad = 1; return NEARBY_SOLID; }
				e = NEARBY_AT(m->base, place, nearby_entry); count++; e->i = way[0]; e->j = way[1]; e->k = way[2]; e->d = way[3]; e->root = near[k].what | (root & LONG_MIN ? 2048 : 0) | surface << 12;
			}
		}
		while (i > 0);
		t = m->base + at; t[0] = index | count << 16 | (unsigned long)(*cluster & 255) << 24; t[1] = (unsigned long)(*cluster >> 8 & 255) << 24;
		if (m->first == NONE) { m->first = *cluster; m->base[0] = t[0] & ~0xff0000ul; m->base[1] = t[1]; } else if (m->first != *cluster) p->several = 1;
		if (!count && *cluster == m->first) { m->at = at; return ~0; }
		return ~at;
	}
}
/* room for the longest tree at the end; p's own is given up */
static void nearby_rows_begin(struct nearby_place *p)
{
	int i, n = 0, end = 0; unsigned long *all = &nearby_words[0][0];

	p->size = 0;
	if (nearby_rows_level != NEARBY_LEVEL)
	{	/* the room is begun anew: no tree of another part of the level is left, also when the player comes back to that part */
		nearby_rows_level = NEARBY_LEVEL; nearby_row_count = nearby_end = 0;
		for (i = 0; i < NEARBY_PLACES; i++) if (&nearby_places[i] != p) nearby_places[i].key = NONE, nearby_places[i].size = 0;
	}
	if (nearby_end + NEARBY_LONGEST > NEARBY_PLACES * NEARBY_WORDS || nearby_row_count == NEARBY_ROWS)
	{
		for (;;)
		{
			struct nearby_place *oldest = 0;

			for (i = n = end = 0; i < nearby_row_count; i++)
			{
				struct nearby_place *a = &nearby_places[nearby_rows[i].place]; int const start = nearby_rows[i].start;

				if (!a->size || nearby_start[nearby_rows[i].place] != start || a->level != NEARBY_LEVEL) continue;
				if (start != end) { int k; for (k = 0; k < a->size; k++) all[end + k] = all[start + k]; nearby_start[nearby_rows[i].place] = end; }
				nearby_rows[n].place = nearby_rows[i].place; nearby_rows[n].start = end; n++; end += a->size + 7 & ~7; if (!oldest || (short)(a->used - oldest->used) < 0) oldest = a;
			}
			nearby_row_count = n; nearby_end = end;
			if (end + NEARBY_LONGEST <= NEARBY_PLACES * NEARBY_WORDS || !oldest) break;
			oldest->size = 0; oldest->key = NONE;		/* no room for all: who asked longest ago makes his anew */
		}
	}
	nearby_start[p - nearby_places] = nearby_end;
}
static __attribute__((noinline)) void nearby_new(struct nearby_place *p, struct test_sphere_data const *data, long key, real_point3d const *center, real radius)
{
	struct nearby_lean l; struct test_sphere_data large = *data; real_point3d middle = *center; float margin = LEAN_GROUND ? NEARBY_LEAN_MARGIN : NEARBY_MARGIN, ax = 0.f, ay = 0.f, az = 0.f; int again;

	if (p->key == key && p->level == NEARBY_LEVEL)		/* it moves: the larger sphere goes ahead of it by half the room there is */
	{
		float x = middle.x - p->x, y = middle.y - p->y, z = middle.z - p->z, l = x * x + y * y + z * z;

		if (l > .01f && l < 4.f) { l = (LEAN_GROUND ? NEARBY_LEAD : .5f) / __builtin_sqrtf(l); ax = x * l; ay = y * l; az = z * l; }
	}
	if (nearby_form != LEAN_GROUND)		/* the two forms share the room: after a change of the option none of the old trees is good */
	{
		nearby_form = LEAN_GROUND; for (int i = 0; i < NEARBY_PLACES; i++) nearby_places[i].key = NONE, nearby_places[i].size = 0;
		nearby_row_count = nearby_end = 0;
	}
	p->x = middle.x; p->y = middle.y; p->z = middle.z; p->reach = radius + margin; p->key = key; p->level = NEARBY_LEVEL; p->bad = 1;
	if (!(__builtin_fabsf(p->x) < 2000.f && __builtin_fabsf(p->y) < 2000.f && __builtin_fabsf(p->z) < 2000.f && p->reach < 9.f)) return;
#define m l.m
	large.center = &middle; m.p = p; m.data = &large; m.cluster = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; if (LEAN_GROUND) nearby_rows_begin(p); m.base = NEARBY_BASE(p); m.room = LEAN_GROUND ? NEARBY_LONGEST : NEARBY_WORDS;
	for (again = 0; again < 2 && p->bad; again++, margin *= .5f)		/* does not fit: once more with less around it */
	{
		middle.x = p->x = center->x + ax * margin; middle.y = p->y = center->y + ay * margin; middle.z = p->z = center->z + az * margin;
		large.radius = p->reach = radius + margin; p->bad = p->several = 0; m.seen = 0; m.first = NONE; m.at = (LEAN_GROUND ? 8 : sizeof(struct nearby_leaf)) / 4;
		if (LEAN_GROUND) { memset(l.at, 0, sizeof l.at); for (int i = 0; i < 8; i++) l.near[i].surface = NONE; p->root = nearby_make_lean(&l, port_tree_start(p->x, p->y, p->z, p->reach), 0); }
		else p->root = nearby_make(&m, port_tree_start(p->x, p->y, p->z, p->reach), 0, 0, 0); p->size = m.at;
	}
#undef m
	if (LEAN_GROUND) { if (p->bad) p->size = 0; else { nearby_rows[nearby_row_count].place = p - nearby_places; nearby_rows[nearby_row_count++].start = nearby_end; nearby_end += p->size + 7 & ~7; } }
	if (p->bad) p->x = center->x, p->y = center->y, p->z = center->z, p->reach = radius + NEARBY_MARGIN;		/* not tried again before it has moved */
}
/* does the sphere touch an open leaf in this part of the level's tree? */
static __attribute__((noinline)) int nearby_open(unsigned long child, float x, float y, float z, float radius)
{
	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d = n->i * x + n->j * y + n->k * z - n->d;

		if (__builtin_fabsf(d) < radius) { if (nearby_open(n->child[0] & PORT_TREE_CHILD, x, y, z, radius)) return 1; child = n->child[1] & PORT_TREE_CHILD; }
		else child = n->child[d > -radius] & PORT_TREE_CHILD;
	}
	return child != PORT_TREE_SOLID;
}
#ifndef NEARBY_AHEAD
#define NEARBY_AHEAD _mm_prefetch((char const *)(base + child) + 320, _MM_HINT_T0);
#endif
static __forceinline void nearby_walk(struct nearby_place const *p, unsigned long const *base, struct test_sphere_data *data, int const lean)
{
	short later[MAXIMUM_BSP3D_DEPTH + 1]; int top = 0, child = p->root; float const x = data->center->x, y = data->center->y, z = data->center->z, radius = data->radius; long tested[8]; int tests = 0; short clusters[MAXIMUM_COLLISION_LEAVES_PER_TEST + 1];

	for (;;)
	{
		while (child >= 0 && child != NEARBY_SOLID)
		{
			NEARBY_AHEAD
			struct nearby_node const *n = NEARBY_AT(base, child, nearby_node const); float d = n->i * x + n->j * y + n->k * z - n->d;

			if (__builtin_fabsf(d) < radius) { later[top++] = n->child[1]; child = n->child[0]; }
			else child = n->child[d > -radius];
		}
		if (child < 0)
		{
			struct nearby_leaf const *leaf = NEARBY_AT(base, ~child, nearby_leaf const); struct nearby_entry const *e = (struct nearby_entry const *)((char const *)leaf + NEARBY_LEAF_SIZE), *end = (struct nearby_entry const *)((char const *)e + NEARBY_LEAF_COUNT(leaf) * NEARBY_ENTRY_SIZE);
			int known = data->result->leaf_count, i;

			if (lean)
			{
				short const cluster = NEARBY_CLUSTER((unsigned long const *)leaf);

				if (known && p->several) { for (i = 0; i < known && clusters[i] != cluster; i++) ; known = i < known; }
				clusters[data->result->leaf_count] = cluster;
			}
			else if (known && p->several)
			{
				struct structure_leaf const *cluster = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address;

				for (i = 0; i < known && cluster[data->result->leaf_indices[i]].cluster_index != cluster[NEARBY_LEAF_LEAF(leaf)].cluster_index; i++) ;
				known = i < known;
			}
			if (!known && (!NEARBY_LEAF_MIXED(leaf) || nearby_open(NEARBY_LEAF_MIXED(leaf) - 1, x, y, z, radius))) data->result->leaf_indices[data->result->leaf_count++] = NEARBY_LEAF_LEAF(leaf);
			for (; e < end; e = NEARBY_ENTRY_NEXT(e))
			{
				struct nearby_node const *n; float d; real_plane3d const *plane; real distance; real_point3d center_projected_on_plane;

				if (e->i * x + e->j * y + e->k * z > e->d + radius) continue;
				n = NEARBY_AT(base, NEARBY_ENTRY_NODE(e), nearby_node const); d = n->i * x + n->j * y + n->k * z - n->d; plane = (real_plane3d const *)&n->i;
				if (!(__builtin_fabsf(d) < radius)) continue;
				if (lean)		/* the same surface with the same plane again, from another leaf: it would add nothing */
				{
					for (i = 0; i < tests && tested[i] != e->root; i++) ;
					if (i < tests) continue;
					if (tests < (int)NUMBEROF(tested)) tested[tests++] = e->root;
				}
				distance = plane3d_distance_to_point(plane, data->center);
				point_from_line3d(data->center, &plane->n, -distance, &center_projected_on_plane);
				data->projection_axis = projection_from_vector3d(&plane->n);
				data->projection_sign = projection_sign_from_vector3d(&plane->n, data->projection_axis) != NEARBY_ENTRY_BACK(e);
				project_point3d(&center_projected_on_plane, data->projection_axis, data->projection_sign, &data->center2d);
				{ long const root = NEARBY_ENTRY_ROOT(e); if (root & LONG_MIN) collision_surface_test_sphere(data, root & LONG_MAX); else bsp2d_test_sphere_recursive(data, root); }
			}
		}
		if (!top) return;
		child = later[--top];
	}
}
#include "port/collision/kept_ground_answers.h"
#include "port/collision/crowd_ground.h"
/* as collision_bsp_test_sphere with the level, but result->leaf_indices holds only the first leaf of each cluster. key: who asks (a biped), or NONE */
boolean nearby_ground_test(struct collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *center, real radius, long key, struct collision_bsp_test_sphere_result *result)
{
	struct test_sphere_data data; struct nearby_place *p, *q; float x, y, z, slack; int i; long now;

	if (!NEARBY_GROUND || key == NONE || bsp != global_collision_bsp || !(FAST_WALK && FAST_WALK_TABLE && port_tree_use(bsp)) || !port_opt[O_surface_spheres])
		return collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result);
	if (CROWD_GROUND || nearby_form == CROWD_FORM) return crowd_ground_test(bsp, breakable_surface_count, breakable_surface_flags, center, radius, key, result);
	p = &nearby_places[nearby_place_of[key & 255]]; now = game_time_get();
	if (p->key != key)
	{
		for (i = 0, q = p = nearby_places; i < NEARBY_PLACES && p->key != key; i++, p++) if ((short)(p->used - q->used) < 0) q = p;
		if (i == NEARBY_PLACES) { p = q; if ((unsigned long)(now - p->time) < 2) return collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result); }		/* all in use */
		nearby_place_of[key & 255] = p - nearby_places;
	}
	data.bsp = bsp; data.breakable_surface_count = breakable_surface_count; data.breakable_surface_flags = breakable_surface_flags; data.center = center; data.radius = radius; data.result = result; data.stack_depth = 0;
	data.level = TRUE; data.spheres = port_tree_surfaces;
	x = center->x - p->x; y = center->y - p->y; z = center->z - p->z; slack = p->reach - .02f - radius;
	if ((KEPT_GROUND & 1) && p->key == key && kept_ground_known(&kept_ground_keeps[p - nearby_places], key, center, radius, result)) { p->used = ++nearby_clock; p->time = now; goto known; }
	if (p->key != key || p->level != NEARBY_LEVEL || !(slack > 0.f && x * x + y * y + z * z < slack * slack)) { nearby_new(p, &data, key, center, radius); }
	p->used = ++nearby_clock; p->time = now;
	if (p->bad) return collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result);
	{	/* it is read nearly from start to end. The first word is read, not fetched ahead: a prefetch to a page that is not in the page table cache does nothing */
		char const *w = (char const *)NEARBY_BASE(p), *end = w + (p->size * 4 < 384 ? p->size * 4 : 384);

		result->leaf_count = *(long const volatile *)w; for (w += 32; w < end; w += 32) _mm_prefetch(w, _MM_HINT_T0);
	}
	result->leaf_count = 0; result->surface_count = 0; result->edge_count = 0; result->vertex_count = 0;
	if (LEAN_GROUND) nearby_walk(p, NEARBY_BASE(p), &data, 1); else nearby_walk(p, NEARBY_BASE(p), &data, 0);
	if (KEPT_GROUND & 1) kept_ground_keep(&kept_ground_keeps[p - nearby_places], p, NEARBY_BASE(p), key, &data);
known:
#ifdef NEARBY_CHECK
	{
		static struct collision_bsp_test_sphere_result r; int k; short c, last = -1; unsigned long seen[2][16]; collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, &r); nearby_checked++;
		if (r.surface_count != result->surface_count || r.edge_count != result->edge_count || r.vertex_count != result->vertex_count || !r.leaf_count != !result->leaf_count) __builtin_trap();
		if (memcmp(r.surface_indices, result->surface_indices, r.surface_count * 4) || memcmp(r.edge_indices, result->edge_indices, r.edge_count * 4) || memcmp(r.vertex_indices, result->vertex_indices, r.vertex_count * 4)) __builtin_trap();
		{	/* clusters in the order of their first leaf */
			struct structure_leaf const *l = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; short a[256], b[256]; int na = 0, nb = 0, j;
			for (k = 0; k < r.leaf_count; k++) { c = l[r.leaf_indices[k]].cluster_index; for (j = 0; j < na && a[j] != c; j++) ; if (j == na) a[na++] = c; }
			for (k = 0; k < result->leaf_count; k++) { c = l[result->leaf_indices[k]].cluster_index; for (j = 0; j < nb && b[j] != c; j++) ; if (j == nb) b[nb++] = c; }
			if (na != nb || memcmp(a, b, na * 2)) __builtin_trap();
		}
	}
#endif
	return result->surface_count > 0 || result->edge_count > 0;
}
