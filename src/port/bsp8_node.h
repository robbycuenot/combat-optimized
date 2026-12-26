#pragma once
/* The level's collision data in half the room (bsp8). All of its numbers fit into 16 bits on every level of the game, yet were stored in 32. With bsp8_n set (at level load, bsp8_load.h: only if
   every section and every model of the level fits) ALL collision data in memory, the level's and the models', has the narrow form; else all of it has the form of the disc.
   Elements can only be reached through the COL_... words below: their types have no contents, so that a place that was forgotten does not compile. What they give is always what the wide form held.
      node       12 -> 8   child 24 bits, child 24 bits, plane 16. A child: node, or 0x800000 + leaf (+ 0x400000: the leaf's two-sided flag), or 0xffffff solid
      2D node    20 -> 16  plane (12), child 16, child 16: top bit = a surface, 0xffff none
      leaf        8 -> 4   flag 1 bit, count 13, first reference 18
      reference   8 -> 4   plane 15 + side 1, root 16 (as a 2D child)
      surface    12 -> 8   plane 15 + side 1, first edge 16, flags 8, breakable 8, material 16
      edge       24 -> 12  2 corners, 2 edges, 2 surfaces, 16 bits each
   A function that is called very often can have its own `int const bsp8_n` (parameter), so that the question is asked once. */
#ifdef BSP8_WIDE_ONLY	/* agents/bsp8.code.py: is the code then the same as before? */
enum { bsp8_n = 0 };
#else
extern int bsp8_n;
#endif
static __forceinline int bsp8_now(void) { return bsp8_n; }
struct bsp3d_node; struct bsp2d_node;
struct bsp3d_node_wide { long plane; long child_indices[2]; };
struct bsp2d_node_wide { struct real_plane2d plane; long child_indices[2]; };
enum { BSP8_LEAF = 0x800000, BSP8_TWO_SIDED = 0x400000, BSP8_SOLID = 0xffffff, BSP8_CHILD = 0xffffff };
#define BSP8_AT(type, base, i, wide, narrow) ((struct type *)((char *)(base) + (bsp8_n ? (i) * (narrow) : (i) * (wide))))
#define COL_NODE_AT(base, i) BSP8_AT(bsp3d_node, base, i, 12, 8)
#define COL_NODE(block, i) COL_NODE_AT((block)->address, i)
#define COL_NODE_PLANE(p) (bsp8_n ? (long)((unsigned short const *)(p))[3] : ((long const *)(p))[0])
#define COL_NODE_CHILD(p, k) (bsp8_n ? bsp8_child((unsigned long)BSP8_RAW(p, k)) : ((long const *)(p))[1 + (k)])
#define BSP8_RAW(p, k) (*(unsigned long const *)((char const *)(p) + (k) * 3) & BSP8_CHILD)
static __forceinline long bsp8_child(unsigned long c) { return c == BSP8_SOLID ? -1 : c & BSP8_LEAF ? (long)(0x80000000ul | (c & 0x3fffff)) : (long)c; }
static __forceinline long bsp8_side(unsigned short v) { return (long)(short)v & (long)0x80007ffful; }
static __forceinline long bsp8_root(unsigned short v) { return v == 0xffff ? -1 : bsp8_side(v); }
#define COL_NODE2D(block, i) BSP8_AT(bsp2d_node, (block)->address, i, 20, 16)
#define COL_NODE2D_PLANE(p) ((struct real_plane2d const *)(p))
#define COL_NODE2D_CHILD(p, k) (bsp8_n ? bsp8_root(((unsigned short const *)(p))[6 + (k)]) : ((long const *)(p))[3 + (k)])
