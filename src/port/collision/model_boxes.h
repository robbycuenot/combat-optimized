/* objects' collision models: a box around everything solid in each part of a model, made when a level is loaded. Of the parts a line or a sphere is tested with, three of four are nowhere near it (the
   object's bounding sphere is much larger than its parts), but each cost a turned matrix, four or five lines of tag data and a walk down a tree to find that out.
   The box: a line can only hit something where it goes into or out of solid ground, or through a surface (tested with the surface's own edges). So it holds every solid cell of the tree, computed with
   all planes moved .002 outwards so that no rounding can lead a line into a cell it does not contain, and all corners of the surfaces. It is taken .06 larger again when used. A model with a part that
   cannot be bounded that way (solid without end, thin surfaces where the edge test itself could round wrongly) gets no box for that part: always the full test. */
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0
#endif
#define FAST_WALK (PORT_OFFCHECK || port_opt[O_fast_tree_walk])
struct port_part_box { short node, region; unsigned char permutation, last, sphere, unused; float middle[3], half[3]; };
static struct collision_bsp const *kept_ground_trees[512];		/* for each box its tree: found through three other lines of memory before */
struct port_model_boxes { struct collision_model const *model; short first, count; };
enum { PORT_BOXES = 512, PORT_BOX_MODELS = 128 };
static struct port_part_box port_boxes[PORT_BOXES] __attribute__((aligned(32))); static struct port_model_boxes port_box_models[PORT_BOX_MODELS]; static int port_boxes_used;
extern int port_collision_regular(struct collision_bsp const *bsp);		/* collision_bsp.c */

/* a convex cell: its sides as polygons */
enum { PORT_CELL_SIDES = 32, PORT_CELL_CORNERS = 16 };
struct port_cell { int sides; int corners[PORT_CELL_SIDES]; double p[PORT_CELL_SIDES][PORT_CELL_CORNERS][3]; };

/* cut the cell: keep where side * (n.p - d) >= -.002. 0: nothing left, -1: too many sides */
static int port_cell_cut(struct port_cell *c, real_plane3d const *plane, int side)
{
	double cut[PORT_CELL_CORNERS * 2][4], new_side[PORT_CELL_CORNERS][3]; int cuts = 0, sides = 0, s, i, k, q; double sign = side ? 1. : -1.;

	for (s = 0; s < c->sides; s++)
	{
		int n = c->corners[s], m = 0; double out[PORT_CELL_CORNERS * 2][3], d[PORT_CELL_CORNERS];

		for (i = 0; i < n; i++) d[i] = sign * (c->p[s][i][0] * plane->n.i + c->p[s][i][1] * plane->n.j + c->p[s][i][2] * plane->n.k - plane->d) + .002;
		for (i = 0; i < n; i++)
		{
			int j = i + 1 == n ? 0 : i + 1;

			if (d[i] >= 0) { for (k = 0; k < 3; k++) out[m][k] = c->p[s][i][k]; m++; }
			if ((d[i] >= 0) != (d[j] >= 0))
			{
				double t = d[i] / (d[i] - d[j]);

				if (cuts == PORT_CELL_CORNERS * 2) return -1;
				for (k = 0; k < 3; k++) cut[cuts][k] = out[m][k] = c->p[s][i][k] + t * (c->p[s][j][k] - c->p[s][i][k]);
				m++; cuts++;
			}
		}
		if (m > PORT_CELL_CORNERS) return -1;
		if (m > 2) { for (i = 0; i < m; i++) for (k = 0; k < 3; k++) c->p[sides][i][k] = out[i][k]; c->corners[sides++] = m; }
	}
	c->sides = sides;
	if (cuts > 2)		/* the new side: the cut points, each there twice, in order around their middle */
	{
		double m[3] = { 0, 0, 0 }, u[3], v[3], n[3] = { plane->n.i, plane->n.j, plane->n.k }, l;

		for (i = 0; i < cuts; i++) for (k = 0; k < 3; k++) m[k] += cut[i][k] / cuts;
		if (n[0] * n[0] + n[1] * n[1] > .01) { u[0] = n[1]; u[1] = -n[0]; u[2] = 0; } else { u[0] = 0; u[1] = n[2]; u[2] = -n[1]; }
		v[0] = n[1] * u[2] - n[2] * u[1]; v[1] = n[2] * u[0] - n[0] * u[2]; v[2] = n[0] * u[1] - n[1] * u[0];
		for (i = 0; i < cuts; i++)
		{
			double a = 0, b = 0;

			for (k = 0; k < 3; k++) { a += (cut[i][k] - m[k]) * u[k]; b += (cut[i][k] - m[k]) * v[k]; }
			l = (a < 0 ? -a : a) + (b < 0 ? -b : b); a = l > 0 ? a / l : 0; cut[i][3] = b < 0 ? 3 + a : 1 - a;
		}
		for (i = 1; i < cuts; i++) for (q = i; q > 0 && cut[q - 1][3] > cut[q][3]; q--) for (k = 0; k < 4; k++) { l = cut[q][k]; cut[q][k] = cut[q - 1][k]; cut[q - 1][k] = l; }
		for (i = q = 0; i < cuts; i++)
		{
			double x = q ? cut[i][0] - new_side[q - 1][0] : 1, y = q ? cut[i][1] - new_side[q - 1][1] : 1, z = q ? cut[i][2] - new_side[q - 1][2] : 1;

			if (x * x + y * y + z * z < 1e-18) continue;
			if (q == PORT_CELL_CORNERS) return -1;
			for (k = 0; k < 3; k++) new_side[q][k] = cut[i][k];
			q++;
		}
		if (q > 2)
		{
			if (c->sides == PORT_CELL_SIDES) return -1;
			for (i = 0; i < q; i++) for (k = 0; k < 3; k++) c->p[c->sides][i][k] = new_side[i][k];
			c->corners[c->sides++] = q;
		}
	}
	return c->sides > 0;
}
/* the box of one part; 0: no box possible */
static int port_box_make(struct collision_bsp const *bsp, struct port_part_box *box)
{
	static struct port_cell cell;		/* 12 KB would be much for the stack */
	enum { FAR_AWAY = 64 };
	double low[3] = { 1e9, 1e9, 1e9 }, high[3] = { -1e9, -1e9, -1e9 }; long path[MAXIMUM_BSP3D_DEPTH], next[MAXIMUM_BSP3D_DEPTH]; int depth = 0, i, j, k, semi = 0;
	void const *nodes = bsp->bsp3d.nodes.address; long const count = bsp->bsp3d.nodes.count;

	for (i = 0; i < bsp->leaves.count; i++) semi |= TEST_FLAG(COL_LEAF_FLAGS(COL_LEAF(&bsp->leaves, i)), _collision_leaf_contains_two_sided_bit);
	box->sphere = port_collision_regular(bsp);
	if (semi && !box->sphere) return 0;
	path[0] = 0; next[0] = 0; depth = 1;
	while (depth)
	{
		long child;

		if (next[depth - 1] == 2) { depth--; continue; }
		child = COL_NODE_CHILD(COL_NODE_AT(nodes, path[depth - 1]), next[depth - 1]); next[depth - 1]++;
		if (child >= 0)
		{
			if (depth == MAXIMUM_BSP3D_DEPTH || child >= count) return 0;
			path[depth] = child; next[depth++] = 0;
		}
		else if (child == NONE)
		{
			static unsigned char const corner[6][4] = { { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 } }; int left = 1;

			cell.sides = 6;
			for (i = 0; i < 6; i++) { cell.corners[i] = 4; for (j = 0; j < 4; j++) for (k = 0; k < 3; k++) cell.p[i][j][k] = corner[i][j] >> k & 1 ? FAR_AWAY : -FAR_AWAY; }
			for (i = 0; i < depth && left > 0; i++) left = port_cell_cut(&cell, (real_plane3d const *)bsp->bsp3d.planes.address + COL_NODE_PLANE(COL_NODE_AT(nodes, path[i])), next[i] - 1);
			if (left < 0) return 0;
			if (left) for (i = 0; i < cell.sides; i++) for (j = 0; j < cell.corners[i]; j++) for (k = 0; k < 3; k++) { if (cell.p[i][j][k] < low[k]) low[k] = cell.p[i][j][k]; if (cell.p[i][j][k] > high[k]) high[k] = cell.p[i][j][k]; }
		}
	}
	for (i = 0; i < bsp->vertices.count; i++) for (k = 0; k < 3; k++) { float v = ((struct collision_vertex const *)bsp->vertices.address)[i].point.n[k]; if (v < low[k]) low[k] = v; if (v > high[k]) high[k] = v; }
	for (k = 0; k < 3; k++)
	{
		if (low[k] > high[k]) low[k] = high[k] = 0;		/* nothing solid, no surface: nothing to hit */
		if (!(low[k] > -FAR_AWAY + 1) || !(high[k] < FAR_AWAY - 1)) return 0;
		box->middle[k] = (low[k] + high[k]) * .5; box->half[k] = (high[k] - low[k]) * .5 + .06;
	}
	return 1;
}
void port_model_boxes_forget(void) { memset(port_box_models, 0, sizeof port_box_models); port_boxes_used = 0; }
static __attribute__((noinline)) struct port_model_boxes *port_model_boxes_make(struct collision_model const *model, struct port_model_boxes *m)
{
	int first = port_boxes_used; short node, permutation;

	m->model = model; m->count = -1;
	for (node = 0; node < model->nodes.count; node++)
	{
		struct collision_node const *n = TAG_BLOCK_GET_ELEMENT(&model->nodes, node, struct collision_node);

		if (n->region_index == NONE) continue;
		if (n->bsps.count > 255) { port_boxes_used = first; return m; }
		for (permutation = 0; permutation < n->bsps.count; permutation++)
		{
			struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&n->bsps, permutation, struct collision_bsp); struct port_part_box *b = &port_boxes[port_boxes_used];

			if (bsp->bsp3d.nodes.count <= 0) continue;
			if (port_boxes_used == PORT_BOXES) { port_boxes_used = first; return m; }		/* no room: the old way */
			kept_ground_trees[port_boxes_used] = bsp;
			port_boxes_used++; b->node = node; b->region = n->region_index; b->permutation = permutation; b->last = n->bsps.count - 1;
			if (!port_box_make(bsp, b)) { b->sphere = 0; b->middle[0] = b->middle[1] = b->middle[2] = 0; b->half[0] = b->half[1] = b->half[2] = 1e30f; }
		}
	}
	m->first = first; m->count = port_boxes_used - first;
	return m;
}
void port_model_boxes_level(void);
static __forceinline struct port_model_boxes *port_model_boxes_get(struct collision_model const *model)
{
	unsigned i = (unsigned long)model * 2654435761ul >> 25, tries = 8;

#if PORT_OFFCHECK		/* the frozen game has its level already: all at once at the first use, as while loading */
	static int made; if (!made) { made = 1; port_model_boxes_level(); }
#endif
	for (; tries--; i = (i + 1) & (PORT_BOX_MODELS - 1))
	{
		if (port_box_models[i].model == model) return &port_box_models[i];
		if (!port_box_models[i].model) return port_model_boxes_make(model, &port_box_models[i]);
	}
	return 0;
}
/* while a level is loaded (structures.c): all models at once */
void port_model_boxes_level(void)
{
	struct tag_iterator iterator; long index;

	port_model_boxes_forget(); tag_iterator_new(&iterator, 'coll');
	while ((index = tag_iterator_next(&iterator)) != NONE) port_model_boxes_get(collision_model_definition_get(index));
}
/* the point seen from the part */
static __forceinline void port_box_local(real_matrix4x3 const *m, float per, real_vector3d const *d, float *q)
{
	q[0] = (d->i * m->forward.i + d->j * m->forward.j + d->k * m->forward.k) * per; q[1] = (d->i * m->left.i + d->j * m->left.j + d->k * m->left.k) * per; q[2] = (d->i * m->up.i + d->j * m->up.j + d->k * m->up.k) * per;
}
#define PORT_ABS(x) __builtin_fabsf(x)
/* the tree of a box; its first nodes and planes are on their way while the line or sphere is turned into its space */
#ifndef KEPT_GROUND_TREE
#define KEPT_GROUND_TREE 2
#endif
static __forceinline struct collision_bsp *kept_ground_tree(struct collision_model_instance const *instance, struct port_part_box const *b)
{
	struct collision_bsp *bsp = (struct collision_bsp *)kept_ground_trees[b - port_boxes]; char const *nodes, *planes; int i;

	if (!bsp) kept_ground_trees[b - port_boxes] = bsp = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, b->node, struct collision_node)->bsps, b->permutation, struct collision_bsp);
	nodes = (char const *)bsp->bsp3d.nodes.address; planes = (char const *)bsp->bsp3d.planes.address;

	for (i = 0; i < KEPT_GROUND_TREE; i++) { _mm_prefetch(nodes + i * 32, _MM_HINT_T0); _mm_prefetch(planes + i * 32, _MM_HINT_T0); }
	return bsp;
}
/* collision_model_test_vector */
static boolean port_model_test_vector(struct collision_model_instance const *instance, unsigned long flags, real_point3d const *point, real_vector3d const *vector, struct collision_model_test_vector_result *result)
{
	struct port_model_boxes const *boxes = FAST_WALK ? port_model_boxes_get(instance->model) : 0; struct port_part_box const *b, *end; boolean hit = FALSE; real_vector3d half; real_point3d middle;

	if (!boxes || boxes->count < 0) return collision_model_test_vector(instance, flags, point, vector, result);
	result->bsp_result.t = FLT_MAX;
	half.i = vector->i * .5f; half.j = vector->j * .5f; half.k = vector->k * .5f; middle.x = point->x + half.i; middle.y = point->y + half.j; middle.z = point->z + half.k;
	for (b = &port_boxes[boxes->first], end = b + boxes->count; b < end; b++)
	{
		int permutation = instance->region_permutation_indices[b->region]; real_matrix4x3 const *matrix = &instance->matrices[b->node];

		if (MIN(permutation, b->last) != b->permutation) continue;
		if (b->half[0] < 1e29f && matrix->scale > .01f)
		{
			float per = matrix->scale == 1.f ? 1.f : 1.f / matrix->scale, c[3], h[3], a[3]; real_vector3d d;

			/* the middle of the line and half of it, from the box's middle; then the usual test of a box and a line: is there a direction in which they are apart? (when a number is not one: no) */
			d.i = middle.x - matrix->position.x; d.j = middle.y - matrix->position.y; d.k = middle.z - matrix->position.z;
			port_box_local(matrix, per, &d, c); port_box_local(matrix, per, &half, h);
			c[0] -= b->middle[0]; c[1] -= b->middle[1]; c[2] -= b->middle[2]; a[0] = PORT_ABS(h[0]); a[1] = PORT_ABS(h[1]); a[2] = PORT_ABS(h[2]);
			if (a[0] + a[1] + a[2] < 2000.f && PORT_ABS(c[0]) + PORT_ABS(c[1]) + PORT_ABS(c[2]) < 2000.f && (
				PORT_ABS(c[0]) > b->half[0] + a[0] || PORT_ABS(c[1]) > b->half[1] + a[1] || PORT_ABS(c[2]) > b->half[2] + a[2] ||
				PORT_ABS(c[1] * h[2] - c[2] * h[1]) > b->half[1] * a[2] + b->half[2] * a[1] ||
				PORT_ABS(c[2] * h[0] - c[0] * h[2]) > b->half[0] * a[2] + b->half[2] * a[0] ||
				PORT_ABS(c[0] * h[1] - c[1] * h[0]) > b->half[0] * a[1] + b->half[1] * a[0]))
			{
#if FAST_WALK_PROVE
				real_matrix4x3 i; real_point3d p; real_vector3d v; struct collision_bsp_test_vector_result r; matrix4x3_inverse(matrix, &i); matrix4x3_transform_point(&i, point, &p); matrix4x3_transform_vector(&i, vector, &v);
				if (collision_bsp_test_vector(flags, TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, b->node, struct collision_node)->bsps, b->permutation, struct collision_bsp), 0, NULL, &p, &v, FLT_MAX, &r)) __builtin_trap();
#endif
				continue;
			}
		}
		{
			struct collision_bsp *bsp = KEPT_GROUND & 2 ? kept_ground_tree(instance, b) : TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, b->node, struct collision_node)->bsps, b->permutation, struct collision_bsp);
			real_matrix4x3 inverse; real_point3d p; real_vector3d v;

			matrix4x3_inverse(matrix, &inverse); matrix4x3_transform_point(&inverse, point, &p); matrix4x3_transform_vector(&inverse, vector, &v);
			if (collision_bsp_test_vector(flags, bsp, 0, NULL, &p, &v, result->bsp_result.t, &result->bsp_result))
			{
				result->node_index = b->node; result->region_index = b->region; result->bsp_index = b->permutation; hit = TRUE;
			}
		}
	}
	return hit;
}
/* collision_model_get_features_in_sphere */
static void port_model_get_features_in_sphere(struct collision_model_instance const *instance, real_point3d const *center, real radius, real height, real width, struct collision_feature_list *features)
{
	struct port_model_boxes const *boxes = FAST_WALK ? port_model_boxes_get(instance->model) : 0; struct port_part_box const *b, *end;

	if (!boxes || boxes->count < 0) { collision_model_get_features_in_sphere(instance, center, radius, height, width, features); return; }
	for (b = &port_boxes[boxes->first], end = b + boxes->count; b < end; b++)
	{
		int permutation = instance->region_permutation_indices[b->region]; real_matrix4x3 const *matrix = &instance->matrices[b->node];

		if (MIN(permutation, b->last) != b->permutation) continue;
		if (b->sphere && matrix->scale > .01f)
		{
			float per = matrix->scale == 1.f ? 1.f : 1.f / matrix->scale, c[3], r = radius * per + .02f; real_vector3d d;

			d.i = center->x - matrix->position.x; d.j = center->y - matrix->position.y; d.k = center->z - matrix->position.z; port_box_local(matrix, per, &d, c);
			c[0] = PORT_ABS(c[0] - b->middle[0]) - b->half[0]; c[1] = PORT_ABS(c[1] - b->middle[1]) - b->half[1]; c[2] = PORT_ABS(c[2] - b->middle[2]) - b->half[2];
			if (c[0] + c[1] + c[2] < 2000.f)
			{
				c[0] = c[0] > 0.f ? c[0] : 0.f; c[1] = c[1] > 0.f ? c[1] : 0.f; c[2] = c[2] > 0.f ? c[2] : 0.f;
				if (c[0] * c[0] + c[1] * c[1] + c[2] * c[2] > r * r) continue;
			}
		}
		{
			struct collision_bsp *bsp = KEPT_GROUND & 2 ? kept_ground_tree(instance, b) : TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, b->node, struct collision_node)->bsps, b->permutation, struct collision_bsp);
			real_matrix4x3 inverse; real_point3d p; struct collision_bsp_test_sphere_result result;

			matrix4x3_inverse(matrix, &inverse); matrix4x3_transform_point(&inverse, center, &p);
			if (collision_bsp_test_sphere(bsp, 0, 0, &p, inverse.scale * radius, &result))
			{
				collision_bsp_get_features_in_sphere(bsp, &result, matrix, height, width, instance->object_index, features);
			}
		}
	}
}
