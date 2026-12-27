/* rasterizer_xbox*.c: the pixel shader description is cleared before every use; in place instead of a call (memset cannot use these registers) */
#include <xmmintrin.h>
static __forceinline void port_clear_pixel_shader(void)
{
	__m128 zero = _mm_setzero_ps(); float *p = (float *)&pixel_shader; long i;
	typedef char port_size_is_240[sizeof(pixel_shader) == 240 ? 1 : -1];
	for (i = 0; i < 60; i += 12) { _mm_storeu_ps(p + i, zero); _mm_storeu_ps(p + i + 4, zero); _mm_storeu_ps(p + i + 8, zero); }
}
