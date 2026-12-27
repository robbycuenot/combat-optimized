/* where to start in the level's tree. Every check of a sphere or a line walks down from the root, though for everything within one small cube the first ten or twenty
   planes always answer the same. For a cube (size 1, 4 or 16) this keeps the deepest node that everything within 1.5 sizes of its middle reaches without touching a
   plane on the way: nothing happens at such nodes (no plane is noted, no line is cut), so starting there gives exactly what starting at the root gives. */
struct port_start { long node; short x, y, z, level; unsigned long level_id; };
static struct port_start port_starts[1024] __attribute__((aligned(16)));
#ifdef PORT_START_COUNT
__attribute__((used)) long port_start_counts[8];     /* asked, new, steps saved, too big */
#define PORT_START(n, k) (port_start_counts[n] += (k))
#else
#define PORT_START(n, k) ((void)0)
#endif
static __attribute__((noinline)) long port_start_new(struct bsp3d const *tree, struct port_start *s, float size)
{
	float x = s->x * size, y = s->y * size, z = s->z * size, reach = 1.5f * size + .02f; long node = 0, steps = 0;
	PORT_START(1, 1);
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *n = COL_NODE(&tree->nodes, node); real_plane3d const *p = TAG_BLOCK_GET_ELEMENT(&tree->planes, COL_NODE_PLANE(n), real_plane3d);
		float d = p->n.i * x + p->n.j * y + p->n.k * z - p->d;
		if (d > reach) node = COL_NODE_CHILD(n, 1); else if (d < -reach) node = COL_NODE_CHILD(n, 0); else break;
		steps++;
	}
#ifdef PORT_START_COUNT
	s->node = node; PORT_START(4, steps);
#endif
	return s->node = node;
}
/* the node for everything within `reach` of (x, y, z) */
long port_start_node(struct bsp3d const *tree, float x, float y, float z, float reach)
{
	static float const size[3] = { 1.f, 4.f, 16.f }, per[3] = { 1.f, .25f, .0625f }; int level = reach <= .6f ? 0 : reach <= 2.4f ? 1 : 2, i, j, k; struct port_start *s; unsigned long id;
	PORT_START(0, 1);
	if (!(reach <= 9.6f) || !port_opt[O_start_nodes]) { PORT_START(3, 1); return 0; }
	i = _mm_cvtss_si32(_mm_set_ss(x * per[level])); j = _mm_cvtss_si32(_mm_set_ss(y * per[level])); k = _mm_cvtss_si32(_mm_set_ss(z * per[level]));
	if ((unsigned)(i + 32000) > 64000u || (unsigned)(j + 32000) > 64000u || (unsigned)(k + 32000) > 64000u) return 0;
	id = (unsigned long)tree->nodes.address ^ tree->nodes.count * 2654435761ul ^ tree->planes.count * 40503ul;       /* which level this is */
	s = &port_starts[(i * 73 + j * 151 + k * 283 + level * 97) & 1023];
	if (s->x == i && s->y == j && s->z == k && s->level == level && s->level_id == id) { PORT_START(5 + level, 1); return s->node; }
	s->x = i; s->y = j; s->z = k; s->level = level; s->level_id = id;
	return port_start_new(tree, s, size[level]);
}
