/* Rotations are kept as four 16 bit numbers. Turning them into floats one number at a time (movsx, cvtsi2ss, mulss, a store) was almost half of the time of the aiming
   screens, and the four small stores made the 16 byte load after them wait. Here whole rotations at once with MMX: sign extended to 32 bits, converted (exact), times
   1/32767: the same single multiplication, so the same bits. emms is inside, and the x87 registers are named as overwritten, so nothing of the compiler's is in them. */
typedef float unit3_v4 __attribute__((vector_size(16)));
static unit3_v4 const unit3_short_scale = { 1.f/32767, 1.f/32767, 1.f/32767, 1.f/32767 };
#define UNIT3_CLOBBERS "mm0", "mm1", "mm2", "mm3", "mm4", "mm5", "mm6", "mm7", "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)"
#define UNIT3_WIDEN(lo, hi) "movq %%" lo ", %%" hi "\n punpcklwd %%" lo ", %%" lo "\n punpckhwd %%" hi ", %%" hi "\n psrad $16, %%" lo "\n psrad $16, %%" hi "\n"
#define UNIT3_FLOAT(lo, hi, q) "cvtpi2ps %%" lo ", %[" q "]\n cvtpi2ps %%" hi ", %[t]\n movlhps %[t], %[" q "]\n mulps %[scale], %[" q "]\n"
static __inline __attribute__((always_inline)) unit3_v4 unit3_unpack1(void const *p)
{
	unit3_v4 a, t;
	__asm__("movq (%[p]), %%mm0\n" UNIT3_WIDEN("mm0", "mm1") UNIT3_FLOAT("mm0", "mm1", "a") "emms"
		: [a] "=&x" (a), [t] "=&x" (t) : [p] "r" (p), [scale] "m" (unit3_short_scale), "m" (*(char const (*)[8])p) : UNIT3_CLOBBERS);
	return a;
}
static __inline __attribute__((always_inline)) void unit3_unpack2(void const *p, void const *q, unit3_v4 *ra, unit3_v4 *rb)
{
	unit3_v4 a, b, t;
	__asm__("movq (%[p]), %%mm0\n movq (%[q]), %%mm2\n" UNIT3_WIDEN("mm0", "mm1") UNIT3_WIDEN("mm2", "mm3") UNIT3_FLOAT("mm0", "mm1", "a") UNIT3_FLOAT("mm2", "mm3", "b") "emms"
		: [a] "=&x" (a), [b] "=&x" (b), [t] "=&x" (t) : [p] "r" (p), [q] "r" (q), [scale] "m" (unit3_short_scale) : UNIT3_CLOBBERS, "memory");
	*ra = a; *rb = b;
}
/* the four pointers stand in memory (there are not enough registers) */
static __inline __attribute__((always_inline)) void unit3_unpack4(void const *p0, void const *p1, void const *p2, void const *p3, unit3_v4 r[4])
{
	unit3_v4 a, b, c, d, t; long s;
	__asm__("movl %[p0], %[s]\n movq (%[s]), %%mm0\n movl %[p1], %[s]\n movq (%[s]), %%mm2\n movl %[p2], %[s]\n movq (%[s]), %%mm4\n movl %[p3], %[s]\n movq (%[s]), %%mm6\n"
		UNIT3_WIDEN("mm0", "mm1") UNIT3_WIDEN("mm2", "mm3") UNIT3_WIDEN("mm4", "mm5") UNIT3_WIDEN("mm6", "mm7")
		UNIT3_FLOAT("mm0", "mm1", "a") UNIT3_FLOAT("mm2", "mm3", "b") UNIT3_FLOAT("mm4", "mm5", "c") UNIT3_FLOAT("mm6", "mm7", "d") "emms"
		: [a] "=&x" (a), [b] "=&x" (b), [c] "=&x" (c), [d] "=&x" (d), [t] "=&x" (t), [s] "=&r" (s)
		: [p0] "m" (p0), [p1] "m" (p1), [p2] "m" (p2), [p3] "m" (p3), [scale] "m" (unit3_short_scale) : UNIT3_CLOBBERS, "memory");
	r[0] = a; r[1] = b; r[2] = c; r[3] = d;
}
