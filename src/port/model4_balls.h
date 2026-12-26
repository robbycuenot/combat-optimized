/* A ball around each of the boxes of rasterizer_xbox_models.c, 16 bytes, ready for use. Whether a box is beyond a plane is nearly always clear from its ball alone: a third of the work
   of the box, whose answer is needed only when the plane passes near by (then the box is asked, so the answers are the same). Numbers only, no addresses. */
#pragma once
struct model4_ball model4_balls[PORT_BOXES] __attribute__((aligned(32)));

/* the signs of a < b: written out, or the compiler makes a dozen instructions with branches' flags of it */
static __inline __attribute__((always_inline)) int model4_less(__m128 a, __m128 b) { int r; __asm__("cmpltps %2, %1\n\tmovmskps %1, %0" : "=r"(r), "+x"(a) : "x"(b)); return r; }

static void model4_ball_make(int k)
{
	struct port_box const *s = &port_boxes[k]; float a = PORT_SIZE(s->half[0]), b = PORT_SIZE(s->half[1]), c = PORT_SIZE(s->half[2]);

	model4_balls[k].centre[0] = s->centre[0] * (1.f / 2048.f); model4_balls[k].centre[1] = s->centre[1] * (1.f / 2048.f); model4_balls[k].centre[2] = s->centre[2] * (1.f / 2048.f);
	model4_balls[k].radius = (short)(square_root(a*a + b*b + c*c) * (256.f * 1.02f)) + 2;      /* at most 30 * 261 */
	model4_balls[k].bone = s->bone;
}

/* of the planes asked for: those the ball is wholly beyond in *out, those its centre is on the near side of in *in */
static __inline __attribute__((always_inline)) void model4_ball_test(struct model4_ball const *s, float const *m, int planes, int *in, int *out)
{
	/* scale, forward, left, up, position */
	__m128 at = _mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(m + 1), _mm_load1_ps(&s->centre[0])), _mm_mul_ps(_mm_loadu_ps(m + 4), _mm_load1_ps(&s->centre[1]))), _mm_mul_ps(_mm_loadu_ps(m + 7), _mm_load1_ps(&s->centre[2])));
	__m128 t = _mm_loadu_ps(m + 9), x, y, z, d, far_, near_ = _mm_set1_ps(.004f); float r = -(s->radius * (1.f / 256.f)) * __builtin_fabsf(m[0]) - .004f; int half;

	at = _mm_add_ps(_mm_mul_ps(at, _mm_load1_ps(m)), _mm_shuffle_ps(t, t, _MM_SHUFFLE(3, 3, 2, 1)));
	x = _mm_shuffle_ps(at, at, 0); y = _mm_shuffle_ps(at, at, 0x55); z = _mm_shuffle_ps(at, at, 0xaa); far_ = _mm_load1_ps(&r);
	*in = *out = 0;
	for (half = 0; half < 8; half += 4)
	{
		if (!(planes >> half & 15)) continue;
		d = _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x, _mm_load_ps(port_planes[0] + half)), _mm_mul_ps(y, _mm_load_ps(port_planes[1] + half))), _mm_mul_ps(z, _mm_load_ps(port_planes[2] + half))), _mm_load_ps(port_planes[3] + half));
		*in |= model4_less(near_, d) << half;
		*out |= model4_less(d, far_) << half;
	}
}
