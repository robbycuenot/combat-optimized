/* a biped that stands (nearly) still asks for the same sphere of ground in every step: about half of all bipeds do, most of them creeping by less than .001. Here the answer of nearby_walk is kept
   together with how far the sphere may move before any answer on the way to it can change: every test on the way compares a distance with the radius (or a side with 0), and `slack` is the smallest
   distance by which any of them was decided, less a little for rounding. As long as the middle has moved and the radius has changed by less than that together, all tests answer the same, so the lists are
   the same, in the same order. For exactly the same sphere they are the same anyway.
   The tests, and why a movement of s changes what they compare by no more than s:
   - planes, and the direction of an entry (length up to 1.001, checked in nearby_make: 1.002 for the square): the distance to a plane;
   - corners: the distance to a point. Edges: the distance to a stretch. |a * a - r * r| / (3 * r) is never more than |a - r| for a up to 2 * r, and beyond that the difference is more than r;
   - "is the middle, moved onto the plane, inside the polygon": each side's sum divided by the side's length is the distance to a line in the projection, which only makes distances shorter.
     Outside: one side that says so with room to spare is enough. Inside: all of them.
   Not kept: anything with breakable surfaces (they change), with surfaces in a 2d tree of their own (rare), and answers that are too long.
   Only made when the biped has moved by less than .01 since it last asked, so walking ones pay nothing but the comparison. */
#ifndef KEPT_GROUND
#define KEPT_GROUND port_opt[O_kept_ground_answers]
#endif
enum { KEPT_GROUND_LIST = 34 };
struct kept_ground_kept { float x, y, z, radius, slack; unsigned long level; long key; short leaves, surfaces, edges, vertices; long list[KEPT_GROUND_LIST]; long unused; };		/* 176 bytes */
#define kept_ground_keeps ((struct kept_ground_kept *)(ground_room + NEARBY_PLACES * sizeof(struct nearby_place)))
#define KEPT_GROUND_LESS(a) { float a_ = (a); if (!(a_ >= slack)) slack = a_; }

/* the smallest margin of collision_surface_test_sphere; below 0: do not keep */
static float kept_ground_surface_slack(struct test_sphere_data const *data, long surface_index, float slack)
{
	struct collision_bsp const *bsp = data->bsp; struct collision_surface const *surface = COL_SURF(&bsp->surfaces, surface_index); long e = COL_SURF_EDGE(surface); int found = 0, count = 0;
	float const x = data->center->x, y = data->center->y, z = data->center->z, r = data->radius, r2 = r * r, per = 1.f / (3.f * r); float inside = 1e9f, outside = 0.f;

	if (TEST_FLAG(COL_SURF_FLAGS(surface), _collision_surface_breakable_bit) && !CROWD_GROUND) return -1.f;
	do
	{
		struct collision_edge const *edge = COL_EDGE(&bsp->edges, e); int side = COL_EDGE_SURFACE(edge, 1) == surface_index;
		real_point3d const *a = &((struct collision_vertex const *)bsp->vertices.address + COL_EDGE_VERTEX(edge, side))->point, *b = &((struct collision_vertex const *)bsp->vertices.address + COL_EDGE_VERTEX(edge, !side))->point;
		float ax = x - a->x, ay = y - a->y, az = z - a->z, ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z, l = ux * ux + uy * uy + uz * uz, t = ax * ux + ay * uy + az * uz, d = ax * ax + ay * ay + az * az, m, off; real_point2d p, q;

		if (++count > 16 || !(l > 1e-6f)) return -1.f;
		m = __builtin_fabsf(d - r2) * per; KEPT_GROUND_LESS(m < r ? m : r); found |= d <= r2;		/* the corner */
		off = (l + d) * 2e-6f;
		t = t <= 0.f ? 0.f : t >= l ? 1.f : t / l; ax -= ux * t; ay -= uy * t; az -= uz * t; d = ax * ax + ay * ay + az * az;
		m = __builtin_fabsf(d - r2) * per; m = (m < r ? m : r) - off * per; KEPT_GROUND_LESS(m); found |= d < r2;		/* the edge. The game's own sum for it is less exact for long ones */
		project_point3d(a, data->projection_axis, data->projection_sign, &p); project_point3d(b, data->projection_axis, data->projection_sign, &q);
		{
			float vx = q.x - p.x, vy = q.y - p.y, s = vx * vx + vy * vy, c = (p.x - data->center2d.x) * (q.y - data->center2d.y) - (p.y - data->center2d.y) * (q.x - data->center2d.x);

			if (!(s > 1e-6f)) return -1.f;
			c /= __builtin_sqrtf(s); if (c < inside) inside = c; if (-c > outside) outside = -c;
		}
		e = COL_EDGE_EDGE(edge, side);
	}
	while (e != COL_SURF_EDGE(surface));
	if (!found) KEPT_GROUND_LESS(inside >= 0.f ? inside : outside);
	return slack;
}
/* nearby_open with the margins */
static int kept_ground_open(unsigned long child, float x, float y, float z, float radius, float *least)
{
	float slack = *least; int open = 0;

	while (!(child & PORT_TREE_LEAF))
	{
		struct port_tree_node const *n = (struct port_tree_node const *)((char const *)port_tree + child * 8); float d = n->i * x + n->j * y + n->k * z - n->d;

		KEPT_GROUND_LESS(__builtin_fabsf(__builtin_fabsf(d) - radius));
		if (__builtin_fabsf(d) < radius) { *least = slack; open = kept_ground_open(n->child[0] & PORT_TREE_CHILD, x, y, z, radius, least); slack = *least; if (open) return 1; child = n->child[1] & PORT_TREE_CHILD; }
		else child = n->child[d > -radius] & PORT_TREE_CHILD;
	}
	*least = slack;
	return child != PORT_TREE_SOLID;
}
/* nearby_walk once more, only for the margins */
static __attribute__((noinline)) float kept_ground_slack(struct nearby_place const *p, unsigned long const *base, struct test_sphere_data *data)
{
	short later[MAXIMUM_BSP3D_DEPTH + 1]; int top = 0, child = p->root; float const x = data->center->x, y = data->center->y, z = data->center->z, radius = data->radius; float slack; long seen[8]; int known = 0; int const lean = LEAN_GROUND;

	{	/* never further than the larger sphere the place was made for */
		float a = x - p->x, b = y - p->y, c = z - p->z;

		slack = p->reach - .02f - radius - __builtin_sqrtf(a * a + b * b + c * c); if (!(slack >= 0.f && radius > .001f)) return -1.f; if (slack > .2f) slack = .2f;
	}
	for (;;)
	{
		while (child >= 0 && child != NEARBY_SOLID)
		{
			struct nearby_node const *n = NEARBY_AT(base, child, nearby_node const); float d = n->i * x + n->j * y + n->k * z - n->d;

			KEPT_GROUND_LESS(__builtin_fabsf(__builtin_fabsf(d) - radius));
			if (__builtin_fabsf(d) < radius) { later[top++] = n->child[1]; child = n->child[0]; }
			else child = n->child[d > -radius];
		}
		if (child < 0)
		{
			struct nearby_leaf const *leaf = NEARBY_AT(base, ~child, nearby_leaf const); struct nearby_entry const *e = (struct nearby_entry const *)((char const *)leaf + NEARBY_LEAF_SIZE), *end = (struct nearby_entry const *)((char const *)e + NEARBY_LEAF_COUNT(leaf) * NEARBY_ENTRY_SIZE);

			{	/* the leaves, as there */
				struct structure_leaf const *cluster = (struct structure_leaf const *)global_structure_bsp_get()->leaves.address; int i = 0, there = known;

				if (known && p->several) { for (i = 0; i < known && cluster[seen[i]].cluster_index != cluster[NEARBY_LEAF_LEAF(leaf)].cluster_index; i++) ; there = i < known; }
				if (!there && (!NEARBY_LEAF_MIXED(leaf) || kept_ground_open(NEARBY_LEAF_MIXED(leaf) - 1, x, y, z, radius, &slack))) { if (known == NUMBEROF(seen)) return -1.f; seen[known++] = NEARBY_LEAF_LEAF(leaf); }
			}
			for (; e < end; e = NEARBY_ENTRY_NEXT(e))
			{
				struct nearby_node const *n; float d = e->i * x + e->j * y + e->k * z - (e->d + radius); real_plane3d const *plane; real_point3d on;

				KEPT_GROUND_LESS(__builtin_fabsf(d)); if (d > 0.f) continue;
				n = NEARBY_AT(base, NEARBY_ENTRY_NODE(e), nearby_node const); d = n->i * x + n->j * y + n->k * z - n->d; plane = (real_plane3d const *)&n->i;
				KEPT_GROUND_LESS(__builtin_fabsf(__builtin_fabsf(d) - radius)); if (!(__builtin_fabsf(d) < radius)) continue;
				if (!(NEARBY_ENTRY_ROOT(e) & LONG_MIN)) return -1.f;
				point_from_line3d(data->center, &plane->n, -d, &on);
				data->projection_axis = projection_from_vector3d(&plane->n);
				data->projection_sign = projection_sign_from_vector3d(&plane->n, data->projection_axis) != NEARBY_ENTRY_BACK(e);
				project_point3d(&on, data->projection_axis, data->projection_sign, &data->center2d);
				slack = kept_ground_surface_slack(data, NEARBY_ENTRY_ROOT(e) & LONG_MAX, slack);
			}
		}
		if (slack < 0.f) return slack;		/* not to be kept */
		if (!top) return slack;
		child = later[--top];
	}
}
/* is the answer known? */
static __forceinline int kept_ground_known(struct kept_ground_kept const *k, long key, real_point3d const *center, real radius, struct collision_bsp_test_sphere_result *result)
{
	float x, y, z, r, s; long const *l; int i, n;

	if (k->key != key || k->level != NEARBY_LEVEL || k->slack < 0.f) return 0;
	x = center->x - k->x; y = center->y - k->y; z = center->z - k->z; r = __builtin_fabsf(radius - k->radius); s = k->slack - r;
	if (!(s > 0.f && x * x + y * y + z * z < s * s) && !(x == 0.f && y == 0.f && z == 0.f && r == 0.f)) return 0;
	l = k->list;
	for (i = 0, n = result->leaf_count = k->leaves; i < n; i++) result->leaf_indices[i] = *l++;
	for (i = 0, n = result->surface_count = k->surfaces; i < n; i++) result->surface_indices[i] = *l++;
	for (i = 0, n = result->edge_count = k->edges; i < n; i++) result->edge_indices[i] = *l++;
	for (i = 0, n = result->vertex_count = k->vertices; i < n; i++) result->vertex_indices[i] = *l++;
	return 1;
}
/* after a walk */
static __forceinline void kept_ground_keep(struct kept_ground_kept *k, struct nearby_place const *p, unsigned long const *base, long key, struct test_sphere_data *data)
{
	struct collision_bsp_test_sphere_result const *result = data->result; float x = data->center->x - k->x, y = data->center->y - k->y, z = data->center->z - k->z; int slow = k->key == key && k->level == NEARBY_LEVEL && x * x + y * y + z * z < 1e-4f; long *l; int i;

	k->x = data->center->x; k->y = data->center->y; k->z = data->center->z; k->radius = data->radius; k->key = key; k->level = NEARBY_LEVEL; k->slack = -1.f;
	if (!slow || result->leaf_count + result->surface_count + result->edge_count + result->vertex_count > KEPT_GROUND_LIST) return;
	k->slack = kept_ground_slack(p, base, data); if (!(k->slack >= 0.f)) { k->slack = -1.f; return; }
	k->slack -= k->slack * .005f + 2e-4f + 2e-6f * (__builtin_fabsf(k->x) + __builtin_fabsf(k->y) + __builtin_fabsf(k->z)); if (k->slack < 0.f) k->slack = 0.f;		/* rounding: some eight times what the sums for a plane can be off */
	l = k->list; k->leaves = result->leaf_count; k->surfaces = result->surface_count; k->edges = result->edge_count; k->vertices = result->vertex_count;
	for (i = 0; i < result->leaf_count; i++) *l++ = result->leaf_indices[i];
	for (i = 0; i < result->surface_count; i++) *l++ = result->surface_indices[i];
	for (i = 0; i < result->edge_count; i++) *l++ = result->edge_indices[i];
	for (i = 0; i < result->vertex_count; i++) *l++ = result->vertex_indices[i];
}
