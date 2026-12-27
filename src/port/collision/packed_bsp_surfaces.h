#pragma once
/* the rest of packed_bsp_nodes.h: leaves, references, surfaces, edges */
#include "port/collision/packed_bsp_nodes.h"
struct collision_leaf; struct bsp2d_reference; struct collision_surface; struct collision_edge;
struct collision_leaf_wide { word flags; short bsp2d_reference_count; long first_bsp2d_reference_index; };
struct bsp2d_reference_wide { long plane_designator; long root_index; };
struct collision_surface_wide { long plane_designator; long first_edge_index; byte flags; byte breakable_surface_index; short material_index; };
struct collision_edge_wide { long vertex_indices[2]; long edge_indices[2]; long surface_indices[2]; };
#define COL_LEAF(block, i) PACKED_BSP_AT(collision_leaf, (block)->address, i, 8, 4)
#define COL_LEAF_FLAGS(p) ((packed_bsp_n ? *(byte const *)(p) & 1 : ((struct collision_leaf_wide const *)(p))->flags))
#define COL_LEAF_COUNT(p) (packed_bsp_n ? (long)(*(unsigned long const *)(p) >> 1 & 8191) : (long)((struct collision_leaf_wide const *)(p))->bsp2d_reference_count)
#define COL_LEAF_FIRST(p) (packed_bsp_n ? (long)(*(unsigned long const *)(p) >> 14) : ((struct collision_leaf_wide const *)(p))->first_bsp2d_reference_index)
#define COL_REF(block, i) PACKED_BSP_AT(bsp2d_reference, (block)->address, i, 8, 4)
#define COL_REF_PLANE(p) (packed_bsp_n ? packed_bsp_side(((unsigned short const *)(p))[0]) : ((long const *)(p))[0])
#define COL_REF_ROOT(p) (packed_bsp_n ? packed_bsp_root(((unsigned short const *)(p))[1]) : ((long const *)(p))[1])
#define COL_SURF(block, i) PACKED_BSP_AT(collision_surface, (block)->address, i, 12, 8)
#define COL_SURF_PLANE(p) (packed_bsp_n ? packed_bsp_side(((unsigned short const *)(p))[0]) : ((long const *)(p))[0])
#define COL_SURF_EDGE(p) (packed_bsp_n ? (long)((unsigned short const *)(p))[1] : ((long const *)(p))[1])
#define COL_SURF_FLAGS(p) (*((byte const *)(p) + (packed_bsp_n ? 4 : 8)))
#define COL_SURF_BREAK(p) (*((byte const *)(p) + (packed_bsp_n ? 5 : 9)))
#define COL_SURF_MATERIAL(p) (*(short const *)((byte const *)(p) + (packed_bsp_n ? 6 : 10)))
#define COL_EDGE(block, i) PACKED_BSP_AT(collision_edge, (block)->address, i, 24, 12)
#define COL_EDGE_VERTEX(p, k) (packed_bsp_n ? (long)((unsigned short const *)(p))[k] : ((long const *)(p))[k])
#define COL_EDGE_EDGE(p, k) (packed_bsp_n ? (long)((unsigned short const *)(p))[2 + (k)] : ((long const *)(p))[2 + (k)])
#define COL_EDGE_SURFACE(p, k) (packed_bsp_n ? (long)((unsigned short const *)(p))[4 + (k)] : ((long const *)(p))[4 + (k)])
/* for those who ask whether there is a surface on that side at all: 65535 is not a possible number of one */
#define COL_EDGE_SURFACE_OR_NONE(p, k) (packed_bsp_n && ((unsigned short const *)(p))[4 + (k)] == 0xffff ? -1l : COL_EDGE_SURFACE(p, k))
