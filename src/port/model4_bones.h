/* The bones of a model that is drawn: matrix4x3_multiply (matrix_math.c) with each node's inverse default matrix, and rasterizer_set_model_skinning (rasterizer_xbox.c) in ONE pass, so
   that the products need not be read back from memory in other pieces than they were written in. The same operations in the same order, so the same bits.
   The inverse matrices stand in the model 156 bytes apart, over two or three lines each; here 48 bytes each, one after the other (models whose inverse matrices all have scale 1: every one seen).
   The table holds numbers only, no addresses: it could be stored on the disk. */
#pragma once
#include <xmmintrin.h>
extern float port_bone_constants[RASTERIZER_MAXIMUM_NODES_PER_MODEL][3][4];	/* models.c: what rasterizer_set_model_skinning would send ... */
extern real_matrix4x3 const *port_bone_matrices;		/* ... for these matrices; nothing if it has not been worked out */

struct model4_ball { float centre[3]; short radius; unsigned char bone, unused; };	/* model4_balls.h */
extern struct model4_ball model4_balls[];

/* a vector as x, 0, y, z, in the pieces matrix4x3_multiply uses */
static __inline __attribute__((always_inline)) __m128 model4_read(float const *p) { return _mm_loadh_pi(_mm_load_ss(p), (__m64 const *)(p + 1)); }
static __inline __attribute__((always_inline)) void model4_write(float *p, __m128 v) { _mm_store_ss(p, v); _mm_storeh_pi((__m64 *)(p + 1), v); }
#define MODEL4_ALONG(b) _mm_add_ps(_mm_add_ps(_mm_mul_ps(F, _mm_load1_ps(b)), _mm_mul_ps(L, _mm_load1_ps((b) + 1))), _mm_mul_ps(U, _mm_load1_ps((b) + 2)))

/* b: the directions and the position of the first inverse matrix; the next is so many bytes on. scaled: its scale stands before it (else it is 1) */
static __inline __attribute__((always_inline)) void model4_bones(real_matrix4x3 const *a, float const *b, int next, int scaled, real_matrix4x3 *r, int count)
{
	float *c = port_bone_constants[0][0];

	for (; count>0; count--, a++, r++, c += 12, b = (float const *)((char const *)b + next))
	{
		__m128 F = model4_read(&a->n[0][0]), L = model4_read(&a->n[1][0]), U = model4_read(&a->n[2][0]), s, f, l, u, p, x, y;
		float scale = scaled ? a->scale*b[-1] : a->scale;

		_mm_prefetch((char const *)a + 156, _MM_HINT_T0); _mm_prefetch((char const *)a + 204, _MM_HINT_T0);
		_mm_prefetch((char const *)b + 3*next, _MM_HINT_T0); _mm_prefetch((char const *)b + 3*next + 44, _MM_HINT_T0);
		f = MODEL4_ALONG(b);
		model4_write(&r->n[0][0], f);
		l = MODEL4_ALONG(b + 3);
		model4_write(&r->n[1][0], l);
		u = MODEL4_ALONG(b + 6);
		model4_write(&r->n[2][0], u);
		p = _mm_add_ps(_mm_mul_ps(MODEL4_ALONG(b + 9), _mm_load1_ps(&a->scale)), model4_read(&a->position.x));
		model4_write(&r->position.x, p);
		r->scale = scale;
		s = _mm_load1_ps(&scale);
		f = _mm_mul_ps(f, s); l = _mm_mul_ps(l, s); u = _mm_mul_ps(u, s);
		x = _mm_unpacklo_ps(f, l); y = _mm_unpacklo_ps(u, p);
		_mm_store_ps(c, _mm_movelh_ps(x, y));
		f = _mm_unpackhi_ps(f, l); u = _mm_unpackhi_ps(u, p);
		_mm_store_ps(c + 4, _mm_movelh_ps(f, u));
		_mm_store_ps(c + 8, _mm_movehl_ps(u, f));
	}
}
