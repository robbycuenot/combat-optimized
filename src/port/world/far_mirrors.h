/* options far_mirrors, plain_mirrors: reflections on bumpy walls in a quicker way where the wall is far enough away (gentle_bumps.h says from which detail level of its bump map on).
   The triangles of a material are sorted into near and far ones, and drawn in two goes. Each dot is still drawn once, by the same comparison of depth.
   Which detail level the chip reads: that of the dots of the bump map which lie side by side in one dot of the screen. At depth z a dot of the screen covers at least z * p units of the
   wall (p: its size at depth 1), and on a slanting wall whose plane passes the eye at distance h at least z * z * p / h in one direction, of which the larger of the two sides of the
   dot gets at least 1 / root 2. Both grow with z, so the nearest point of the triangle decides. Part of structures/structure_render.c */
extern int port_mirror_way;
extern boolean port_mirror_ways(struct shader const *shader, short permutation, int *near_way, int *far_way, int *level, float *size);
enum { FAR_KEPT = 512, FAR_LOOKED = 64 };
static struct far_kept { struct structure_material const *material; float dots; } far_kept[FAR_KEPT];
__attribute__((used)) long port_mirrors_near, port_mirrors_far, port_mirrors_split;		/* triangles of the materials that change, and how many of those had both; counted on */

/* dots of the bump map for one unit of the wall, in the direction that has fewest; of 64 triangles all but the four lowest have more */
static __attribute__((noinline)) float far_dots(struct surface_run const *run, float const *size)
{
	struct structure_material const *material = run->material; struct structure_surface const *s = (struct structure_surface const *)global_structure_bsp_get()->surfaces.address + material->first_surface_index;
	struct lamp_corner const *v, *c[3]; float low[5]; long i, k, n = material->surface_count, step = n > FAR_LOOKED ? n / FAR_LOOKED : 1, looked = 0;

	if (!material->vertices.hardware_format || material->vertices.type != _rasterizer_vertex_type_environment_compressed) return 0.f;
	v = (struct lamp_corner const *)(0x80000000 | ((unsigned long const *)material->vertices.hardware_format)[1]);
	for (i = 0; i < 5; i++) low[i] = 1e30f;
	for (i = 0; i < n && looked < FAR_LOOKED; i += step)
	{
		float a[3], b[3], aa, ab, bb, ua, ub, va, vb, area, xx, xy, yy, sum, det, f; 
		for (k = 0; k < 3; k++) c[k] = v + s[i].vertex_indices[k];
		for (k = 0; k < 3; k++) { a[k] = (&c[1]->position.x)[k] - (&c[0]->position.x)[k]; b[k] = (&c[2]->position.x)[k] - (&c[0]->position.x)[k]; }
		aa = a[0]*a[0] + a[1]*a[1] + a[2]*a[2]; ab = a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; bb = b[0]*b[0] + b[1]*b[1] + b[2]*b[2]; area = aa * bb - ab * ab;
		if (area < 1e-8f) continue;
		ua = (c[1]->texcoord.x - c[0]->texcoord.x) * size[0]; ub = (c[2]->texcoord.x - c[0]->texcoord.x) * size[0]; va = (c[1]->texcoord.y - c[0]->texcoord.y) * size[1]; vb = (c[2]->texcoord.y - c[0]->texcoord.y) * size[1];
		/* the lengths of the gradients of both coordinates, and how they lie to each other */
		xx = (ua*ua*bb - 2.f*ua*ub*ab + ub*ub*aa) / area; yy = (va*va*bb - 2.f*va*vb*ab + vb*vb*aa) / area; xy = (ua*va*bb - (ua*vb + ub*va)*ab + ub*vb*aa) / area;
		sum = xx + yy; det = xx * yy - xy * xy; f = sum * sum - 4.f * det; f = (sum - square_root(MAX(f, 0.f))) * .5f;		/* square of the smaller singular value */
		f = square_root(MAX(f, 0.f)); looked++;
		for (k = 4; k > 0 && low[k - 1] > f; k--) low[k] = low[k - 1];
		if (low[k] > f) low[k] = f;
	}
	return looked < 1 ? 0.f : low[MIN(looked >> 4, 4)];
}
/* the visible triangles of a run into its own list: near ones from the front, far ones from the back. How many are near, NONE: not all were found */
static __attribute__((noinline)) long far_sort(struct surface_run const *run, float dots, struct rasterizer_triangle *list)
{
	struct structure_surface const *surfaces = (struct structure_surface const *)global_structure_bsp_get()->surfaces.address; struct lamp_walk adding; struct lamp_four four;
	long some[64], count = 0, first = run->material->first_surface_index, end = run->end_surface_index, word, last = (end - 1) >> LONG_BITS_BITS, i, nears = 0, fars = run->triangle_count; int in, k, n, far_ones;
	real_vector3d const *f = &render.camera.forward; real_point3d const *p = &render.camera.position;
	__m128 const fx = _mm_set1_ps(f->i), fy = _mm_set1_ps(f->j), fz = _mm_set1_ps(f->k), px = _mm_set1_ps(p->x), py = _mm_set1_ps(p->y), pz = _mm_set1_ps(p->z), zero = _mm_setzero_ps(), one = _mm_set1_ps(1.f), much = _mm_set1_ps(dots);

	lamp_walk_set(&adding);
	for (word = first >> LONG_BITS_BITS; word <= last + 1; word++)
	{
		unsigned long bits = word <= last ? render.environment_surface_flags[word] : 0;
		if (word == first >> LONG_BITS_BITS) bits &= ~0ul << (first & LONG_BITS - 1);
		if (word == last && end & LONG_BITS - 1) bits &= (1ul << (end & LONG_BITS - 1)) - 1;
		if (count > 32 || word > last)
		{
			if (nears + count > fars) return NONE;
			for (i = 0; (in = lamp_fill(&adding, some, i, count, &four)); i += 4)
			{
				__m128 along = _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_sub_ps(four.c[0], px), fx), _mm_mul_ps(_mm_sub_ps(four.c[1], py), fy)), _mm_mul_ps(_mm_sub_ps(four.c[2], pz), fz));
				__m128 facing = _mm_add_ps(_mm_add_ps(_mm_mul_ps(four.n[0], fx), _mm_mul_ps(four.n[1], fy)), _mm_mul_ps(four.n[2], fz));
				__m128 h = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(four.n[0], px), _mm_mul_ps(four.n[1], py)), _mm_mul_ps(four.n[2], pz)), four.d);
				__m128 z = _mm_max_ps(_mm_sub_ps(along, _mm_mul_ps(four.r, _mm_sqrt_ps(_mm_max_ps(_mm_sub_ps(one, _mm_mul_ps(facing, facing)), zero)))), zero);		/* a flat thing in a ball reaches no further forward than this */
				h = _mm_max_ps(h, _mm_sub_ps(zero, h));
				z = _mm_max_ps(z, _mm_div_ps(_mm_mul_ps(z, z), _mm_add_ps(_mm_mul_ps(h, _mm_set1_ps(1.4143f)), _mm_set1_ps(.001f))));
				far_ones = _mm_movemask_ps(_mm_cmpge_ps(_mm_mul_ps(z, much), one));
				for (k = 0, n = (int)MIN(4, count - i); k < n; k++)
				{
					struct structure_surface const *s = &surfaces[some[i + k]]; struct rasterizer_triangle *t = &list[far_ones >> k & 1 ? --fars : nears++];
					t->vertex_indices[0] = s->vertex_indices[0]; t->vertex_indices[1] = s->vertex_indices[1]; t->vertex_indices[2] = s->vertex_indices[2];
				}
			}
			count = 0;
		}
		for (; bits; bits &= bits - 1) some[count++] = word * LONG_BITS + __builtin_ctzl(bits);
	}
	return nears == fars ? nears : NONE;
}
static __attribute__((noinline)) boolean port_far_mirrors(void)
{
	struct surface_run const *run = surface_runs, *last = run + surface_run_count; float pixel; static long mark;
	rectangle2d const *w = &render.camera.viewport_bounds;

	if (surface_run_count == NONE || (port_opt[O_far_mirrors] && !lamp_table_ready()) || w->y1 <= w->y0) return FALSE;
	if (port_opt[O_far_mirrors] && mark != lamp_table.mark) { mark = lamp_table.mark; memset(far_kept, 0, sizeof(far_kept)); }
	pixel = 2.f * tangent(render.camera.vertical_field_of_view * .5f) * 480.f / ((float)(w->y1 - w->y0) * (float)PORT_OUT_H) * .93f;		/* towards the edge of the picture a dot covers a little less */
	for (; run < last; run++)
	{
		int near_way, far_way, level; float size[2]; long nears = NONE, buffer = NONE;

		port_mirror_way = -1;
		if (!run->transparent && port_mirror_ways(run->shader, run->material->permutation_index, &near_way, &far_way, &level, size))
		{
			port_mirror_way = near_way;
			if (near_way != far_way)
			{
				struct far_kept *k = &far_kept[(unsigned long)run->material / sizeof(struct structure_material) & FAR_KEPT - 1];
				if (k->material != run->material) { k->dots = far_dots(run, size); k->material = run->material; }
				if (k->dots > 0.f && (buffer = rasterizer_dynamic_triangles_new(run->triangle_count)) != NONE)
				{
					struct rasterizer_triangle *list = rasterizer_dynamic_triangles_lock(buffer);
					if (list) nears = far_sort(run, k->dots * pixel / (float)(1l << level), list);
					rasterizer_dynamic_triangles_unlock(buffer);
				}
				if (nears != NONE) { port_mirrors_near += nears; port_mirrors_far += run->triangle_count - nears; port_mirrors_split += nears && nears < run->triangle_count; }
				if (nears == 0) port_mirror_way = far_way;
			}
		}
		if (nears > 0 && nears < run->triangle_count)
		{
			structure_render_run(run, buffer, 0, (short)nears, rasterizer_environment_reflection_draw, NULL);
			port_mirror_way = far_way;
			structure_render_run(run, buffer, nears, (short)(run->triangle_count - nears), rasterizer_environment_reflection_draw, NULL);
		}
		else structure_render_run(run, structure_render_globals.environment_triangles_index, run->first_triangle_index, run->triangle_count, rasterizer_environment_reflection_draw, NULL);
	}
	port_mirror_way = -1;
	return TRUE;
}
