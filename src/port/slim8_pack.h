/* the work of slim8.h; cache_files_windows.c includes this */
#include "slim8.h"
#include "slim8_never.h"
#include <stdio.h>
unsigned long port_slim8_at, port_slim8_size, port_slim8_tags;	/* the last: size of the tags as the file says, for the list below */
__attribute__((used)) unsigned long port_slim8_stats[10];	/* parts, of them slim, kept once for several, bytes before, bytes after, why not (0: done), models left out, their parts, lists kept once for several, bytes of lists after */
void port_log(char const *, ...);

static struct shader *slim8_shader(struct cache_file_tags_header const *h, long tag)
{
	long i = tag & 0xffff;
	return tag != NONE && i < h->tag_count && h->tag_instances[i].tag_index == tag ? h->tag_instances[i].base_address : NULL;
}
static int slim8_reads_all(struct shader const *s) { return s->base.type == _shader_type_transparent_glass || s->base.type == _shader_type_transparent_water; }

/* Which models of this map are never used? -1: none known. A cheats.txt can create anything (cheats.c looks for it in the same way at every new map) */
static int slim8_never(struct cache_file_tags_header const *h)
{
	unsigned i, k;

	for (i = 0; i < NUMBEROF(slim8_level); i++)
	{
		if (slim8_level[i].checksum != h->tags_checksum || slim8_level[i].size != port_slim8_tags) continue;
		for (k = 0; k < slim8_level[i].count; k++)
		{
			unsigned short tag = slim8_model[slim8_level[i].first + k];

			if (tag >= h->tag_count || h->tag_instances[tag].group_tag != MODELS_GROUP_TAG) return -1;
		}
		return i;
	}
	return -1;
}
static int slim8_is_never(int level, long tag)
{
	unsigned k;

	if (level >= 0) for (k = 0; k < slim8_level[level].count; k++) if (slim8_model[slim8_level[level].first + k] == tag) return 1;
	return 0;
}
#ifndef SLIM8_TEST
static int slim8_cheats(void)
{
	FILE *file = fopen("d:\\cheats.txt", "r");

	if (file) fclose(file);
	return file != NULL;
}
#endif

/* how: 1 slim corners; 2 also nothing of the models that are never used, and the lists of corners (read by the processor alone) with their headers moved up behind the corners, so that the free run goes on to their end */
static void slim8_pack(struct cache_file_tags_header *h, int how)
{
	IDirect3DIndexBuffer8 *x = h->index_buffers; int never = how == 2 ? slim8_never(h) : -1; unsigned long lists = 0;
	IDirect3DVertexBuffer8 *b = h->vertex_buffers; long n = h->vertex_buffer_count, i, k, g, p; unsigned long block = (unsigned long)physical_memory_get_tag_cache_base_address(), from, end = 0; char *to; int why = 1; unsigned long twins[64];	/* a bit for each part whose corners are those of another; that one's number is then in Common */

	port_slim8_at = port_slim8_size = 0; memset(port_slim8_stats, 0, sizeof port_slim8_stats); memset(twins, 0, sizeof twins);
	if (n <= 0 || n > 2048 || b[0].Data & 31) goto no;
	if (how == 2 && (h->index_buffer_count != n || (unsigned long)x & 3)) how = 1, never = -1;
	for (i = 0; i < n; i++) b[i].Common = 0;
	/* which part does each header belong to? Nothing is changed before all of it is as expected */
	for (i = 0; i < h->tag_count; i++)
	{
		struct cache_file_tag_instance const *t = &h->tag_instances[i];

		if (t->group_tag == 'obje' || t->parent_group_tags[0] == 'obje' || t->parent_group_tags[1] == 'obje')
		{	/* shields and the like are drawn over a whole model, with the model's own corners */
			struct shader *s = slim8_shader(h, ((struct object_definition const *)t->base_address)->object.modifier_shader.index);

			why = 2; if (s && slim8_reads_all(s)) goto no;
		}
		if (t->group_tag != MODELS_GROUP_TAG) continue;
		{
			struct model const *m = t->base_address;

			for (g = 0; g < m->geometries.count; g++)
			{
				struct model_geometry const *geometry = (struct model_geometry const *)m->geometries.address + g;

				for (p = 0; p < geometry->parts.count; p++)
				{
					struct model_geometry_part *part = (struct model_geometry_part *)geometry->parts.address + p; unsigned long at = (unsigned long)part->vertex_buffer.hardware_format - (unsigned long)b;

					why = 3; if (at % sizeof(*b) || at / sizeof(*b) >= (unsigned long)n || b[at / sizeof(*b)].Common) goto no;
					why = 4; if (part->vertex_buffer.type != _rasterizer_vertex_type_model_compressed || part->vertex_buffer.count <= 0 || part->vertex_buffer.count > 65536) goto no;
					b[at / sizeof(*b)].Common = (unsigned long)part;
					part->vertex_buffer.pad = 0;
					if (how == 2)
					{
						why = 6; if ((unsigned long)part->triangle_buffer.hardware_format != (unsigned long)&x[at / sizeof(*b)] || part->triangle_buffer.type != _triangle_buffer_type_precompiled_strip ||
							part->triangle_buffer.count <= 0 || part->triangle_buffer.count > 65536 || (unsigned long)part->triangle_buffer.offset != x[at / sizeof(*b)].Data) goto no;
						if (slim8_is_never(never, i)) { part->vertex_buffer.pad = 2; continue; }
					}
					if (part->shader_index >= 0 && part->shader_index < m->shaders.count)
					{
						struct shader *s = slim8_shader(h, ((struct model_shader_reference const *)m->shaders.address + part->shader_index)->shader.index);

						if (s && !slim8_reads_all(s)) part->vertex_buffer.pad = 1;	/* a wish, until all is known */
					}
				}
			}
		}
	}
	for (i = 0; i < n; i++)
	{	/* one after the other, inside the block, none over another */
		from = b[i].Data & 0x7ffffff | 0x80000000;
		why = 5; if (!b[i].Common || from & 3 || from < block || from < end) goto no;
		end = from + 32 * ((struct model_geometry_part *)b[i].Common)->vertex_buffer.count;
		if (end > block + TAG_CACHE_SIZE) goto no;
	}
	if (how == 2)
	{	/* then the headers of the lists, then the lists, in the same order */
		why = 7; if ((unsigned long)x < end) goto no;
		lists = (unsigned long)(x + n);
		for (i = 0; i < n; i++)
		{
			if (x[i].Data & 3 || x[i].Data < lists) goto no;
			lists = x[i].Data + 2 * (((struct model_geometry_part *)b[i].Common)->triangle_buffer.count + 2);
			if (lists > block + TAG_CACHE_SIZE) goto no;
		}
		for (i = 0; i < n; i++) x[i].Common = b[i].Common;	/* set again by our caller */
	}

	to = (char *)(b[0].Data & 0x7ffffff | 0x80000000);
	for (i = 0; i < n; i++)
	{
		struct vertex_buffer *v = &((struct model_geometry_part *)b[i].Common)->vertex_buffer; unsigned long const *s = (unsigned long const *)(b[i].Data & 0x7ffffff | 0x80000000);
		unsigned long *d = (unsigned long *)to, sum = v->count; int slim = v->pad == 1; long bytes = v->count * (slim ? SLIM8_STRIDE : 32);

		port_slim8_stats[0]++; port_slim8_stats[1] += slim; port_slim8_stats[3] += 32 * v->count;
		if (v->pad == 2)
		{	/* never drawn; its header stays, and points at corners that are there */
			b[i].Data = b[0].Data; b[i].Common = 0; port_slim8_stats[7]++; continue;
		}
		for (k = 0; k < v->count; k++, s += 8)
		{	/* downwards only, so nothing is written over before it is read */
			unsigned long a0 = s[0], a1 = s[1], a2 = s[2], a3 = s[3], a4 = s[4], a5 = s[5], a6 = s[6], a7 = s[7];

			d[0] = a0; d[1] = a1; d[2] = a2; d[3] = a3; d += 4;
			if (!slim) { d[0] = a4; d[1] = a5; d += 2; sum = (sum ^ a4 ^ a5 << 7) * 16777619; }
			d[0] = a6; d[1] = a7; d += 2;
			sum = ((sum ^ a0) * 16777619 ^ a1 ^ a2 << 11) * 16777619; sum = ((sum ^ a3) * 16777619 ^ a6 ^ a7 << 9) * 16777619; sum ^= sum >> 15;
		}
		v->pad = slim ? 0xb100 : 0;
		b[i].Common = sum;
		for (k = 0; k < i; k++) if (b[k].Common == sum && (how != 2 || ((struct model_geometry_part *)x[k].Common)->vertex_buffer.pad != 2) && !memcmp((void const *)(b[k].Data & 0x7ffffff | 0x80000000), to, bytes)) break;
		if (k < i) { b[i].Data = b[k].Data; b[i].Common = (unsigned long)k; twins[i >> 5] |= 1ul << (i & 31); port_slim8_stats[2]++; continue; }
		b[i].Data = b[i].Data & ~0x7ffffff | (unsigned long)to & 0x7ffffff;
		to += bytes + 31 & ~31;
	}
	port_slim8_stats[4] = (unsigned long)to - (b[0].Data & 0x7ffffff | 0x80000000);
	if (how == 2)
	{
		IDirect3DIndexBuffer8 *y = (IDirect3DIndexBuffer8 *)to; char *start = (char *)(y + n);

		memmove(y, x, n * sizeof(*y)); h->index_buffers = y; to = start;
		for (i = 0; i < n; i++)
		{
			struct model_geometry_part *part = (struct model_geometry_part *)y[i].Common; long bytes = 2 * (part->triangle_buffer.count + 2); void const *from = (void const *)y[i].Data;

			part->triangle_buffer.hardware_format = &y[i];
			if (part->vertex_buffer.pad == 2) y[i].Data = (unsigned long)start;
			else if (twins[i >> 5] >> (i & 31) & 1 && ((struct model_geometry_part *)y[b[i].Common].Common)->triangle_buffer.count == part->triangle_buffer.count && !memcmp((void const *)y[b[i].Common].Data, from, bytes))
			{	/* once for several only when the corners are the same too: body5_lists.h knows a part by its list */
				y[i].Data = y[b[i].Common].Data; port_slim8_stats[8]++;
			}
			else { memmove(to, from, bytes); y[i].Data = (unsigned long)to; to += bytes + 3 & ~3; }
			part->triangle_buffer.offset = y[i].Data;
		}
		for (i = 0; i < n; i++) if (((struct model_geometry_part *)y[i].Common)->vertex_buffer.pad == 2) ((struct model_geometry_part *)y[i].Common)->vertex_buffer.pad = 0;
		if (never >= 0) for (i = 0; i < slim8_level[never].count; i++)
		{	/* no parts, nothing to draw: should the proof be wrong, the thing is invisible */
			struct model *m = h->tag_instances[slim8_model[slim8_level[never].first + i]].base_address;

			for (g = 0; g < m->geometries.count; g++) ((struct model_geometry *)m->geometries.address + g)->parts.count = 0;
			port_slim8_stats[6]++;
		}
		port_slim8_stats[9] = to - start; end = lists;
	}
	port_slim8_at = (unsigned long)to + 4095 & ~4095; end &= ~4095;
	if (end > port_slim8_at) port_slim8_size = end - port_slim8_at;
	__asm__ volatile("wbinvd" : : : "memory");	/* the chip reads memory, not the processor's cache */
	port_log("model corners: %lu KB, now %lu; free at %08lx: %lu KB; %lu models never used", port_slim8_stats[3] >> 10, port_slim8_stats[4] >> 10, port_slim8_at, port_slim8_size >> 10, port_slim8_stats[6]);
	return;
no:
	if (how == 2) { port_log("the lists of corners stay where they are (%d)", why); slim8_pack(h, 1); return; }	/* nothing has been moved yet */
	port_slim8_stats[5] = why;	/* the pads still say nothing but 0 or a wish, which is none */
	port_log("model corners left as they are (%d)", why);
}
