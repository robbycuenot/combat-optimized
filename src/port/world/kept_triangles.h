/* The corner numbers of the visible triangles, kept from picture to picture. Every wall material has its own place in one long list (where its surfaces are in the level's list), filled from the
   front with the ones that are visible. While the camera moves, four of five materials show exactly the triangles of the picture before: nothing is copied for those. The passes find the list through
   the game's own list for this picture: the number of a run's first triangle, counted from there, leads to it. (The list in main memory is only read by the processor, while a pass is sent.)
   Included by structure_render.c. Level data never changes while it is loaded; the mark is in the level itself, so another one, or the same loaded again, does not have it. */
__declspec(dllimport) void *__stdcall MmAllocateContiguousMemoryEx(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
__declspec(dllimport) void __stdcall MmFreeContiguousMemory(void *);
static struct port_kept_lists
{
	struct structure_bsp *bsp; long mark, size, usable;
	char *memory;
	struct rasterizer_triangle *triangles;		/* one for each surface */
	unsigned long *flags;						/* the surfaces that were visible when a material was copied */
	long *counts;								/* for each material how many of them, NONE: nothing yet */
	short *first_material;						/* for each lightmap */
} port_kept_of[4], *port_kept_now = port_kept_of;		/* in split screen every window has lists of its own: four cameras never see the same */
#define port_kept (*port_kept_now)
enum { PORT_KEPT_LARGEST = 128 * 1024 };		/* the most for each window after the first: the large levels of co-op have no memory to spare */

/* TRUE: there is room, and the level is what is expected: the materials share all surfaces between them, in order */
static boolean port_kept_level(struct structure_bsp *bsp, struct rasterizer_triangle const *base)
{
	static long marks; long lightmap_index, material_index, surfaces = 0, materials = 0, size, words = BIT_VECTOR_SIZE_IN_LONGS(bsp->surfaces.count); char *p;

	port_kept.bsp = bsp; port_kept.mark = bsp->render_unused[1] = (bsp->render_unused[1] & ~255) == 0x6b657000 ? bsp->render_unused[1] : 0x6b657000 + (++marks & 255); port_kept.usable = FALSE;

	for (lightmap_index = 0; lightmap_index < bsp->lightmaps.count; lightmap_index++)
	{
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&bsp->lightmaps, lightmap_index, struct structure_lightmap);
		for (material_index = 0; material_index < lightmap->materials.count; material_index++, materials++)
		{
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);
			if (material->first_surface_index != surfaces || material->surface_count < 0) return FALSE;
			surfaces += material->surface_count;
		}
	}
	if (surfaces != bsp->surfaces.count || materials > 32767 || !surfaces) return FALSE;

	size = 64 + surfaces * sizeof(struct rasterizer_triangle) + (words + materials + bsp->lightmaps.count) * 4;
#if PORT_OFFCHECK
	{ static char room[400 * 1024] __attribute__((aligned(32))); port_kept.memory = room; if (size > sizeof(room)) return FALSE; }
#else
	if (size > port_kept.size)
	{
		if (port_kept.memory) MmFreeContiguousMemory(port_kept.memory);
		port_kept.size = 0;
		if (!(port_kept.memory = MmAllocateContiguousMemoryEx(size, 0, 0x3ffb000, 0x1000, 4))) return FALSE;		/* as it was, then */
		port_kept.size = size;
	}
#endif
	p = port_kept.memory;
	port_kept.flags = (unsigned long *)p; p += words * 4;
	port_kept.counts = (long *)p; p += materials * 4;
	port_kept.first_material = (short *)p; p += bsp->lightmaps.count * 4;
	p = (char *)(((unsigned long)p + 31) & ~31ul);
	if ((p - (char const *)base) % (long)sizeof(struct rasterizer_triangle)) p += 2;
	if ((p - (char const *)base) % (long)sizeof(struct rasterizer_triangle)) p += 2;		/* a whole number of triangles away from the game's list */
	port_kept.triangles = (struct rasterizer_triangle *)p;
	memset(port_kept.counts, NONE, materials * 4);
	for (lightmap_index = 0, materials = 0; lightmap_index < bsp->lightmaps.count; lightmap_index++)
	{
		port_kept.first_material[lightmap_index] = (short)materials;
		materials += TAG_BLOCK_GET_ELEMENT(&bsp->lightmaps, lightmap_index, struct structure_lightmap)->materials.count;
	}
	return port_kept.usable = TRUE;
}

/* the visible triangles of the runs; base: the game's list for this picture, which stays empty. FALSE: nothing done */
static boolean port_kept_make(struct structure_bsp *bsp, struct rasterizer_triangle const *base)
{
	struct surface_run *run = surface_runs, *last_run = run + surface_run_count; unsigned long const *flags = render.environment_surface_flags; unsigned long *kept;
	struct structure_surface const *surfaces = (struct structure_surface const *)bsp->surfaces.address; long index = 0, away;

	port_kept_now = port_kept_of + (WINDOW_SAVING(4) && render.window_index > 0 && bsp->surfaces.count * (long)sizeof(struct rasterizer_triangle) < PORT_KEPT_LARGEST ? render.window_index & 3 : 0);
	if (port_marked.count == NONE || surface_run_count == NONE || !base) return FALSE;
	if (port_kept.bsp != bsp || port_kept.mark != bsp->render_unused[1]) { port_kept_level(bsp, base); return FALSE; }		/* from the next picture on: the runs have no material numbers yet */
	if (!port_kept.usable) return FALSE;
	away = (char *)port_kept.triangles - (char *)base;
	if (away % (long)sizeof(struct rasterizer_triangle)) return FALSE;
	away /= (long)sizeof(struct rasterizer_triangle);
	kept = port_kept.flags;

	for (; run < last_run; run++)
	{
		long first = run->material->first_surface_index, end = run->end_surface_index, first_word = first >> 5, last_word = (end - 1) >> 5, start, count = run->triangle_count;
		unsigned long first_mask = ~0ul << (first & 31), last_mask = ~0ul >> (31 - ((end - 1) & 31)), different;
		long *known = &port_kept.counts[run->material_number]; struct rasterizer_triangle *list = port_kept.triangles + first;

		while (index > 0 && port_marked.words[index - 1].word >= first_word) index--;		/* a word can belong to two */
		while (port_marked.words[index].word < first_word) index++;
		start = index; different = *known ^ count;
		for (; !different && index < port_marked.count && port_marked.words[index].word <= last_word; index++)
		{	/* as many as before, and all of them were visible before: the same ones */
			long word = port_marked.words[index].word; unsigned long mask = ~0ul;
			if (index + 6 < port_marked.count) _mm_prefetch((char const *)&kept[port_marked.words[index + 6].word], _MM_HINT_T0);
			if (word == first_word) mask = first_mask;
			if (word == last_word) mask &= last_mask;
			different = (flags[word] ^ kept[word]) & mask;
		}
		if (!different && count * 3 <= 0x3fe)
		{	/* the first pass would fetch a short list only for itself (port_DrawIndexedVertices), and the next ones again; long ones are left to the first pass */
			char const *line = (char const *)list, *end_line = (char const *)(list + count);
			while (line < end_line)
			{
				char const *stop = (char const *)(((unsigned long)line | 4095) + 1);
				(void)*(char volatile const *)line;		/* nothing is fetched ahead from a page that the processor has not looked up */
				if (stop > end_line) stop = end_line;
				for (line += 32; line < stop; line += 32) _mm_prefetch(line, _MM_HINT_T0);
				line = stop;
			}
		}
		else if (different)
		{
			char *out = (char *)list, *last_out = (char *)(port_kept.triangles + end); long word;
			for (index = start, word = first_word; word <= last_word; word++) if (kept[word]) kept[word] &= ~((word == first_word ? first_mask : ~0ul) & (word == last_word ? last_mask : ~0ul));
			*known = count;
			for (; index < port_marked.count && port_marked.words[index].word <= last_word; index++)
			{
				unsigned long mask = ~0ul, bits; char const *in;
				word = port_marked.words[index].word; in = (char const *)&surfaces[word * 32];
				if (word == first_word) mask = first_mask;
				if (word == last_word) mask &= last_mask;
				if (index + 1 < port_marked.count && port_marked.words[index + 1].word <= last_word)
				{
					long next_word = port_marked.words[index + 1].word; unsigned long next_bits = flags[next_word]; char const *next = (char const *)&surfaces[next_word * 32], *last = next + (31 - __builtin_clzl(next_bits)) * 6 + 5;
					for (next += __builtin_ctzl(next_bits) * 6; next < last; next += 32) _mm_prefetch(next, _MM_HINT_NTA);
					_mm_prefetch(last, _MM_HINT_NTA);
				}
				bits = flags[word] & mask; kept[word] |= bits;
				while (bits)
				{	/* as structure_render_copy_marked_triangles */
					long at = __builtin_ctzl(bits), size, offset = 0; unsigned long rest = ~(bits >> at); long row = rest ? __builtin_ctzl(rest) : 32; char const *from = in + at * 6;
					bits = at + row >= 32 ? 0 : bits & ~0ul << (at + row); size = row * 6;
					if (last_out - out >= size + 16) do { _mm_storeu_ps((float *)(out + offset), _mm_loadu_ps((float const *)(from + offset))); offset += 16; } while (offset < size);
					else for (; offset < size; offset += 2) *(short *)(out + offset) = *(short const *)(from + offset);
					out += size;
				}
			}
		}
		if (index) index--;
		run->first_triangle_index = away + first;
	}
	return TRUE;
}
