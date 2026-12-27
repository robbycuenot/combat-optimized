/* which runs of a part can be seen (strips.h). In rasterizer_xbox_models.c, after port_planes */
#pragma once
#include "port/models/strips.h"
#define STRIPS_HERE (PORT_OUT_H <= 480 && !local_environment_fog_screen_flag && !local_sky_flag && !render.camera.mirrored && !TEST_FLAG(local_parameters->geometry_flags, _rasterizer_geometry_no_zbuffer_bit) && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)

static struct strips_part const *strips_find(struct triangle_buffer const *triangles, long triangle_count, struct vertex_buffer const *vertices, int asked)
{
	if (!triangles || !triangles->hardware_format || triangles->type != _triangle_buffer_type_precompiled_strip || triangle_count <= 0 || triangle_count > 6000 ||
		!vertices || vertices->type != _rasterizer_vertex_type_model_compressed || !vertices->hardware_format) return NULL;
	return strips_get((unsigned short const *)(((IDirect3DIndexBuffer8 *)triangles->hardware_format)->Data & 0x7ffffff | 0x80000000), triangle_count + 2,
		(char const *)(((IDirect3DVertexBuffer8 *)vertices->hardware_format)->Data & 0x7ffffff | 0x80000000) + SLIM(vertices), asked);	/* an odd place: slim corners */
}

/* sets a bit for each run that may be seen, and says how many. A run is out when it is wholly beyond one side of the picture, or when the eye is behind all of its triangles. Both with
   something to spare for the chip's rounding */
struct strips_bone { __m128 x, y, z, at; float eye[3], scale; };	/* the picture's sides and the eye as a bone sees them */
static void strips_place(struct strips_bone *b, float const *m)	/* scale, forward, left, up, position */
{
	__m128 X = _mm_load_ps(port_planes[0]), Y = _mm_load_ps(port_planes[1]), Z = _mm_load_ps(port_planes[2]), S = _mm_set1_ps(m[0]); float d[3], over = 1.f / m[0]; int k;

	b->scale = m[0];
	b->x = _mm_mul_ps(S, _mm_add_ps(_mm_add_ps(_mm_mul_ps(X, _mm_set1_ps(m[1])), _mm_mul_ps(Y, _mm_set1_ps(m[2]))), _mm_mul_ps(Z, _mm_set1_ps(m[3]))));
	b->y = _mm_mul_ps(S, _mm_add_ps(_mm_add_ps(_mm_mul_ps(X, _mm_set1_ps(m[4])), _mm_mul_ps(Y, _mm_set1_ps(m[5]))), _mm_mul_ps(Z, _mm_set1_ps(m[6]))));
	b->z = _mm_mul_ps(S, _mm_add_ps(_mm_add_ps(_mm_mul_ps(X, _mm_set1_ps(m[7])), _mm_mul_ps(Y, _mm_set1_ps(m[8]))), _mm_mul_ps(Z, _mm_set1_ps(m[9]))));
	b->at = _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(X, _mm_set1_ps(m[10])), _mm_mul_ps(Y, _mm_set1_ps(m[11]))), _mm_mul_ps(Z, _mm_set1_ps(m[12]))), _mm_add_ps(_mm_load_ps(port_planes[3]), _mm_set1_ps(0.002f)));
	d[0] = global_window_parameters.camera.position.x - m[10]; d[1] = global_window_parameters.camera.position.y - m[11]; d[2] = global_window_parameters.camera.position.z - m[12];
	for (k = 0; k < 3; k++) b->eye[k] = (d[0]*m[1 + 3*k] + d[1]*m[2 + 3*k] + d[2]*m[3 + 3*k]) * over;
}

/* a turn and nothing else: no mirror, no stretching; only then do the cone and the eye agree with what the chip gets */
static int strips_turn(float const *m)
{
	float a = m[1]*m[1] + m[2]*m[2] + m[3]*m[3], b = m[4]*m[4] + m[5]*m[5] + m[6]*m[6], c = m[7]*m[7] + m[8]*m[8] + m[9]*m[9];
	float d = m[1]*(m[5]*m[9] - m[6]*m[8]) - m[2]*(m[4]*m[9] - m[6]*m[7]) + m[3]*(m[4]*m[8] - m[5]*m[7]);

	return a > 0.999f && a < 1.001f && b > 0.999f && b < 1.001f && c > 0.999f && c < 1.001f && d > 0.998f && d < 1.002f;
}

static int strips_look(struct strips_part const *part, unsigned long *mask)
{
	struct render_skinning const *skinning = &local_parameters->skinning; struct strips_run const *r = part->run; int i, seen = 0; struct strips_bone bones[64]; unsigned long known[2] = { 0, 0 };

	for (i = 0; i < part->runs + 31 >> 5; i++) mask[i] = 0;
	strips_looked += part->runs;
	for (i = 0; i < part->runs; i++, r++)
	{
		int bone = r->bone;

		_mm_prefetch((char const *)(r + 4), _MM_HINT_NTA);
		if (bone < skinning->node_matrix_count && bone < 64)
		{
			struct strips_bone *b = &bones[bone]; __m128 out; float x, y, z, along, past;

			if (!(known[bone >> 5] >> (bone & 31) & 1))
			{
				float const *m = (float const *)&skinning->node_matrices[bone];

				if (!(m[0] > 0.01f) || !strips_turn(m)) goto seen;
				known[bone >> 5] |= 1ul << (bone & 31); strips_place(b, m);
			}
			out = _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(b->x, _mm_set1_ps(r->centre[0])), _mm_mul_ps(b->y, _mm_set1_ps(r->centre[1]))), _mm_mul_ps(b->z, _mm_set1_ps(r->centre[2]))),
				_mm_add_ps(b->at, _mm_set1_ps(r->radius * b->scale)));
			if (_mm_movemask_ps(out)) continue;
			x = r->centre[0] - b->eye[0]; y = r->centre[1] - b->eye[1]; z = r->centre[2] - b->eye[2];
			along = x*r->axis[0] + y*r->axis[1] + z*r->axis[2]; past = along - r->back;
			if (past > 0.f && past*past*r->open*r->open > (x*x + y*y + z*z)*1.00001f - along*along) continue;
		}
seen:
		mask[i >> 5] |= 1ul << (i & 31); seen++;
	}
	return seen;
}

/* is a shader that is drawn at once, and all its layers, seen from one side only? */
static int strips_one_sided(struct shader const *shader)
{
	int i;

	if (shader->base.type == _shader_type_transparent_generic)
	{
		struct shader_transparent_generic const *generic = shader_transparent_generic_get(shader);

		if (TEST_FLAG(generic->generic.flags, _shader_transparent_generic_two_sided_bit)) return FALSE;
		for (i = 0; i < generic->generic.extra_layers.count; i++)
			if (!strips_one_sided(shader_definition_get(TAG_BLOCK_GET_ELEMENT(&generic->generic.extra_layers, i, struct tag_reference)->index))) return FALSE;
		return TRUE;
	}
	if (shader->base.type == _shader_type_transparent_chicago)
	{
		struct shader_transparent_chicago const *chicago = shader_transparent_chicago_get(shader);

		if (TEST_FLAG(chicago->chicago.flags, _shader_transparent_chicago_two_sided_bit)) return FALSE;
		for (i = 0; i < chicago->chicago.extra_layers.count; i++)
			if (!strips_one_sided(shader_definition_get(TAG_BLOCK_GET_ELEMENT(&chicago->chicago.extra_layers, i, struct tag_reference)->index))) return FALSE;
		return TRUE;
	}
	return FALSE;
}

/* its pictures stay in memory, or come in, as if it had been drawn */
static void strips_textures(struct shader const *shader, short permutation)
{
	struct tag_block const *maps, *layers; int i;

	if (shader->base.type == _shader_type_transparent_generic) { maps = &shader_transparent_generic_get(shader)->generic.maps; layers = &shader_transparent_generic_get(shader)->generic.extra_layers; }
	else { maps = &shader_transparent_chicago_get(shader)->chicago.maps; layers = &shader_transparent_chicago_get(shader)->chicago.extra_layers; }
	for (i = 0; i < maps->count && i < 4; i++)
	{
		long group = shader->base.type == _shader_type_transparent_generic ? TAG_BLOCK_GET_ELEMENT(maps, i, struct shader_transparent_generic_map)->map.index : TAG_BLOCK_GET_ELEMENT(maps, i, struct shader_transparent_chicago_map)->map.index;
		struct bitmap_data *bitmap;

		if (group == NONE || bitmap_group_get(group)->bitmaps.count <= 0) continue;
		bitmap = bitmap_group_try_and_get_bitmap(group, (short)(permutation % bitmap_group_get(group)->bitmaps.count));
		if (bitmap) _texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE);
	}
	for (i = 0; i < layers->count; i++) strips_textures(shader_definition_get(TAG_BLOCK_GET_ELEMENT(layers, i, struct tag_reference)->index), permutation);
}

/* a small part that is drawn or not: is there nothing of it to be seen? */
static int strips_nothing(struct triangle_buffer const *triangles, long triangle_count, struct vertex_buffer const *vertices)
{
	struct strips_part const *part = triangle_count <= 64 ? strips_find(triangles, triangle_count, vertices, STRIPS_SMALL) : NULL; unsigned long mask[STRIPS_MASK];

	return part && !strips_look(part, mask);
}
