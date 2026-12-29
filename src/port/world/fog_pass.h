/* The fog pass only where fog can be. Fog starts some way off, and every pixel nearer than that was worked out only to be dropped by the alpha test; on open ground that is half
   of the pass. How far away a pixel is and its depth are the same thing, so the chip's own depth limits can turn these pixels away before anything is worked out for them.
   Fog over water is another matter: it starts at a height, also right before the eye. The few triangles that reach under water there are taken out and drawn by themselves without the
   limit (the fog of a place does not depend on the order). Triangles that lie
   before the fog altogether are left out, so the chip does not even look for their pixels. All are found with a ball around each group of 32 surfaces of the level (a word of the marks of the visible ones) and a mark
   for each surface that reaches under water, worked out when the group is first seen. A material with an unknown group is drawn without the limit, which is always right.
   Option fog_by_depth: 0 as it was, 1 both, 2 the older way of option x20 (port_fogless_begin), which 480 lines did not use, 3 only the triangles, without the depth limit.
   Included by structure_render.c */
#ifndef PORT_FOG_PASS_NEW
#define PORT_FOG_PASS_NEW 16		/* groups worked out in one picture */
#endif
static struct port_fog_passes { long key[9], size; struct port_fog_pass_group { real x, y, z, r; unsigned long under, near_bits, need_bits; long pose; } *group; } port_fog_pass_of[4], *port_fog_pass_now = port_fog_pass_of;		/* centre and radius; radius 0: not known yet. The last three: scene_savings. In split screen every window has its own: with one for all, each camera threw away what the others had found */
#define port_fog_pass (*port_fog_pass_now)
enum { PORT_FOG_PASS_DROPPED = 128 };
static struct rasterizer_triangle port_fog_pass_list[PORT_FOGLESS + PORT_FOG_PASS_DROPPED + 6];		/* the ones drawn without the limit, then the ones left out */
static real const *port_fog_pass_corner(struct structure_material const *material, struct structure_surface const *s, long i)
{
	unsigned long const *h = material->vertices.hardware_format; long size;
	if (!h) return NULL;
	if (material->vertices.type == _rasterizer_vertex_type_environment_compressed) size = sizeof(struct environment_vertex_compressed);
	else if (material->vertices.type == _rasterizer_vertex_type_environment_uncompressed) size = sizeof(struct environment_vertex_uncompressed);
	else return NULL;
	return (real const *)((0x80000000 | h[1]) + s->vertex_indices[i] * size);
}

static struct structure_material *port_fog_pass_material(struct structure_bsp *bsp, long surface)
{
	long i, j;
	for (i = 0; i < bsp->lightmaps.count; i++)
	{
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&bsp->lightmaps, i, struct structure_lightmap);
		for (j = 0; j < lightmap->materials.count; j++)
		{
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, j, struct structure_material);
			if (surface >= material->first_surface_index && surface < material->first_surface_index + material->surface_count) return material;
		}
	}
	return NULL;
}

static void port_fog_pass_make(struct structure_bsp *bsp, long word, struct structure_material *material, real_plane3d const *v)
{
	struct port_fog_pass_group *g = &port_fog_pass.group[word]; real low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f }, sum = 0.f; long first = word * LONG_BITS, end = MIN(first + LONG_BITS, bsp->surfaces.count), surface, i, k;
	g->x = g->y = g->z = 0.f; g->r = 1e15f; g->under = 0;		/* cannot say */
	for (surface = first; surface < end; surface++)
	{
		struct structure_surface const *s = (struct structure_surface const *)bsp->surfaces.address + surface;
		if (surface < material->first_surface_index || surface >= material->first_surface_index + material->surface_count) { struct structure_material *m = port_fog_pass_material(bsp, surface); if (!m) continue; material = m; }
		for (i = 0; i < 3; i++)
		{
			real const *p = port_fog_pass_corner(material, s, i);
			if (!p) break;		/* the runs of such a material do not ask */
			if (!(p[0] * v->n.i + p[1] * v->n.j + p[2] * v->n.k - v->d >= .001f)) g->under |= 1ul << (surface - first);
			for (k = 0; k < 3; k++) { if (p[k] < low[k]) low[k] = p[k]; if (p[k] > high[k]) high[k] = p[k]; }
		}
	}
	if (!(high[0] >= low[0])) return;
	for (k = 0; k < 3; k++) { real a = .5f * (high[k] - low[k]); sum += a * a; }
	g->x = .5f * (high[0] + low[0]); g->y = .5f * (high[1] + low[1]); g->z = .5f * (high[2] + low[2]); g->r = square_root(sum) * 1.001f + .01f;
}

static boolean port_fog_pass_room(struct structure_bsp *bsp, real_plane3d const *v)
{
	long key[9], size = BIT_VECTOR_SIZE_IN_LONGS(bsp->surfaces.count) * sizeof(port_fog_pass.group[0]);
	key[0] = (long)bsp; key[1] = (long)bsp->surfaces.address; key[2] = bsp->surfaces.count; key[3] = *(long *)&bsp->world_bounds; key[4] = (long)bsp->lightmaps.address ^ bsp->surface_references.count ^ bsp->leaves.count << 16; memcpy(&key[5], v, 16);
	if (port_fog_pass.group && !memcmp(key, port_fog_pass.key, sizeof key)) return TRUE;
#if PORT_OFFCHECK
	{ static struct port_fog_pass_group room[4096]; if (size > sizeof(room)) return FALSE; port_fog_pass.group = room; }
#else
	if (size > port_fog_pass.size)
	{
		if (port_fog_pass.group) MmFreeContiguousMemory(port_fog_pass.group);
		port_fog_pass.size = 0; port_fog_pass.group = MmAllocateContiguousMemoryEx(size, 0, 0x3ffb000, 0x1000, 4);
		if (!port_fog_pass.group) return FALSE;
		port_fog_pass.size = size;
	}
#endif
	memset(port_fog_pass.group, 0, size); memcpy(port_fog_pass.key, key, sizeof key);
	return TRUE;
}

/* scene_savings, bit 2: which surfaces of a group are before the fog, and which that reach under water may be seen near by, is kept with the group, with room to spare for a camera that
   moves on: a kept answer is used while no point of the group can have come nearer or gone away by more than that. Too few before the fog, or too many under water, is always right. */
#define PORT_SEEN_ROOM .5f
enum { PORT_SEEN_POSES = 8 };
static struct { real_plane3d u; real start; long number; real_plane3d turned; real turn, later; } port_seen_pose_of[4][PORT_SEEN_POSES]; static long port_seen_number_of[4], port_seen_window;
#define port_seen_pose port_seen_pose_of[port_seen_window]
#define port_seen_number port_seen_number_of[port_seen_window]
		/* turned: the difference to the camera of this picture; turn: its length, negative: not to be used; later: how far the start of the fog moved */
static void port_seen_poses(real_plane3d const *u, real start)
{
	long i;
	for (i = 0; i < PORT_SEEN_POSES; i++)
	{
		real a = u->n.i - port_seen_pose[i].u.n.i, b = u->n.j - port_seen_pose[i].u.n.j, c = u->n.k - port_seen_pose[i].u.n.k;
		port_seen_pose[i].turned.n.i = a; port_seen_pose[i].turned.n.j = b; port_seen_pose[i].turned.n.k = c; port_seen_pose[i].turned.d = u->d - port_seen_pose[i].u.d;
		port_seen_pose[i].turn = port_seen_pose[i].number ? square_root(a * a + b * b + c * c) : -1.f; port_seen_pose[i].later = fabs(start - port_seen_pose[i].start);
	}
}

static boolean port_seen_known(struct port_fog_pass_group const *g)
{
	long k = g->pose & (PORT_SEEN_POSES - 1); real moved;
	if (!g->pose || port_seen_pose[k].number != g->pose || !(port_seen_pose[k].turn >= 0.f)) return FALSE;
	moved = g->x * port_seen_pose[k].turned.n.i + g->y * port_seen_pose[k].turned.n.j + g->z * port_seen_pose[k].turned.n.k - port_seen_pose[k].turned.d;
	return fabs(moved) + port_seen_pose[k].turn * g->r + port_seen_pose[k].later < PORT_SEEN_ROOM - .01f;
}

static __declspec(noinline) void port_seen_make(struct port_fog_pass_group *g, struct structure_surface const *s, long i, long count, char const *corners, long size, real_plane3d const *u, real start)
{
	unsigned long near_bits = 0, need = 0;
	if (port_seen_pose[port_seen_number & (PORT_SEEN_POSES - 1)].number != port_seen_number || !port_seen_number || port_seen_pose[port_seen_number & (PORT_SEEN_POSES - 1)].turn != 0.f || port_seen_pose[port_seen_number & (PORT_SEEN_POSES - 1)].turned.d != 0.f || port_seen_pose[port_seen_number & (PORT_SEEN_POSES - 1)].later != 0.f)
	{	/* the first in this picture */
		long k; if (++port_seen_number <= 0) port_seen_number = 1; k = port_seen_number & (PORT_SEEN_POSES - 1);
		port_seen_pose[k].u = *u; port_seen_pose[k].start = start; port_seen_pose[k].number = port_seen_number; port_seen_pose[k].turned.n.i = port_seen_pose[k].turned.n.j = port_seen_pose[k].turned.n.k = port_seen_pose[k].turned.d = port_seen_pose[k].turn = port_seen_pose[k].later = 0.f;
	}
	for (; i < count; i++)
	{
		real low = 1e30f, high = -1e30f; long k;
		if (i + 3 < count) { _mm_prefetch(corners + s[i + 3].vertex_indices[0] * size, _MM_HINT_T0); _mm_prefetch(corners + s[i + 3].vertex_indices[1] * size, _MM_HINT_T0); _mm_prefetch(corners + s[i + 3].vertex_indices[2] * size, _MM_HINT_T0); }
		for (k = 0; k < 3; k++) { real const *p = (real const *)(corners + s[i].vertex_indices[k] * size); real e = p[0] * u->n.i + p[1] * u->n.j + p[2] * u->n.k - u->d; low = MIN(low, e); high = MAX(high, e); }
		near_bits |= (unsigned long)(high < start - PORT_SEEN_ROOM) << i;
		need |= (unsigned long)!(low > start + .01f + PORT_SEEN_ROOM || high < -.01f - PORT_SEEN_ROOM) << i;
	}
	g->near_bits = near_bits; g->need_bits = need; g->pose = port_seen_number;
}

/* the nearest depth that is drawn. The fog pass sends it (rasterizer_xbox_environment_fog.c) after it has chosen the corner program, as Direct3D then may set the whole viewport again, with 0 */
extern real port_fog_nearest; void port_fog_limit(real nearest);

/* FALSE: nothing done, draw it as it was */
static boolean port_fog_pass_fog(void)
{
	struct structure_bsp *bsp = global_structure_bsp_get(); struct render_frustum const *f = &global_window_parameters.frustum; real_point3d const *eye = &global_window_parameters.camera.position;
	real_plane3d u, v; real limit, start, nearest, wide = 1e6f; boolean v_matters; long index = 0, made = 0, index_of_all = structure_render_globals.environment_triangles_index; struct surface_run const *run = surface_runs, *last_run = run + surface_run_count;

	port_seen_window = WINDOW_SAVING(2) && render.window_index > 0 ? render.window_index & 3 : 0; port_fog_pass_now = port_fog_pass_of + port_seen_window;
	if (port_block || surface_run_count == NONE || port_fog_free(&u, &limit, &v, &v_matters) != 1) return FALSE;
	if (!f->projection_valid || f->projection_matrix[0][2] != 0.f || f->projection_matrix[1][2] != 0.f || f->projection_matrix[2][3] != -1.f || !(f->projection_matrix[3][2] < 0.f)) return FALSE;
	start = MIN(limit * .98f, f->z_far * .5f);		/* a little nearer than fog can be: many steps of the depth buffer */
	nearest = f->projection_matrix[3][2] / start - f->projection_matrix[2][2];		/* as the corner program and its division */
	if (start < .5f || !(nearest > 0.f && nearest < 1.f)) return FALSE;
	nearest = (real)(long)(nearest * 16777200.f) - 16.f;
	if (nearest <= 0.f) return FALSE;
	if (port_opt[O_fog_by_depth] == 3) nearest = 0.f;		/* to measure: only leaves triangles out, no limit */
	if (!v_matters) { v.n.i = v.n.j = v.n.k = 0.f; v.d = -1.f; }		/* nothing is under water */
	if (port_marked.count == NONE || !port_fog_pass_room(bsp, &v)) return FALSE;
	if (f->projection_matrix[2][0] == 0.f && f->projection_matrix[2][1] == 0.f && f->projection_matrix[0][0] != 0.f && f->projection_matrix[1][1] != 0.f)
	{	/* the corners of the picture at that distance are this far from the eye */
		real x = 1.f / f->projection_matrix[0][0], y = 1.f / f->projection_matrix[1][1];
		wide = square_root(1.f + x * x + y * y) * start * 1.01f;
	}

	if (SCENE(2)) port_seen_poses(&u, start);
	for (; run < last_run; run++)
	{
		long first = run->material->first_surface_index, end = run->end_surface_index, first_word = first >> 5, last_word = (end - 1) >> 5, at = 0, count = run->transparent || port_fog_pass_corner(run->material, (struct structure_surface const *)bsp->surfaces.address + run->material->first_surface_index, 0) ? 0 : PORT_FOGLESS + 1, found[PORT_FOGLESS], dropped = 0, left_out[PORT_FOG_PASS_DROPPED], i;
		if (run->transparent) continue;
		while (index > 0 && port_marked.words[index - 1].word >= first_word) index--;
		while (index < port_marked.count && port_marked.words[index].word < first_word) index++;
		for (; index < port_marked.count && port_marked.words[index].word <= last_word; index++)
		{
			long word = port_marked.words[index].word; struct port_fog_pass_group const *g = &port_fog_pass.group[word]; real x, y, z, r; unsigned long bits = render.environment_surface_flags[word], under, rest;
			if (g->r == 0.f && made < PORT_FOG_PASS_NEW) { made++; port_fog_pass_make(bsp, word, run->material, &v); }
			if (word == first_word) bits &= ~0ul << (first & 31);
			if (word == last_word) bits &= ~0ul >> (31 - ((end - 1) & 31));
			if (index + 4 < port_marked.count) _mm_prefetch((char const *)&port_fog_pass.group[port_marked.words[index + 4].word].x, _MM_HINT_T0);
			r = g->r; under = g->under & bits; x = g->x - eye->x; y = g->y - eye->y; z = g->z - eye->z;
			if (r == 0.f || r > 1e14f) count = PORT_FOGLESS + 1;
			else if (SCENE(2))
			{
				real middle = g->x * u.n.i + g->y * u.n.j + g->z * u.n.k - u.d;
				if (count <= PORT_FOGLESS && bits && middle < start + r && x * x + y * y + z * z < (wide + r) * (wide + r))
				{
					unsigned long near_bits = ~0ul, need = ~0ul;
					if (!(middle + r < start && (!under || middle - r > 0.f)))		/* not all of it is clear at once */
					{
						struct port_fog_pass_group part; boolean whole = word * LONG_BITS >= first && (word + 1) * LONG_BITS <= first + run->material->surface_count;
						if (!whole || !port_seen_known(g))
						{	/* the surfaces of another material have other corners: such a group is not kept */
							unsigned long const *h = run->material->vertices.hardware_format; long from = word * LONG_BITS; struct port_fog_pass_group *to = whole ? &port_fog_pass.group[word] : &part;
							port_seen_make(to, (struct structure_surface const *)bsp->surfaces.address + from, MAX(first - from, 0), MIN(end - from, LONG_BITS), (char const *)(0x80000000 | h[1]),
								run->material->vertices.type == _rasterizer_vertex_type_environment_compressed ? sizeof(struct environment_vertex_compressed) : sizeof(struct environment_vertex_uncompressed), &u, start);
							g = to;
						}
						near_bits = g->near_bits; need = g->need_bits;
					}
					for (rest = near_bits & bits & ~under; rest && dropped < PORT_FOG_PASS_DROPPED; rest &= rest - 1) left_out[dropped++] = at + count_bits(bits & ((rest & -rest) - 1));
					for (rest = need & under; rest; rest &= rest - 1) { if (count < PORT_FOGLESS) found[count] = at + count_bits(bits & ((rest & -rest) - 1)); count++; }
				}
			}
			else if (count <= PORT_FOGLESS && bits && g->x * u.n.i + g->y * u.n.j + g->z * u.n.k - u.d < start + r && x * x + y * y + z * z < (wide + r) * (wide + r)) for (rest = bits; rest; rest &= rest - 1)
			{
				long bit = __builtin_ctzl(rest); struct structure_surface const *s = (struct structure_surface const *)bsp->surfaces.address + word * LONG_BITS + bit; real low = 1e30f, high = -1e30f;
				for (i = 0; i < 3; i++) { real const *p = port_fog_pass_corner(run->material, s, i); real e = p[0] * u.n.i + p[1] * u.n.j + p[2] * u.n.k - u.d; low = MIN(low, e); high = MAX(high, e); }
				if (!(under >> bit & 1))
				{
					if (high < start && dropped < PORT_FOG_PASS_DROPPED) left_out[dropped++] = at + count_bits(bits & ((1ul << bit) - 1));
					continue;
				}
				if (low > start + .01f || high < -.01f) continue;		/* far off, or behind the eye */
				if (count < PORT_FOGLESS) found[count] = at + count_bits(bits & ((1ul << bit) - 1));
				count++;
			}
			at += count_bits(bits);
		}
		if (count + dropped && count <= PORT_FOGLESS)
		{
			struct rasterizer_triangle *all = rasterizer_dynamic_triangles_lock(index_of_all), *few = port_fog_pass_list; long away = 0;
			for (i = 0; all && i < 3 && ((char *)few - (char *)all) % (long)sizeof(*all); i++) few = (struct rasterizer_triangle *)((char *)few + 2);		/* a whole number of triangles away from the game's list, as in kept_triangles.h */
			if (!all || ((char *)few - (char *)all) % (long)sizeof(*all)) count = PORT_FOGLESS + 1;
			else
			{
				struct rasterizer_triangle *t = all + run->first_triangle_index;
				away = ((char *)few - (char *)all) / (long)sizeof(*all);
				for (i = 0; i < count + dropped; i++) { struct rasterizer_triangle *o = &t[i < count ? found[i] : left_out[i - count]]; few[i] = *o; o->vertex_indices[2] = o->vertex_indices[1] = o->vertex_indices[0]; }
				port_fog_nearest = nearest;
				structure_render_run(run, index_of_all, run->first_triangle_index, run->triangle_count, rasterizer_environment_fog_draw, NULL);		/* the numbers are copied now */
				for (i = 0; i < count + dropped; i++) t[i < count ? found[i] : left_out[i - count]] = few[i];
				if (count)
				{
				port_fog_nearest = 0.f;
				structure_render_run(run, index_of_all, away, count, rasterizer_environment_fog_draw, NULL);
				}
			}
			rasterizer_dynamic_triangles_unlock(index_of_all);
		}
		if (!(count + dropped) || count > PORT_FOGLESS)
		{
			port_fog_nearest = count ? 0.f : nearest;
			structure_render_run(run, index_of_all, run->first_triangle_index, run->triangle_count, rasterizer_environment_fog_draw, NULL);
		}
		if (index) index--;
	}
	port_fog_nearest = -1.f;
	port_fog_limit(0.f);
	return TRUE;
}
