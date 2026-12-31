/* Option wall_order 2: the materials by how far away they are on the whole, not by their nearest triangle (included by structure_render.c). Most materials are floor, walls and rocks
   all over the place, near and far: by the nearest one they all come out alike. Every triangle counts as much as it covers of the picture, near ones more. Each material is
   sorted by itself, whatever its lightmap. As before the order need not be exact: a material is looked at again in every eighth picture, large ones a quarter at a time. */
static __declspec(noinline) void port_wall_mean(struct surface_run const *run, struct wall_near *w, unsigned long turn)
{
	struct lamp_walk adding; struct lamp_four four; long some[64], count = 0, first = run->material->first_surface_index, end = run->end_surface_index, word, last = (end - 1) >> LONG_BITS_BITS, step = run->triangle_count > 256 ? 4 : 1, i; int in, k;
	real_vector3d const *f = &render.camera.forward; real_point3d const *p = &render.camera.position; __m128 eye[3], way[3], much = _mm_setzero_ps(), near_ = _mm_setzero_ps(); float a[4], b[4];

	w->material = run->material;
	eye[0] = _mm_set1_ps(p->x); eye[1] = _mm_set1_ps(p->y); eye[2] = _mm_set1_ps(p->z); way[0] = _mm_set1_ps(f->i); way[1] = _mm_set1_ps(f->j); way[2] = _mm_set1_ps(f->k);
	lamp_walk_set(&adding);
	for (word = (first >> LONG_BITS_BITS) + (step > 1 ? turn & 3 : 0); ; word += step)
	{
		unsigned long bits = word <= last ? render.environment_surface_flags[word] : 0;
		if (word == first >> LONG_BITS_BITS) bits &= ~0ul << (first & LONG_BITS - 1);
		if (word == last && end & LONG_BITS - 1) bits &= (1ul << (end & LONG_BITS - 1)) - 1;
		if (count > 32 || word > last)
		{
			for (i = 0; (in = lamp_fill(&adding, some, i, count, &four)); i += 4)
			{
				__m128 x[3], square, r2 = _mm_mul_ps(four.r, four.r), high = _mm_sub_ps(LAMP_ALONG(four.n, eye), four.d), whole, part, use;
				high = _mm_max_ps(high, _mm_sub_ps(_mm_setzero_ps(), high));
				for (k = 0; k < 3; k++) x[k] = _mm_sub_ps(four.c[k], eye[k]);
				square = _mm_add_ps(_mm_add_ps(_mm_mul_ps(x[0], x[0]), _mm_mul_ps(x[1], x[1])), _mm_mul_ps(x[2], x[2])); whole = _mm_add_ps(square, r2);
				/* about how much of the picture it covers; nothing behind the eye, nor what is not known (its ball is huge) */
				part = _mm_rsqrt_ps(_mm_add_ps(whole, _mm_set1_ps(1e-6f))); part = _mm_mul_ps(_mm_mul_ps(r2, high), _mm_mul_ps(part, _mm_mul_ps(part, part)));
				use = _mm_and_ps(_mm_cmpgt_ps(_mm_add_ps(LAMP_ALONG(x, way), four.r), _mm_setzero_ps()), _mm_cmplt_ps(four.r, _mm_set1_ps(1e4f)));
				if (in != 15) use = _mm_and_ps(use, _mm_cmplt_ps(_mm_setr_ps(0.f, 1.f, 2.f, 3.f), _mm_set1_ps((float)(count - i))));
				part = _mm_and_ps(part, use);
				much = _mm_add_ps(much, part);
				near_ = _mm_add_ps(near_, _mm_mul_ps(part, _mm_rcp_ps(_mm_add_ps(_mm_sqrt_ps(square), _mm_set1_ps(.3f)))));
			}
			count = 0;
		}
		if (word > last) break;
		for (; bits; bits &= bits - 1) some[count++] = word * LONG_BITS + __builtin_ctzl(bits);
	}
	_mm_storeu_ps(a, much); _mm_storeu_ps(b, near_); a[0] += a[1] + a[2] + a[3]; b[0] += b[1] + b[2] + b[3];
	w->r = b[0] > 1e-9f ? a[0] / b[0] : 1e6f;		/* the harmonic mean of the distances */
}

/* option calm_wall_order: is it time to look at this material again? The place and the direction of the view when it was looked at are kept as one point, 4 units ahead of the eye */
static __declspec(noinline) boolean port_wall_again(struct wall_near *w, unsigned long turn)
{
	real_vector3d const *f = &render.camera.forward; real_point3d const *p = &render.camera.position; float c[3], x, y, z; long most = port_opt[O_calm_wall_order];

	c[0] = p->x + f->i * 4.f; c[1] = p->y + f->j * 4.f; c[2] = p->z + f->k * 4.f;
	x = c[0] - w->c[0]; y = c[1] - w->c[1]; z = c[2] - w->c[2];
	if (most && ((turn >> 3) & (most - 1)) && w->r < 1e5f && x*x + y*y + z*z < w->r * w->r * .015f) return FALSE;
	memcpy(w->c, c, sizeof c);
	return TRUE;
}

static __declspec(noinline) boolean port_walls_by_mean(void)
{
	float away[WALL_RUNS]; short order[WALL_RUNS]; static unsigned long turn; struct surface_run const *run = surface_runs; long i, g, n = surface_run_count; int most = 24; struct bitmap_data const *lightmap = NULL;

	if (n == NONE || n > WALL_RUNS || n < 2 || !lamp_table_ready()) return FALSE;
	turn++;
	for (i = 0; i < n; i++)
	{
		struct wall_near *w = &wall_near[(unsigned long)run[i].material / sizeof(struct structure_material) & WALL_RUNS - 1]; float t;
		if (!run[i].transparent && (w->material != run[i].material ? most-- > 0 : !((i + turn) & 7) && port_wall_again(w, i + turn))) port_wall_mean(&run[i], w, turn >> 3);
		t = w->material != run[i].material ? 1e6f : w->r;
		for (g = i; g > 0 && away[g - 1] > t; g--) { away[g] = away[g - 1]; order[g] = order[g - 1]; }
		away[g] = t; order[g] = (short)i;
	}
	for (i = 0; i < n; i++)
	{
		struct surface_run const *r = &run[order[i]];
		if (r->transparent) continue;
		if (!i || r->lightmap != lightmap || !lightmap) { rasterizer_environment_lightmap_begin(r->lightmap); lightmap = r->lightmap; }
		structure_render_run(r, structure_render_globals.environment_triangles_index, r->first_triangle_index, r->triangle_count, rasterizer_environment_lightmap_draw, NULL);
	}
	rasterizer_environment_lightmap_end();
	return TRUE;
}
