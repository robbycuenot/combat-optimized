/* The narrow form of the collision data (packed_bsp_nodes.h, packed_bsp_surfaces.h) is made here, when a level is loaded. Included by cache_files.c (and by an offline check that is not in the repository).
   Where the room comes from: a section lies at the end of the level block: [header, corners, a few tables] [collision] [the rest]. The rest stays where it is, the collision is packed against it, upwards, in
   place, and what is in front of it moves up by the same amount. So the room is one piece without a gap, directly behind the tags, together with the hole that was there: packed_bsp_room.
   A section is read in two parts, the rear one first, so that at no moment anything is written into that room: it can belong to something else as long as the level is loaded.
   Models' collision is packed where it lies (it saves scattered bytes only; but there must be only one form at a time). */
typedef unsigned char packed_bsp_b; typedef unsigned short packed_bsp_h; typedef unsigned int packed_bsp_w;
enum { PACKED_BSP_NODES, PACKED_BSP_PLANES, PACKED_BSP_LEAVES, PACKED_BSP_REFS, PACKED_BSP_NODES2D, PACKED_BSP_SURFACES, PACKED_BSP_EDGES, PACKED_BSP_VERTICES, PACKED_BSP_ARRAYS, PACKED_BSP_SECTIONS = 32, PACKED_BSP_SECTOR = 2048 };
struct packed_bsp_block { packed_bsp_w count, address, definition; };
static packed_bsp_h const packed_bsp_wide[PACKED_BSP_ARRAYS] = { 12, 16, 8, 8, 20, 12, 24, 16 }, packed_bsp_half[PACKED_BSP_ARRAYS] = { 8, 16, 4, 4, 16, 8, 12, 16 }, packed_bsp_even[PACKED_BSP_ARRAYS] = { 8, 16, 4, 4, 16, 8, 4, 4 };
struct packed_bsp_section { packed_bsp_w offset, tables, cut, shift; };		/* tables: where in the section the eight counts and addresses are, right in front of the arrays; cut: the rear part begins here */
static struct packed_bsp_section packed_bsp_sections[PACKED_BSP_SECTIONS]; static int packed_bsp_section_count;
packed_bsp_w packed_bsp_room_start, packed_bsp_room_end;		/* unused until the next level is loaded; 0, 0: none (virtual addresses in the level block, physical = & 0x3ffffff) */

/* can all indices be written in the narrow form? By the counts alone: an index is always smaller than the count of what it points into */
static int packed_bsp_fits(struct packed_bsp_block const *b)
{
	return b[PACKED_BSP_NODES].count <= 0x3fffff && b[PACKED_BSP_PLANES].count <= 32767 && b[PACKED_BSP_LEAVES].count <= 65535 && b[PACKED_BSP_REFS].count < 0x3ffff && b[PACKED_BSP_NODES2D].count < 32767 && b[PACKED_BSP_SURFACES].count < 32767
		&& b[PACKED_BSP_EDGES].count <= 65535 && b[PACKED_BSP_VERTICES].count <= 65535;
}
/* the new places of a section's arrays; 0: they do not lie one behind the other as they always do */
static int packed_bsp_places(struct packed_bsp_block const *b, packed_bsp_w *to)
{
	int k; packed_bsp_w at = b[PACKED_BSP_VERTICES].address;

	for (k = 0; k < PACKED_BSP_ARRAYS - 1; k++) if (!b[k].count || b[k].address + b[k].count * packed_bsp_wide[k] != b[k + 1].address) return 0;
	to[PACKED_BSP_VERTICES] = at;
	for (k = PACKED_BSP_ARRAYS - 2; k >= 0; k--)
	{
		at = (at - b[k].count * packed_bsp_half[k]) & ~(packed_bsp_w)(packed_bsp_even[k] - 1); to[k] = at;
		if ((int)(at + (b[k].count - 1) * packed_bsp_half[k] - b[k].address - (b[k].count - 1) * packed_bsp_wide[k]) < 0) return 0;		/* no element may be written over one that is not yet read */
	}
	return 1;
}
static __inline packed_bsp_h packed_bsp_h_side(packed_bsp_w v) { return (packed_bsp_h)(v & 0x7fff | v >> 31 << 15); }		/* -1 stays -1 */
static __inline void packed_bsp_one(int k, packed_bsp_b const *s, packed_bsp_b *d, packed_bsp_w const *leaves)
{
	packed_bsp_w w[6]; int i;

	for (i = 0; i < packed_bsp_wide[k] / 4; i++) w[i] = ((packed_bsp_w const *)s)[i];
	switch (k)
	{
	case PACKED_BSP_NODES:
		for (i = 1; i < 3; i++) w[i] = w[i] == ~0u ? 0xffffff : w[i] >> 31 ? 0x800000 | w[i] & 0x3fffff | (leaves[w[i] & 0x3fffff] & 1) << 22 : w[i];
		((packed_bsp_w *)d)[0] = w[1] | w[2] << 24; ((packed_bsp_w *)d)[1] = w[2] >> 8 | w[0] << 16; break;
	case PACKED_BSP_LEAVES: ((packed_bsp_w *)d)[0] = w[0] & 1 | (w[0] >> 16) << 1 | w[1] << 14; break;
	case PACKED_BSP_REFS: ((packed_bsp_w *)d)[0] = packed_bsp_h_side(w[0]) | (packed_bsp_w)packed_bsp_h_side(w[1]) << 16; break;
	case PACKED_BSP_NODES2D: ((packed_bsp_w *)d)[0] = w[0]; ((packed_bsp_w *)d)[1] = w[1]; ((packed_bsp_w *)d)[2] = w[2]; ((packed_bsp_w *)d)[3] = packed_bsp_h_side(w[3]) | (packed_bsp_w)packed_bsp_h_side(w[4]) << 16; break;
	case PACKED_BSP_SURFACES: ((packed_bsp_w *)d)[0] = packed_bsp_h_side(w[0]) | w[1] << 16; ((packed_bsp_w *)d)[1] = w[2]; break;
	case PACKED_BSP_EDGES: for (i = 0; i < 3; i++) ((packed_bsp_w *)d)[i] = w[2 * i] & 0xffff | w[2 * i + 1] << 16; break;
	default: for (i = 0; i < 4; i++) ((packed_bsp_w *)d)[i] = w[i]; break;
	}
}
/* leaves before nodes: a node knows its leaves' flag. to: new places (upwards), or 0: each array stays where it begins */
static void packed_bsp_pack(struct packed_bsp_block *b, packed_bsp_w const *to)
{
	static packed_bsp_b const order[2][PACKED_BSP_ARRAYS] = { { PACKED_BSP_LEAVES, PACKED_BSP_NODES, PACKED_BSP_REFS, PACKED_BSP_NODES2D, PACKED_BSP_SURFACES, PACKED_BSP_EDGES }, { PACKED_BSP_EDGES, PACKED_BSP_SURFACES, PACKED_BSP_NODES2D, PACKED_BSP_REFS, PACKED_BSP_LEAVES, PACKED_BSP_PLANES, PACKED_BSP_NODES } }; int n, k, i;

	for (n = 0; n < (to ? 7 : 6); n++)
	{
		packed_bsp_b *s, *d; int count, w, h;

		k = order[to != 0][n]; count = b[k].count; w = packed_bsp_wide[k]; h = packed_bsp_half[k]; s = (packed_bsp_b *)b[k].address; d = to ? (packed_bsp_b *)to[k] : s;
		if (to) for (i = count - 1; i >= 0; i--) packed_bsp_one(k, s + i * w, d + i * h, (packed_bsp_w const *)b[PACKED_BSP_LEAVES].address);
		else for (i = 0; i < count; i++) packed_bsp_one(k, s + i * w, d + i * h, (packed_bsp_w const *)b[PACKED_BSP_LEAVES].address);
		b[k].address = (packed_bsp_w)d;
	}
}
/* everything that points into the front part of a section [from, until), which has moved up by shift */
static void packed_bsp_moved(packed_bsp_w *header, packed_bsp_w from, packed_bsp_w until, packed_bsp_w shift)
{
	packed_bsp_w *root, *lightmap; int i, k, n;
#define PACKED_BSP_MOVE(p) { packed_bsp_w *p_ = (packed_bsp_w *)(p); if (*p_ >= from && *p_ < until) *p_ += shift; }

	PACKED_BSP_MOVE(&header[0]); PACKED_BSP_MOVE(&header[2]); PACKED_BSP_MOVE(&header[4]);		/* the root, and two lists of vertex buffers: 12 bytes, the second word is the address */
	for (k = 1; k < 5; k += 2) for (i = 0; i < (int)header[k]; i++) PACKED_BSP_MOVE((packed_bsp_w *)header[k + 1] + 3 * i + 1);
	root = (packed_bsp_w *)header[0]; PACKED_BSP_MOVE(&root[168 / 4]); PACKED_BSP_MOVE(&root[180 / 4]);		/* collision materials, collision */
	for (k = root[260 / 4], lightmap = (packed_bsp_w *)root[264 / 4]; k > 0; k--, lightmap += 8)
	{
		packed_bsp_w *material = (packed_bsp_w *)lightmap[6];

		for (n = lightmap[5]; n > 0; n--, material += 64) { PACKED_BSP_MOVE(&material[48]); PACKED_BSP_MOVE(&material[53]); PACKED_BSP_MOVE(&material[62]); }		/* vertices, lightmap_vertices: their buffers; compressed_vertex_data */
	}
#undef PACKED_BSP_MOVE
}
/* at level load. What a section needs is read from its first tables. scratch: 16 KB nobody uses now. 0: some section does not fit, or is built differently */
static int packed_bsp_section_plan(packed_bsp_w offset, packed_bsp_w size, packed_bsp_w address, packed_bsp_b *scratch, void (*read)(packed_bsp_w, packed_bsp_w, void *))
{
	struct packed_bsp_section *e = &packed_bsp_sections[packed_bsp_section_count]; packed_bsp_w root, at, low, to[PACKED_BSP_ARRAYS]; struct packed_bsp_block const *b;

	if (packed_bsp_section_count == PACKED_BSP_SECTIONS || address & PACKED_BSP_SECTOR - 1 || size < 4 * PACKED_BSP_SECTOR) return 0;
	read(offset, PACKED_BSP_SECTOR, scratch); root = *(packed_bsp_w *)scratch - address;
	if (((packed_bsp_w *)scratch)[5] != 0x73627370 || root >= size) return 0;
	at = root & ~(PACKED_BSP_SECTOR - 1); if (at + 0x4000 > size) at = size - 0x4000 & ~(PACKED_BSP_SECTOR - 1);
	if ((int)at < 0) at = 0;
	read(offset + at, size - at < 0x4000 ? size - at : 0x4000, scratch);
	if (root < at || root + 648 > at + 0x4000 || *(packed_bsp_w *)(scratch + root - at + 176) != 1) return 0;
	low = *(packed_bsp_w *)(scratch + root - at + 180) - address;
	if (low < at || low + 96 > at + 0x4000) return 0;
	b = (struct packed_bsp_block const *)(scratch + low - at); if (!packed_bsp_fits(b)) return 0;
	e->offset = offset; e->tables = low; e->cut = low & ~(PACKED_BSP_SECTOR - 1); e->shift = 0;
	if (b[PACKED_BSP_NODES].count && packed_bsp_places(b, to)) e->shift = to[PACKED_BSP_NODES] - b[PACKED_BSP_NODES].address & ~(PACKED_BSP_SECTOR - 1);
	if (!e->cut || b[PACKED_BSP_NODES].address != address + low + 96) e->shift = 0;
	low = address + (e->shift < e->cut ? e->shift : e->cut); if (low < packed_bsp_room_end) packed_bsp_room_end = low;
	packed_bsp_section_count++;
	return 1;
}
/* the first address the reading and packing of this section writes to */
static packed_bsp_w packed_bsp_section_low(packed_bsp_w offset, packed_bsp_w address)
{
	struct packed_bsp_section const *e = packed_bsp_sections;

	while (e->offset != offset) e++;
	return address + (e->shift < e->cut ? e->shift : e->cut);
}
/* a section, narrow. Returns its header */
static void *packed_bsp_section_load(packed_bsp_w offset, packed_bsp_w size, packed_bsp_w address, void (*read)(packed_bsp_w, packed_bsp_w, void *))
{
	struct packed_bsp_section const *e = packed_bsp_sections; packed_bsp_w cut, front, rest, to[PACKED_BSP_ARRAYS]; struct packed_bsp_block *b; packed_bsp_b *s, *d;

	while (e->offset != offset) e++;		/* every section of the level is in the table, else packed_bsp_n is 0 */
	cut = e->shift ? e->cut : 0; b = (struct packed_bsp_block *)(address + e->tables);
	read(offset + cut, size - cut, (void *)(address + cut));
	if (!e->shift) { packed_bsp_pack(b, 0); return (void *)address; }		/* nothing or next to nothing in it */
	front = b[PACKED_BSP_NODES].address; packed_bsp_places(b, to); packed_bsp_pack(b, to);
	/* the end of the front part, less than 2 KB + 96 bytes: from its last byte on */
	for (rest = front - address - cut, s = (packed_bsp_b *)front, d = s + e->shift; rest; rest--) *--d = *--s;
	read(offset, cut, (void *)(address + e->shift));
	packed_bsp_moved((packed_bsp_w *)(address + e->shift), address, front, e->shift);
	return (void *)(address + e->shift);
}
