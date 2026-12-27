/* slim_corners: model corners without what no program of the chip reads. A corner is 32 bytes: place 12, normal 4, binormal 4, tangent 4, texture 4, bones 2, weight 2. Binormal and tangent are read only by the
   programs for glass that reflects and for water; every other part of a model keeps 24 bytes: place, normal, texture, bones, weight, all bit for bit. Parts that are the same twice are kept once. Done once per
   map, in place, before Direct3D is told of the corners; what is left over is ONE run without gaps, physically too, behind the last corner. Chosen when a map loads, never while it is played.
   A slim part says so in vertex_buffer.pad (port_one_bone keeps its answer in the low byte) */
#pragma once
#define SLIM_STRIDE 24
#define SLIM(v) (((v)->pad & 0xff00) == 0xb100 && (v)->type == _rasterizer_vertex_type_model_compressed)
#define SLIM_SIZE(v) (SLIM(v) ? SLIM_STRIDE : 32)	/* from one corner to the next; bones and weight are always the last four bytes */
extern unsigned long port_slim_at, port_slim_size;	/* the free run, whole pages (behind the corners; with 2 behind the lists of corners); size 0: none. Whoever uses it must have let go before the next map loads (scenario_tags_load writes over it) */
