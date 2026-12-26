/* The narrow form of the collision data (bsp8_node.h, bsp8_form.h) is made here, when a level is loaded. Included by cache_files.c (and by the test agents/bsp8.test.c).
   Where the room comes from: a section lies at the end of the level block: [header, corners, a few tables] [collision] [the rest]. The rest stays where it is, the collision is packed against it, upwards, in
   place, and what is in front of it moves up by the same amount. So the room is one piece without a gap, directly behind the tags, together with the hole that was there: bsp8_room.
   A section is read in two parts, the rear one first, so that at no moment anything is written into that room: it can belong to something else as long as the level is loaded.
   Models' collision is packed where it lies (it saves scattered bytes only; but there must be only one form at a time). */
typedef unsigned char bsp8_b; typedef unsigned short bsp8_h; typedef unsigned int bsp8_w;
enum { BSP8_NODES, BSP8_PLANES, BSP8_LEAVES, BSP8_REFS, BSP8_NODES2D, BSP8_SURFACES, BSP8_EDGES, BSP8_VERTICES, BSP8_ARRAYS, BSP8_SECTIONS = 32, BSP8_SECTOR = 2048 };
struct bsp8_block { bsp8_w count, address, definition; };
static bsp8_h const bsp8_wide[BSP8_ARRAYS] = { 12, 16, 8, 8, 20, 12, 24, 16 }, bsp8_half[BSP8_ARRAYS] = { 8, 16, 4, 4, 16, 8, 12, 16 }, bsp8_even[BSP8_ARRAYS] = { 8, 16, 4, 4, 16, 8, 4, 4 };
struct bsp8_section { bsp8_w offset, tables, cut, shift; };		/* tables: where in the section the eight counts and addresses are, right in front of the arrays; cut: the rear part begins here */
static struct bsp8_section bsp8_sections[BSP8_SECTIONS]; static int bsp8_section_count;
bsp8_w bsp8_room_start, bsp8_room_end;		/* unused until the next level is loaded; 0, 0: none (virtual addresses in the level block, physical = & 0x3ffffff) */

/* can all indices be written in the narrow form? By the counts alone: an index is always smaller than the count of what it points into */
static int bsp8_fits(struct bsp8_block const *b)
{
	return b[BSP8_NODES].count <= 0x3fffff && b[BSP8_PLANES].count <= 32767 && b[BSP8_LEAVES].count <= 65535 && b[BSP8_REFS].count < 0x3ffff && b[BSP8_NODES2D].count < 32767 && b[BSP8_SURFACES].count < 32767
		&& b[BSP8_EDGES].count <= 65535 && b[BSP8_VERTICES].count <= 65535;
}
/* the new places of a section's arrays; 0: they do not lie one behind the other as they always do */
static int bsp8_places(struct bsp8_block const *b, bsp8_w *to)
{
	int k; bsp8_w at = b[BSP8_VERTICES].address;

	for (k = 0; k < BSP8_ARRAYS - 1; k++) if (!b[k].count || b[k].address + b[k].count * bsp8_wide[k] != b[k + 1].address) return 0;
	to[BSP8_VERTICES] = at;
	for (k = BSP8_ARRAYS - 2; k >= 0; k--)
	{
		at = (at - b[k].count * bsp8_half[k]) & ~(bsp8_w)(bsp8_even[k] - 1); to[k] = at;
		if ((int)(at + (b[k].count - 1) * bsp8_half[k] - b[k].address - (b[k].count - 1) * bsp8_wide[k]) < 0) return 0;		/* no element may be written over one that is not yet read */
	}
	return 1;
}
static __inline bsp8_h bsp8_h_side(bsp8_w v) { return (bsp8_h)(v & 0x7fff | v >> 31 << 15); }		/* -1 stays -1 */
static __inline void bsp8_one(int k, bsp8_b const *s, bsp8_b *d, bsp8_w const *leaves)
{
	bsp8_w w[6]; int i;

	for (i = 0; i < bsp8_wide[k] / 4; i++) w[i] = ((bsp8_w const *)s)[i];
	switch (k)
	{
	case BSP8_NODES:
		for (i = 1; i < 3; i++) w[i] = w[i] == ~0u ? 0xffffff : w[i] >> 31 ? 0x800000 | w[i] & 0x3fffff | (leaves[w[i] & 0x3fffff] & 1) << 22 : w[i];
		((bsp8_w *)d)[0] = w[1] | w[2] << 24; ((bsp8_w *)d)[1] = w[2] >> 8 | w[0] << 16; break;
	case BSP8_LEAVES: ((bsp8_w *)d)[0] = w[0] & 1 | (w[0] >> 16) << 1 | w[1] << 14; break;
	case BSP8_REFS: ((bsp8_w *)d)[0] = bsp8_h_side(w[0]) | (bsp8_w)bsp8_h_side(w[1]) << 16; break;
	case BSP8_NODES2D: ((bsp8_w *)d)[0] = w[0]; ((bsp8_w *)d)[1] = w[1]; ((bsp8_w *)d)[2] = w[2]; ((bsp8_w *)d)[3] = bsp8_h_side(w[3]) | (bsp8_w)bsp8_h_side(w[4]) << 16; break;
	case BSP8_SURFACES: ((bsp8_w *)d)[0] = bsp8_h_side(w[0]) | w[1] << 16; ((bsp8_w *)d)[1] = w[2]; break;
	case BSP8_EDGES: for (i = 0; i < 3; i++) ((bsp8_w *)d)[i] = w[2 * i] & 0xffff | w[2 * i + 1] << 16; break;
	default: for (i = 0; i < 4; i++) ((bsp8_w *)d)[i] = w[i]; break;
	}
}
/* leaves before nodes: a node knows its leaves' flag. to: new places (upwards), or 0: each array stays where it begins */
static void bsp8_pack(struct bsp8_block *b, bsp8_w const *to)
{
	static bsp8_b const order[2][BSP8_ARRAYS] = { { BSP8_LEAVES, BSP8_NODES, BSP8_REFS, BSP8_NODES2D, BSP8_SURFACES, BSP8_EDGES }, { BSP8_EDGES, BSP8_SURFACES, BSP8_NODES2D, BSP8_REFS, BSP8_LEAVES, BSP8_PLANES, BSP8_NODES } }; int n, k, i;

	for (n = 0; n < (to ? 7 : 6); n++)
	{
		bsp8_b *s, *d; int count, w, h;

		k = order[to != 0][n]; count = b[k].count; w = bsp8_wide[k]; h = bsp8_half[k]; s = (bsp8_b *)b[k].address; d = to ? (bsp8_b *)to[k] : s;
		if (to) for (i = count - 1; i >= 0; i--) bsp8_one(k, s + i * w, d + i * h, (bsp8_w const *)b[BSP8_LEAVES].address);
		else for (i = 0; i < count; i++) bsp8_one(k, s + i * w, d + i * h, (bsp8_w const *)b[BSP8_LEAVES].address);
		b[k].address = (bsp8_w)d;
	}
}
/* everything that points into the front part of a section [from, until), which has moved up by shift */
static void bsp8_moved(bsp8_w *header, bsp8_w from, bsp8_w until, bsp8_w shift)
{
	bsp8_w *root, *lightmap; int i, k, n;
#define BSP8_MOVE(p) { bsp8_w *p_ = (bsp8_w *)(p); if (*p_ >= from && *p_ < until) *p_ += shift; }

	BSP8_MOVE(&header[0]); BSP8_MOVE(&header[2]); BSP8_MOVE(&header[4]);		/* the root, and two lists of vertex buffers: 12 bytes, the second word is the address */
	for (k = 1; k < 5; k += 2) for (i = 0; i < (int)header[k]; i++) BSP8_MOVE((bsp8_w *)header[k + 1] + 3 * i + 1);
	root = (bsp8_w *)header[0]; BSP8_MOVE(&root[168 / 4]); BSP8_MOVE(&root[180 / 4]);		/* collision materials, collision */
	for (k = root[260 / 4], lightmap = (bsp8_w *)root[264 / 4]; k > 0; k--, lightmap += 8)
	{
		bsp8_w *material = (bsp8_w *)lightmap[6];

		for (n = lightmap[5]; n > 0; n--, material += 64) { BSP8_MOVE(&material[48]); BSP8_MOVE(&material[53]); BSP8_MOVE(&material[62]); }		/* vertices, lightmap_vertices: their buffers; compressed_vertex_data */
	}
#undef BSP8_MOVE
}
/* at level load. What a section needs is read from its first tables. scratch: 16 KB nobody uses now. 0: some section does not fit, or is built differently */
static int bsp8_section_plan(bsp8_w offset, bsp8_w size, bsp8_w address, bsp8_b *scratch, void (*read)(bsp8_w, bsp8_w, void *))
{
	struct bsp8_section *e = &bsp8_sections[bsp8_section_count]; bsp8_w root, at, low, to[BSP8_ARRAYS]; struct bsp8_block const *b;

	if (bsp8_section_count == BSP8_SECTIONS || address & BSP8_SECTOR - 1 || size < 4 * BSP8_SECTOR) return 0;
	read(offset, BSP8_SECTOR, scratch); root = *(bsp8_w *)scratch - address;
	if (((bsp8_w *)scratch)[5] != 0x73627370 || root >= size) return 0;
	at = root & ~(BSP8_SECTOR - 1); if (at + 0x4000 > size) at = size - 0x4000 & ~(BSP8_SECTOR - 1);
	if ((int)at < 0) at = 0;
	read(offset + at, size - at < 0x4000 ? size - at : 0x4000, scratch);
	if (root < at || root + 648 > at + 0x4000 || *(bsp8_w *)(scratch + root - at + 176) != 1) return 0;
	low = *(bsp8_w *)(scratch + root - at + 180) - address;
	if (low < at || low + 96 > at + 0x4000) return 0;
	b = (struct bsp8_block const *)(scratch + low - at); if (!bsp8_fits(b)) return 0;
	e->offset = offset; e->tables = low; e->cut = low & ~(BSP8_SECTOR - 1); e->shift = 0;
	if (b[BSP8_NODES].count && bsp8_places(b, to)) e->shift = to[BSP8_NODES] - b[BSP8_NODES].address & ~(BSP8_SECTOR - 1);
	if (!e->cut || b[BSP8_NODES].address != address + low + 96) e->shift = 0;
	low = address + (e->shift < e->cut ? e->shift : e->cut); if (low < bsp8_room_end) bsp8_room_end = low;
	bsp8_section_count++;
	return 1;
}
/* a section, narrow. Returns its header */
static void *bsp8_section_load(bsp8_w offset, bsp8_w size, bsp8_w address, void (*read)(bsp8_w, bsp8_w, void *))
{
	struct bsp8_section const *e = bsp8_sections; bsp8_w cut, front, rest, to[BSP8_ARRAYS]; struct bsp8_block *b; bsp8_b *s, *d;

	while (e->offset != offset) e++;		/* every section of the level is in the table, else bsp8_n is 0 */
	cut = e->shift ? e->cut : 0; b = (struct bsp8_block *)(address + e->tables);
	read(offset + cut, size - cut, (void *)(address + cut));
	if (!e->shift) { bsp8_pack(b, 0); return (void *)address; }		/* nothing or next to nothing in it */
	front = b[BSP8_NODES].address; bsp8_places(b, to); bsp8_pack(b, to);
	/* the end of the front part, less than 2 KB + 96 bytes: from its last byte on */
	for (rest = front - address - cut, s = (bsp8_b *)front, d = s + e->shift; rest; rest--) *--d = *--s;
	read(offset, cut, (void *)(address + e->shift));
	bsp8_moved((bsp8_w *)(address + e->shift), address, front, e->shift);
	return (void *)(address + e->shift);
}
