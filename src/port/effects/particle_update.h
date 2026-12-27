/* particles_update (effects/particles.c) once more, for option particle_step_update: the same numbers, step by step, with x, y and z at a time, and what holds for all particles of a kind worked out once.
   New: a particle that can hit the level (debris, sparks) is only tested against it when it may touch a surface. All surfaces lie between two leaves of the level's tree. If none of the planes
   on the way down to the leaf at the end of the step passes between start and end, the whole step lies in that one leaf: collision_test_vector would find nothing and answer with that leaf.
   Rounding: this is only believed with 1/256 of a unit to spare; everything else goes through the old functions, before anything is written to the particle.
   Included by particles.c. */
#include <xmmintrin.h>

#ifndef PARTICLE_STEP_PLANES
#define PARTICLE_STEP_PLANES 2		/* 4: 10% fewer walks, but more to test */
#endif
/* takes the place of port_near and port_near_side: one line of memory for each particle. Where it was when its leaf was looked up, the planes nearest to it on the way down (nearest first; the
   side in the top bit), and two squares of lengths: near2, how far it can go without crossing any plane; last2, without crossing any but those noted. 0: nothing is known */
struct particle_step_near { real x, y, z, near2, last2; word plane[4]; word leaf /* 0xffff: outside of the level */, spare; };
static struct particle_step_near particle_step_nears[MAXIMUM_PARTICLES_PER_MAP] __attribute__((aligned(32)));
#define PARTICLE_STEP_MARGIN (1.f / 256.f)

/* the old function keeps its two tables (16 and 8 bytes for each) in the same memory: emptied when the option is changed */
#define port_near ((struct port_near_place *)particle_step_nears)
#define port_near_side ((struct port_near_plane *)((struct port_near_place *)particle_step_nears + MAXIMUM_PARTICLES_PER_MAP))
static void const *port_near_bsp, *port_near_nodes;
static boolean particle_step_forget = TRUE;
static void particle_step_clear(void) { memset(particle_step_nears, 0, sizeof particle_step_nears); particle_step_forget = TRUE; }
static __inline void particle_step_mode(int on) { static signed char was = -1; if (was != on) { was = on; particle_step_clear(); } }
#ifdef PARTICLE_STEP_FORCE		/* for checks whose option list is older */
#define PARTICLE_STEP_UPDATE (PARTICLE_STEP_FORCE & 1)
#else
#define PARTICLE_STEP_UPDATE (port_opt[O_particle_update] != 0)
#endif

