/* the packed spheres (packed_spheres.h) once more in few bytes (O_near_briefs). In the halls of a big fight a room has 30 blocks of four objects, nearly all of them scenery far away, and every character that
   moves and every short line reads all of them: 3 KB, mostly from slow memory. Here a block has 20 bytes: the places in eighths of a unit, of which only the last 8 bits are kept (32 units later the same number
   comes again), and radii rounded up. What looks near here is tested with the real sphere afterwards; what does not cannot be touched. So the order and the answers are those of the full blocks.
   Kept up to date where the blocks are (cluster_partitions.c); nearby_skip is called with the next block of the list and goes on to the first one with something near */
#ifndef NEAR_BRIEFS
#define NEAR_BRIEFS port_opt[O_near_briefs]
#endif
struct nearby_brief { byte x[4], y[4], z[4], r[4]; short older, solid; };		/* solid: a bit for each vehicle, piece of scenery or machine, the only things that stop a line of sight */
struct nearby_question { byte xy[8], z[8], reach_xy[8], reach_z[8]; };		/* the middle of what is asked for, and how far it reaches from there */
extern struct nearby_brief nearby_briefs[NEARBY_BLOCKS]; extern struct nearby_question nearby_asked; extern int nearby_briefs_kept;
extern void nearby_ask_sphere(real_point3d const *center, real radius), nearby_ask_line(real_point3d const *point, real_vector3d const *vector); extern int nearby_skip(int at);
#ifdef NEARBY_PACKS_CODE
struct nearby_brief nearby_briefs[NEARBY_BLOCKS] __attribute__((aligned(32))); struct nearby_question nearby_asked __attribute__((aligned(32))); int nearby_briefs_kept;
static __forceinline byte nearby_eighths(float x) { return _mm_cvtss_si32(_mm_set_ss(x * 8.f)); }		/* nearest: the difference of two is at most 1 too large or too small */
static __forceinline byte nearby_reach(float r) { r = r * 8.f + 1.f; return r >= 0.f && r < 254.f ? (byte)(_mm_cvttss_si32(_mm_set_ss(r)) + 1) : 255; }		/* both reaches together are 2 to 4 more than needed */
static __forceinline void nearby_brief_put(int n, int k, float const *s)
{
	struct nearby_brief *b = &nearby_briefs[n];

	b->x[k] = nearby_eighths(s[0]); b->y[k] = nearby_eighths(s[1]); b->z[k] = nearby_eighths(s[2]); b->r[k] = nearby_reach(s[3]);
}
#ifdef BRIEF_CHECK		/* for tests: stops when a block is passed over in which something is near, or when the bytes are not those of the block */
static float nearby_true[6], nearby_true_radius; static struct nearby_line nearby_true_line;		/* radius < 0: a line was asked for */
static void nearby_brief_check(int at, int found)
{
	struct nearby_block const *b = &nearby_blocks[at]; struct nearby_brief const *c = &nearby_briefs[at]; int k;

	if (b->older != c->older) __builtin_trap();
	if (!found && b->live & (nearby_true_radius < 0.f ? nearby_block_line(b, &nearby_true_line) : nearby_block_sphere(b, &nearby_true_line, _mm_set1_ps(nearby_true_radius)))) __builtin_trap();
	for (k = 0; k < 4; k++) if (b->live >> k & 1)
	{
		if (c->x[k] != nearby_eighths(b->x[k]) || c->y[k] != nearby_eighths(b->y[k]) || c->z[k] != nearby_eighths(b->z[k]) || c->r[k] != nearby_reach(b->r[k])) __builtin_trap();
		if (!found && __builtin_fabsf(b->x[k] - nearby_true[0]) <= b->r[k] + nearby_true[3] && __builtin_fabsf(b->y[k] - nearby_true[1]) <= b->r[k] + nearby_true[4] && __builtin_fabsf(b->z[k] - nearby_true[2]) <= b->r[k] + nearby_true[5]) __builtin_trap();
	}
}
#endif
static __attribute__((noinline)) void nearby_ask(real_point3d const *p, float i, float j, float k)
{
	struct nearby_question *q = &nearby_asked;

#ifdef BRIEF_CHECK
	nearby_true[0] = p->x; nearby_true[1] = p->y; nearby_true[2] = p->z; nearby_true[3] = i; nearby_true[4] = j; nearby_true[5] = k;
#endif
	memset(q->xy, nearby_eighths(p->x), 4); memset(q->xy + 4, nearby_eighths(p->y), 4); memset(q->z, nearby_eighths(p->z), 4);
	memset(q->reach_xy, nearby_reach(i), 4); memset(q->reach_xy + 4, nearby_reach(j), 4); memset(q->reach_z, nearby_reach(k), 4);
}
__attribute__((noinline)) void nearby_ask_sphere(real_point3d const *center, real radius) 
{
	if (!nearby_briefs_kept) return;
#ifdef BRIEF_CHECK
	nearby_true_radius = radius; nearby_true_line.x = _mm_set1_ps(center->x); nearby_true_line.y = _mm_set1_ps(center->y); nearby_true_line.z = _mm_set1_ps(center->z);
#endif
	nearby_ask(center, radius, radius, radius);
}
__attribute__((noinline)) void nearby_ask_line(real_point3d const *point, real_vector3d const *vector)
{
	real_point3d middle;

	if (!nearby_briefs_kept) return;
#ifdef BRIEF_CHECK
	nearby_true_radius = -1.f; nearby_line_new(&nearby_true_line, point, vector);
#endif
	middle.x = point->x + vector->i * .5f; middle.y = point->y + vector->j * .5f; middle.z = point->z + vector->k * .5f;
	nearby_ask(&middle, __builtin_fabsf(vector->i) * .5f, __builtin_fabsf(vector->j) * .5f, __builtin_fabsf(vector->k) * .5f);
}
/* the first block from here on in which something may be near, or -1 */
__attribute__((noinline)) int nearby_skip(int at)
{
	if (!nearby_briefs_kept || at < 0) return at;
	do
	{
		struct nearby_brief const *b = &nearby_briefs[at]; int found;

		__asm__(
			"prefetcht0 -96(%1)\n\t"
			"movq (%1), %%mm0\n\t" "psubb (%2), %%mm0\n\t" "pxor %%mm1, %%mm1\n\t" "psubb %%mm0, %%mm1\n\t" "pminub %%mm1, %%mm0\n\t"		/* how far in x and y, the shorter way round */
			"movq 8(%1), %%mm2\n\t" "movq %%mm2, %%mm3\n\t" "psubb 8(%2), %%mm2\n\t" "pxor %%mm1, %%mm1\n\t" "psubb %%mm2, %%mm1\n\t" "pminub %%mm1, %%mm2\n\t"		/* in z */
			"punpckhdq %%mm3, %%mm3\n\t" "movq %%mm3, %%mm4\n\t" "paddusb 16(%2), %%mm3\n\t" "paddusb 24(%2), %%mm4\n\t"
			"psubusb %%mm3, %%mm0\n\t" "psubusb %%mm4, %%mm2\n\t"		/* 0: near enough */
			"movq %%mm0, %%mm1\n\t" "psrlq $32, %%mm1\n\t" "por %%mm1, %%mm0\n\t" "por %%mm2, %%mm0\n\t" "pxor %%mm1, %%mm1\n\t" "pcmpeqb %%mm1, %%mm0\n\t" "movd %%mm0, %0"
			: "=r"(found) : "r"(b), "r"(&nearby_asked), "m"(*b), "m"(nearby_asked) : "mm0", "mm1", "mm2", "mm3", "mm4");
#ifdef BRIEF_CHECK
		__asm__("emms" ::: "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)"); nearby_brief_check(at, found);
#endif
		if (found) break;
		at = b->older;
	}
	while (at >= 0);
	__asm__("emms" ::: "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)");
	return at;
}
#endif
