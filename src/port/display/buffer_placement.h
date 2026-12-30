/* placement: where the depth buffer and the second shadow picture lie in the memory chips. Included by output.h; the switches work while
   the game runs (after a picture) and at the start. The memory is 4 chips, each with 4 banks; a bank keeps one row (4 KB over the 4 chips)
   open and opening another takes time. In a tiled area a block of 64 x 16 pixels is one row, and
      bank = ((tile row * tiles per row + column) ^ alternate ^ (tile row is odd)) & 3
   (tile areas begin on a multiple of 16 KB, so the address of the area does not matter)

   O_depth_placement
      0 as Direct3D: depth in the neighbouring bank, the one colour needs next in every second step to the right
      1 depth 16 lines further down in its area: always two banks away from colour, free again long before it is needed
      2 the same without the alternate bit: three banks away
      3 without the bit and not moved: SAME bank as colour, the worst there is (only to measure what banks are worth)
   O_depth_banks_1080 (1920 x 1080: 32 blocks in a row, so moving down changes nothing. But a line is 8192 bytes long and 7680 are used:
   the depth can lie two blocks further to the right, in memory that is there already)
      0 as Direct3D
      1 two blocks to the right and without the alternate bit: always two banks away from colour
      2 only two blocks to the right
      3 only without the bit: the SAME bank as colour (to measure what banks are worth)
   O_shadow_placement
      0 as Direct3D: the shadow picture and its blurred copy lie in the same bank at every pixel
      1..3 the copy that many banks further on
      4 in the same bank but in the new memory (to compare with) */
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
	port_depth.Data = PHYSICAL(t.memory) + down;
	if (global_d3d_surface_z) global_d3d_surface_z->Data = port_depth.Data;
	if (global_d3d_texture_z) global_d3d_texture_z->Data = port_depth.Data;
}
static void port_placement_depth_1080(void)
{
	static int is;
	int v = port_opt[O_depth_banks_1080];
	struct port_tile t = port_tiles[1];
	unsigned long right = v == 1 || v == 2 ? 512 : 0;
	if (v == is || v < 0 || v > 3 || !PORT_1080 || !port_native || !t.memory || port_depth_lent || t.pitch != 8192 || PORT_OUT_W * 4 + 512 > 8192) return;
	t.flags = 0x84000000 | !(v & 1);
	port_BlockUntilIdle();
	port_SetTile(1, 0);
	port_SetTile(1, &t);
	port_tiles[1] = t;
	is = v;
	port_depth.Data = PHYSICAL(t.memory) + right;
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
		port_placement_is.copy = CHIP_MEMORY(0xC000, 0x4000); /* 32 KB and up to 3 banks */
		if (!port_placement_is.copy)
		{
			port_opt[O_shadow_placement] = 0;
			return;
		}
		port_placement_is.first = global_d3d_texture_shadow_secondary->Data;
	}
	a = v ? PHYSICAL(port_placement_is.copy) + ((global_d3d_texture_shadow_primary->Data + v * 0x1000) & 0x3000) : port_placement_is.first;
	port_BlockUntilIdle();
	global_d3d_texture_shadow_secondary->Data = a;
	global_d3d_surface_shadow_secondary->Data = a;
	port_placement_is.shadow = v;
}
