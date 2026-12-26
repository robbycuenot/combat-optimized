/* where the level's surfaces are: a sphere around each one's corners. Nine of ten surfaces a sphere is tested with are nowhere near it, and to find that out all their edges and corners had to be
   fetched (about nine lines of memory), three times over. A surface is only passed over here if the full test is certain to find nothing, whatever it rounds:
   - no corner and no edge within the radius: everything of the surface is farther away than radius + .05;
   - the middle of the sphere, moved onto the surface's plane, is not inside the polygon: that point is within the radius of the middle (else the walk down the tree would not have come here), so it is
     at least .05 outside. For polygons that are thin or tiny, or whose corners do not turn all the same way, rounding might still say "inside": those always get the full test.
   A table of 1024 surfaces, forgotten when another level is loaded. Level data never changes while it is loaded. */
struct port_surface { float x, y, z; unsigned long tag; };      /* tag: surface + 1 in 18 bits, reach in 14 bits (1/512 units, 0: always the full test) */
static struct port_surface port_surfaces[1024] __attribute__((aligned(32)));
static unsigned long port_surfaces_level;
static __inline unsigned long port_surface_level(struct collision_bsp const *bsp)
{
	return (unsigned long)bsp->surfaces.address ^ (unsigned long)bsp->bsp3d.nodes.address * 5 ^ bsp->surfaces.count * 2654435761ul ^ bsp->edges.count * 40503ul ^ bsp->vertices.count * 2246822519ul ^ bsp->bsp3d.nodes.count * 3266489917ul;
}
static __inline void port_surfaces_check(struct collision_bsp const *bsp)
{
	unsigned long level = port_surface_level(bsp);
	if (level != port_surfaces_level) { memset(port_surfaces, 0, sizeof port_surfaces); port_surfaces_level = level; }
}
static __attribute__((noinline)) unsigned long port_surface_new(struct collision_bsp const *bsp, long surface_index, long plane_designator, struct port_surface *s)
{
	struct collision_surface const *surface = COL_SURF(&bsp->surfaces, surface_index);
	real_point3d p[8]; real_point2d q[8], m; long e = COL_SURF_EDGE(surface); int n = 0, i; float lo[3], hi[3], r2 = 0, r, reach, shortest = 1e9f, sharp = 1.f; unsigned long tag = (unsigned long)(surface_index + 1) << 14;

	real_vector3d const *normal = &TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, plane_designator & LONG_MAX, real_plane3d)->n; short axis = projection_from_vector3d(normal);
	boolean sign = projection_sign_from_vector3d(normal, axis) != ((plane_designator & LONG_MIN) != 0);

	s->x = s->y = s->z = 0; s->tag = tag;
	do
	{
		struct collision_edge const *edge = COL_EDGE(&bsp->edges, e); int side = COL_EDGE_SURFACE(edge, 1) == surface_index;
		if (n == 8) return tag;
		p[n++] = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, COL_EDGE_VERTEX(edge, side), struct collision_vertex)->point; e = COL_EDGE_EDGE(edge, side);
	}
	while (e != COL_SURF_EDGE(surface));
	if (n < 3) return tag;
	for (i = 0; i < 3; i++) { int k; lo[i] = hi[i] = p[0].n[i]; for (k = 1; k < n; k++) { if (p[k].n[i] < lo[i]) lo[i] = p[k].n[i]; if (p[k].n[i] > hi[i]) hi[i] = p[k].n[i]; } }
	s->x = (lo[0] + hi[0]) * .5f; s->y = (lo[1] + hi[1]) * .5f; s->z = (lo[2] + hi[2]) * .5f;
	for (i = 0; i < n; i++) { float x = p[i].x - s->x, y = p[i].y - s->y, z = p[i].z - s->z, d = x * x + y * y + z * z; if (d > r2) r2 = d; }
	r = __builtin_sqrtf(r2); if (!(r < 16.f)) return tag;
	/* the polygon as the "inside" test sees it: all corners must turn the way that test counts as inside; how sharp is the sharpest, how short the shortest edge */
	m.x = m.y = 0; for (i = 0; i < n; i++) { project_point3d(&p[i], axis, sign, &q[i]); m.x += q[i].x; m.y += q[i].y; } m.x /= n; m.y /= n;
	for (i = 0; i < n; i++)
	{
		real_point2d const *a = &q[i], *b = &q[(i + 1) % n], *c = &q[(i + 2) % n]; float ux = b->x - a->x, uy = b->y - a->y, vx = c->x - b->x, vy = c->y - b->y, lu = __builtin_sqrtf(ux * ux + uy * uy), lv = __builtin_sqrtf(vx * vx + vy * vy), t, half;
		if (!(lu > .001f) || !(lv > .001f)) return tag;
		if (!((a->x - m.x) * (b->y - m.y) - (a->y - m.y) * (b->x - m.x) > 0.f)) return tag;                              /* the middle must be inside, by the test's own sum */
		t = (ux * vy - uy * vx) / (lu * lv); if (!(t > -1e-4f)) return tag;                                                  /* never turning back */
		half = .5f * (1.f + (ux * vx + uy * vy) / (lu * lv)); half = half > 0.f ? __builtin_sqrtf(half) : 0.f;               /* cos of half the turn = sin of half the corner's angle */
		if (half < sharp) sharp = half; if (lu < shortest) shortest = lu;
	}
	{ float need = 1e-4f * (2.f * r + .1f) * (2.f * r + .1f); if (need < .001f) need = .001f; if (!(sharp * shortest > need)) return tag; }
	reach = r + .055f; i = (int)(reach * 512.f) + 1; if (i > 16383) return tag;
	return s->tag = tag | i;
}
static __forceinline int port_surface_far_from(struct test_sphere_data const *data, struct port_surface const *s)
{
	unsigned long tag = s->tag; float x, y, z, d, r;

	if (!(tag & 16383)) return 0;
	x = s->x - data->center->x; y = s->y - data->center->y; z = s->z - data->center->z; d = x * x + y * y + z * z;
	r = _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), tag & 16383)) * (1.f / 512.f) + data->radius;
	return d > r * r && d < 4096.f;
}
/* is the surface certainly out of reach? */
static __forceinline int port_surface_far(struct test_sphere_data const *data, long surface_index, long plane_designator)
{
	struct port_surface *s = &port_surfaces[surface_index & 1023]; unsigned long tag = s->tag; float x, y, z, d, r;

	if (tag >> 14 != (unsigned long)(surface_index + 1)) tag = port_surface_new(data->bsp, surface_index, plane_designator, s);
	if (!(tag & 16383)) return 0;
	x = s->x - data->center->x; y = s->y - data->center->y; z = s->z - data->center->z; d = x * x + y * y + z * z;
	r = _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), tag & 16383)) * (1.f / 512.f) + data->radius;
	return d > r * r && d < 4096.f;
}
