/* the ground under characters in big fights (O_crowd_ground). kept_ground_tree.h has 32 places. With more characters than that all others asked the level's own tree in every step, and inside buildings the
   small trees are so large that the room holds only some 26: each new one threw out the one that was needed next, and all others were moved together for it. That cost up to 4 ms per step. Here:
   - there are 64 places, each with the last answer beside it;
   - one who asks exactly the same again gets his last answer, whether he has a small tree or not. More than half of a crowd does. For that the answer of the level's own tree is kept too;
   - only one who has moved since his last question gets a small tree;
   - the trees lie in a ring, in the order they were made. A new one is written over the oldest, nothing is moved. Those who walk make a new one every few steps anyway, those who stand do not need theirs;
   - if the oldest is still young and in use there are more walkers than room: then the level is asked, and nothing is thrown out.
   Answers near breakable surfaces are kept as well; all are dropped when one of these surfaces breaks */
#ifndef CROWD_YOUNG
#define CROWD_YOUNG 6			/* a tree in use is not thrown out before this many steps */
#endif
#ifndef CROWD_CREEP
#define CROWD_CREEP .12f		/* how much larger the sphere is for one who hardly moves: his tree is only needed to find out how far his answer holds */
#endif
enum { CROWD_PLACES = 64, CROWD_ROOM = NEARBY_PLACES * NEARBY_WORDS, CROWD_ROWS = 128, CROWD_FORM = 2 };
struct crowd_place { struct kept_ground_kept k; struct nearby_place p; long made; short start, unused[3]; };		/* 224 bytes. k.x, y, z, radius: the last question. p.used is not used */
_Static_assert(sizeof(struct crowd_place) * CROWD_PLACES == sizeof ground_room, "ground_room");
#define crowd_places ((struct crowd_place *)ground_room)
static byte crowd_place_of[256];
static struct { short place, start; } crowd_rows[CROWD_ROWS]; static int crowd_first, crowd_count, crowd_end; static unsigned long crowd_broken[8];

/* all from the start: after the option was changed. Both forms share the room */
static __attribute__((noinline)) void crowd_begin(int form)
{
	int i;

	memset(ground_room, 0, sizeof ground_room); nearby_row_count = nearby_end = 0; nearby_form = form;
	if (form == CROWD_FORM) for (i = 0; i < CROWD_PLACES; i++) crowd_places[i].p.key = crowd_places[i].k.key = NONE;
	else for (i = 0; i < NEARBY_PLACES; i++) nearby_places[i].key = NONE;
	crowd_first = crowd_count = crowd_end = 0;
}
static __attribute__((noinline)) void crowd_surface_broke(unsigned long const *flags)
{
	int i;

	for (i = 0; i < 8; i++) crowd_broken[i] = flags[i];
	for (i = 0; i < CROWD_PLACES; i++) crowd_places[i].k.slack = -1.f;
}
/* his place; a new one if he has none. 0: all are in use */
static __attribute__((noinline)) struct crowd_place *crowd_find(long key, long now)
{
	struct crowd_place *c, *oldest = crowd_places;

	for (c = crowd_places; c < crowd_places + CROWD_PLACES && c->p.key != key; c++) if ((unsigned long)(now - c->p.time) > (unsigned long)(now - oldest->p.time)) oldest = c;
	if (c == crowd_places + CROWD_PLACES)
	{
		if ((unsigned long)(now - oldest->p.time) < 2) return 0;
		c = oldest; c->p.key = key; c->p.size = 0; c->p.bad = 0; c->k.key = NONE;
	}
	crowd_place_of[key & 255] = c - crowd_places;
	return c;
}
/* the oldest tree in the ring, if somebody still has it */
static __forceinline struct crowd_place *crowd_oldest(void)
{
	struct crowd_place *c = &crowd_places[crowd_rows[crowd_first].place];

	return c->p.size && c->start == crowd_rows[crowd_first].start ? c : 0;
}
static __forceinline void crowd_drop(void)
{
	struct crowd_place *c = crowd_oldest();

	if (c) c->p.size = 0;
	crowd_first = (crowd_first + 1) % CROWD_ROWS; crowd_count--;
}
/* does the oldest tree start in this part of the room? */
static __forceinline int crowd_in_way(int from, int to) { return crowd_count && crowd_rows[crowd_first].start >= from && crowd_rows[crowd_first].start < to; }
/* nearby_new for the ring. slow: he hardly moves. 0: no tree */
static __attribute__((noinline)) int crowd_new(struct crowd_place *c, struct test_sphere_data const *data, long key, real_point3d const *center, real radius, long now, int slow, float moved2)
{
	struct nearby_lean l; unsigned long words[NEARBY_LONGEST + 1]; struct test_sphere_data large = *data; real_point3d middle = *center; struct nearby_place *p = &c->p; float margin = slow ? CROWD_CREEP : NEARBY_LEAN_MARGIN, ax = 0.f, ay = 0.f, az = 0.f; int again, i, n;

	if (crowd_in_way(crowd_end, crowd_end + 256))
	{
		struct crowd_place const *o = crowd_oldest();

		if (o && o != c && (unsigned long)(now - o->p.time) < 2 && o->k.slack < 0.f && (unsigned long)(now - o->made) < CROWD_YOUNG) return 0;
	}
	if (!slow && moved2 < 4.f) { float s = NEARBY_LEAD / __builtin_sqrtf(moved2); ax = (center->x - c->k.x) * s; ay = (center->y - c->k.y) * s; az = (center->z - c->k.z) * s; }		/* ahead of him */
	p->size = 0; p->level = NEARBY_LEVEL; p->x = middle.x; p->y = middle.y; p->z = middle.z; p->reach = radius + margin; p->bad = 1;
	if (!(__builtin_fabsf(p->x) < 2000.f && __builtin_fabsf(p->y) < 2000.f && __builtin_fabsf(p->z) < 2000.f && p->reach < 9.f)) return 0;
	large.center = &middle; l.m.p = p; l.m.data = &large; l.m.cluster = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; l.m.base = words; l.m.room = NEARBY_LONGEST;
	for (again = 0; again < 2 && p->bad; again++, margin *= .5f)		/* does not fit: once more with less around it */
	{
		middle.x = p->x = center->x + ax * margin; middle.y = p->y = center->y + ay * margin; middle.z = p->z = center->z + az * margin;
		large.radius = p->reach = radius + margin; p->bad = p->several = 0; l.m.seen = 0; l.m.first = NONE; l.m.at = 2;
		memset(l.at, 0, sizeof l.at); for (i = 0; i < 8; i++) l.near[i].surface = NONE;
		p->root = nearby_make_lean(&l, port_tree_start(p->x, p->y, p->z, p->reach), 0);
	}
	if (p->bad) { p->x = center->x; p->y = center->y; p->z = center->z; return 0; }		/* not tried again before he has moved */
	n = l.m.at + 7 & ~7;
	if (crowd_end + n > CROWD_ROOM) { while (crowd_in_way(crowd_end, CROWD_ROOM)) crowd_drop(); crowd_end = 0; }
	while (crowd_in_way(crowd_end, crowd_end + n) || crowd_count == CROWD_ROWS) crowd_drop();
	{ unsigned long *to = &nearby_words[0][0] + crowd_end; for (i = 0; i < n; i += 8) _mm_storeu_ps((float *)to + i, _mm_loadu_ps((float const *)words + i)), _mm_storeu_ps((float *)to + i + 4, _mm_loadu_ps((float const *)words + i + 4)); }
	i = (crowd_first + crowd_count++) % CROWD_ROWS; crowd_rows[i].place = c - crowd_places; crowd_rows[i].start = c->start = crowd_end; crowd_end += n; p->size = l.m.at; c->made = now;
	return 1;
}
/* the answer of the level's own tree, only good for exactly the same question */
static __attribute__((noinline)) void crowd_keep(struct kept_ground_kept *k, struct collision_bsp_test_sphere_result const *result)
{
	struct structure_leaf const *leaves = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; long *l = k->list; int i, j, n = 0; short clusters[8];

	if (result->surface_count + result->edge_count + result->vertex_count > KEPT_GROUND_LIST - (int)NUMBEROF(clusters)) return;
	for (i = 0; i < result->leaf_count; i++)		/* the first leaf of each cluster is enough */
	{
		short const cluster = leaves[result->leaf_indices[i] & LONG_MAX].cluster_index;

		for (j = 0; j < n && clusters[j] != cluster; j++) ;
		if (j < n) continue;
		if (n == NUMBEROF(clusters)) return;
		clusters[n++] = cluster; *l++ = result->leaf_indices[i];
	}
	k->leaves = n; k->surfaces = result->surface_count; k->edges = result->edge_count; k->vertices = result->vertex_count;
	for (i = 0; i < result->surface_count; i++) *l++ = result->surface_indices[i];
	for (i = 0; i < result->edge_count; i++) *l++ = result->edge_indices[i];
	for (i = 0; i < result->vertex_count; i++) *l++ = result->vertex_indices[i];
	k->slack = 0.f;
}
#ifdef CROWD_CHECK		/* for tests: stops when an answer is not the one of the level's own tree */
static void crowd_check(struct collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *center, real radius, struct collision_bsp_test_sphere_result const *result)
{
	static struct collision_bsp_test_sphere_result r; struct structure_leaf const *l = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; short a[256], b[256], c; int na = 0, nb = 0, j, k;

	collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, &r);
	if (r.surface_count != result->surface_count || r.edge_count != result->edge_count || r.vertex_count != result->vertex_count) __builtin_trap();
	if (memcmp(r.surface_indices, result->surface_indices, r.surface_count * 4) || memcmp(r.edge_indices, result->edge_indices, r.edge_count * 4) || memcmp(r.vertex_indices, result->vertex_indices, r.vertex_count * 4)) __builtin_trap();
	/* clusters in the order of their first leaf */
	for (k = 0; k < r.leaf_count; k++) { c = l[r.leaf_indices[k]].cluster_index; for (j = 0; j < na && a[j] != c; j++) ; if (j == na) a[na++] = c; }
	for (k = 0; k < result->leaf_count; k++) { c = l[result->leaf_indices[k]].cluster_index; for (j = 0; j < nb && b[j] != c; j++) ; if (j == nb) b[nb++] = c; }
	if (na != nb || memcmp(a, b, na * 2)) __builtin_trap();
}
#endif
static __attribute__((noinline)) boolean crowd_ground_test(struct collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *center, real radius, long key, struct collision_bsp_test_sphere_result *result)
{
	struct test_sphere_data data; struct crowd_place *c; long const now = game_time_get(); float x, y, z, slack, moved2; int seen, same, slow, i; unsigned long broken = 0;

	if (!CROWD_GROUND) { crowd_begin(-1); return collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result); }		/* back to the old form */
	if (nearby_form != CROWD_FORM) crowd_begin(CROWD_FORM);
	for (i = 0; i < 8; i++) broken |= crowd_broken[i] ^ ((unsigned long const *)breakable_surface_flags)[i];
	if (broken) crowd_surface_broke((unsigned long const *)breakable_surface_flags);
	c = &crowd_places[crowd_place_of[key & 255]];
	if (kept_ground_known(&c->k, key, center, radius, result)) { c->p.time = now; goto known; }
	if (c->p.key != key && !(c = crowd_find(key, now))) return collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result);
	c->p.time = now;
	x = center->x - c->k.x; y = center->y - c->k.y; z = center->z - c->k.z; moved2 = x * x + y * y + z * z;
	seen = c->k.key == key && c->k.level == NEARBY_LEVEL; same = seen && moved2 == 0.f && radius == c->k.radius; slow = seen && moved2 < 1e-4f;
	data.bsp = bsp; data.breakable_surface_count = breakable_surface_count; data.breakable_surface_flags = breakable_surface_flags; data.center = center; data.radius = radius; data.result = result; data.stack_depth = 0;
	data.level = TRUE; data.spheres = port_tree_surfaces;
	x = center->x - c->p.x; y = center->y - c->p.y; z = center->z - c->p.z; slack = c->p.reach - .02f - radius; i = c->p.level == NEARBY_LEVEL && slack > 0.f && x * x + y * y + z * z < slack * slack;		/* inside the larger sphere */
	if (!(i && c->p.size) && (!seen || same || i && c->p.bad || !crowd_new(c, &data, key, center, radius, now, slow, moved2)))
	{
		boolean const hit = collision_bsp_test_sphere(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result);

		c->k.x = center->x; c->k.y = center->y; c->k.z = center->z; c->k.radius = radius; c->k.key = key; c->k.level = NEARBY_LEVEL; c->k.slack = -1.f;
		if (same) crowd_keep(&c->k, result);
		return hit;
	}
	{	/* it is read nearly from start to end. The first word is read, not fetched ahead: a prefetch to a page that is not in the page table cache does nothing */
		unsigned long const *base = &nearby_words[0][0] + c->start; char const *w = (char const *)base, *end = w + (c->p.size * 4 < 384 ? c->p.size * 4 : 384);

		result->leaf_count = *(long const volatile *)w; for (w += 32; w < end; w += 32) _mm_prefetch(w, _MM_HINT_T0);
		result->leaf_count = 0; result->surface_count = 0; result->edge_count = 0; result->vertex_count = 0;
		nearby_walk(&c->p, base, &data, 1);
		if (same) crowd_keep(&c->k, result); else kept_ground_keep(&c->k, &c->p, base, key, &data);
	}
known:
#ifdef CROWD_CHECK
	crowd_check(bsp, breakable_surface_count, breakable_surface_flags, center, radius, result);
#endif
	return result->surface_count > 0 || result->edge_count > 0;
}
