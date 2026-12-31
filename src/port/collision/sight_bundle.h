/* several lines of sight at once. To see whether a character sees the player the game draws four lines: from the eye to the head, and to three points .1 beside and below it. Nearly always all four are
   free, or the first is not. Here one walk down the level's tree follows everything within `wide` of the line at its end, narrowing to nothing at its start: a cone in which all four lie. At each plane both sides are
   followed if any point of the cone could be on them, .002 more than that: far more than the walks of single lines can be wrong by rounding (some .0001). So this walk comes to every leaf that one of the four
   walks would come to. If it never comes to solid ground, none of the four meets the level. If it does, nothing is known, and the lines are asked one by one as before.
   leaves: at most BUNDLE_LEAVES, those reached. Each plane gets its own width: the points lie to both sides and below, not above. Returns how many, or 0: not known */
enum { BUNDLE_LEAVES = 96 };
#define BUNDLE_MORE .002f
int port_walk_bundle(real_point3d const *point, real_vector3d const *vector, real_vector3d const *beside, float wide, float length, int two_sided_stops, long *leaves)
{
	struct { unsigned long child; float t0, t1; } later[MAXIMUM_BSP3D_DEPTH * 2], *top = later; char const *tree = (char const *)port_tree; unsigned long child; int count = 0;
	__m128 const x = port_walk_two(point->x, vector->i), y = port_walk_two(point->y, vector->j), z = port_walk_two(point->z, vector->k), more = _mm_set1_ps(BUNDLE_MORE); float const bx = beside->i * wide, by = beside->j * wide; __m128 ends = port_walk_two(0.f, 1.f);

	if (!FAST_WALK || !FAST_WALK_TABLE || !port_tree_use(global_collision_bsp)) return 0;
	child = port_tree_start(point->x + vector->i * .5f, point->y + vector->j * .5f, point->z + vector->k * .5f, length * .5f + wide + .01f);
	for (;;)
	{
		while (!(child & PORT_TREE_LEAF))
		{
			struct port_tree_node const *n = (struct port_tree_node const *)(tree + child * 8); __m128 i, j, k, at, front, back, w0, w1; int out; float side, below, wf, wb;

			PORT_WALK_COUNT
			port_tree_fetch(n);
			i = _mm_load_ss(&n->i); j = _mm_load_ss(&n->j); k = _mm_load_ss(&n->k);
			i = _mm_mul_ps(_mm_shuffle_ps(i, i, 0), x); j = _mm_mul_ps(_mm_shuffle_ps(j, j, 0), y); k = _mm_mul_ps(_mm_shuffle_ps(k, k, 0), z);
			i = _mm_sub_ps(_mm_add_ps(_mm_add_ps(i, j), k), _mm_load_ss(&n->d));		/* distance of the start, the vector's part along the normal */
			at = _mm_add_ps(_mm_shuffle_ps(i, i, 0), _mm_mul_ps(_mm_shuffle_ps(i, i, 0x55), ends)); side = __builtin_fabsf(n->i * bx + n->j * by); below = n->k * wide; wf = -below > side ? -below : side; wb = below > side ? below : side; w0 = _mm_set1_ps(wf); w1 = _mm_set1_ps(wb);
			front = _mm_add_ps(at, _mm_add_ps(_mm_mul_ps(w0, ends), more)); back = _mm_sub_ps(at, _mm_add_ps(_mm_mul_ps(w1, ends), more));
			out = _mm_movemask_ps(_mm_movelh_ps(front, back));		/* bits 0, 1: behind even at the cone's front edge; 2, 3: behind at its back edge */
			if (!(out & 12)) { child = n->child[1] & PORT_TREE_CHILD; continue; }
			if ((out & 3) == 3) { child = n->child[0] & PORT_TREE_CHILD; continue; }
			{	/* where do the cone's edges cross the plane? A line along the plane gives no number: min and max then keep the old end */
				__m128 const slope = _mm_shuffle_ps(i, i, 0x55), t0 = ends, t1 = _mm_shuffle_ps(ends, ends, 0x55); __m128 up = _mm_add_ss(slope, w0), down = _mm_sub_ss(slope, w1), f0 = t0, f1 = t1, b0 = t0, b1 = t1, q;

				q = _mm_div_ps(_mm_unpacklo_ps(_mm_sub_ss(_mm_setzero_ps(), _mm_add_ss(i, more)), _mm_sub_ss(more, i)), _mm_unpacklo_ps(up, down));
				if (_mm_cvtss_f32(up) > 0.f) f0 = _mm_max_ss(q, f0); else f1 = _mm_min_ss(q, f1);
				q = _mm_shuffle_ps(q, q, 0x55);
				if (_mm_cvtss_f32(down) > 0.f) b1 = _mm_min_ss(q, b1); else b0 = _mm_max_ss(q, b0);
				if (top == later + NUMBEROF(later)) return 0;
				if (_mm_cvtss_f32(slope) > 0.f) { top->child = n->child[1]; _mm_store_ss(&top->t0, f0); _mm_store_ss(&top->t1, f1); child = n->child[0] & PORT_TREE_CHILD; ends = _mm_unpacklo_ps(b0, b1); }
				else { top->child = n->child[0]; _mm_store_ss(&top->t0, b0); _mm_store_ss(&top->t1, b1); child = n->child[1] & PORT_TREE_CHILD; ends = _mm_unpacklo_ps(f0, f1); }
				top++;
			}
		}
		if (child == PORT_TREE_SOLID || (child & PORT_TREE_TWO_SIDED && two_sided_stops) || count == BUNDLE_LEAVES) return 0;
		leaves[count++] = child & 0xffff;
		if (top == later) return count;
		--top; child = top->child & PORT_TREE_CHILD; ends = _mm_unpacklo_ps(_mm_load_ss(&top->t0), _mm_load_ss(&top->t1));
	}
}
