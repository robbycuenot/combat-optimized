/* placement: where the depth buffer and the second shadow picture lie in the memory chips. Included by output.h; the switches work while
   the game runs (after a picture) and at the start. The memory is 4 chips, each with 4 banks; a bank keeps one row (4 KB over the 4 chips)
   open and opening another takes time. In a tiled area a block of 64 x 16 pixels is one row, and bank = ((tile row * tiles per row +
   column) ^ alternate ^ (tile row is odd)) & 3		(tile areas begin on a multiple of 16 KB, so the address of the area does not matter)
   O_depth_placement   0 as Direct3D: depth in the neighbouring bank, the one colour needs next in every second step to the right
                    1 depth 16 lines further down in its area: always two banks away from colour, free again long before it is needed
                    2 the same without the alternate bit: three banks away      3 without the bit and not moved: SAME bank as colour, the
   worst there is (only to measure what banks are worth) O_shadow_placement  0 as Direct3D: the shadow picture and its blurred copy lie in
   the same bank at every pixel 1..3 the copy that many banks further on, 4 in the same bank but in the new memory (to compare with) */
#ifndef PLACEMENT_ROOM
#define PLACEMENT_ROOM 0x10000ul /* behind the depth buffer, for 16 lines more (0: switch 1 and 2 do nothing) */
#endif
#ifndef PLACEMENT_GAP
#define PLACEMENT_GAP 0 /* unused blocks of 16 KB between depth and colour: only rows change, no effect expected */
#endif
static struct {
	unsigned long down, size;
	int depth, shadow;
	char *copy;
	unsigned long first;
} port_placement_is;
static unsigned long port_placement_extra(unsigned long tile, unsigned long pitch, unsigned long size) /* bytes more for a buffer */
{
	if (tile != 1) return 0;
	port_placement_is.depth = 0;
	port_placement_is.size = size;
	port_placement_is.down = 0;
	if (!port_native || PORT_OUT_H > 480) return 0;
	if ((pitch >> 8 & 3) == 2 && pitch * 16 <= PLACEMENT_ROOM)
		port_placement_is.down = pitch * 16; /* moving down changes the bank by two only with 4n + 2 tiles in a row */
	return (port_placement_is.down ? PLACEMENT_ROOM : 0) + PLACEMENT_GAP * 0x4000ul;
}
static void port_placement_depth(void)
{
	int v = port_opt[O_depth_placement];
	struct port_tile t = port_tiles[1];
	unsigned long down = v == 1 || v == 2 ? port_placement_is.down : 0;
	if (v == port_placement_is.depth || v < 0 || v > 3 || !t.memory || !port_placement_is.down) return;
	t.flags = 0x84000000 | (v < 2);
	t.size = port_placement_is.size + (down ? PLACEMENT_ROOM : 0);
	port_BlockUntilIdle();
	port_SetTile(1, 0);
	port_SetTile(1, &t);
	port_tiles[1] = t;
	port_placement_is.depth = v;
	port_depth.Data = ((unsigned long)t.memory & 0x3ffffff) + down;
	if (global_d3d_surface_z) global_d3d_surface_z->Data = port_depth.Data;
	if (global_d3d_texture_z) global_d3d_texture_z->Data = port_depth.Data;
}
static void port_placement_shadow(void)
{
	int v = port_opt[O_shadow_placement];
	unsigned long a;
	if (v == port_placement_is.shadow || v < 0 || v > 4 || PORT_OUT_H > 480 || !global_d3d_texture_shadow_primary ||
		!global_d3d_texture_shadow_secondary || !global_d3d_surface_shadow_secondary)
		return;
	if (!port_placement_is.copy)
	{
		port_placement_is.copy = MmAllocateContiguousMemoryEx(0xC000, 0, 0x3ffb000, 0x4000, 0x404); /* 32 KB and up to 3 banks */
		if (!port_placement_is.copy)
		{
			port_opt[O_shadow_placement] = 0;
			return;
		}
		port_placement_is.first = global_d3d_texture_shadow_secondary->Data;
	}
	a = v ? ((unsigned long)port_placement_is.copy & 0x3ffffff) + ((global_d3d_texture_shadow_primary->Data + v * 0x1000) & 0x3000)
		  : port_placement_is.first;
	port_BlockUntilIdle();
	global_d3d_texture_shadow_secondary->Data = a;
	global_d3d_surface_shadow_secondary->Data = a;
	port_placement_is.shadow = v;
}
