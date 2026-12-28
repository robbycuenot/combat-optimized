/* The C library calls the game makes often, compiled with the optimiser on (the homebrew kit's own library is built without it).
   Every function gives exactly the answers of the one it replaces; sorting keeps the same algorithm, so equal elements end up in the same
   order. */
typedef unsigned int u32;
typedef unsigned char u8;

#ifndef OLD_MEMCMP
int memcmp(void const *a, void const *b, u32 n)
{
	u8 const *p = a, *q = b;
	while (n >= 16)
	{
		if (*(u32 const *)p != *(u32 const *)q || *(u32 const *)(p + 4) != *(u32 const *)(q + 4) ||
			*(u32 const *)(p + 8) != *(u32 const *)(q + 8) || *(u32 const *)(p + 12) != *(u32 const *)(q + 12))
			break;
		p += 16;
		q += 16;
		n -= 16;
	}
	while (n >= 4 && *(u32 const *)p == *(u32 const *)q)
	{
		p += 4;
		q += 4;
		n -= 4;
	}
	while (n--)
	{
		if (*p != *q) return *p - *q;
		p++;
		q++;
	}
	return 0;
}

#endif
#ifndef OLD_SIN
/* sine and cosine: many callers ask for the same few angles again and again */
struct known {
	u32 lo, hi;
	double v;
};
__attribute__((used)) __declspec(align(16)) struct known known_sin[32],
	known_cos[32] = { { 0, 0, 1. } }; /* an all-zero entry means "sine of 0 is 0" */
/* place in the table: from the upper half only (the lower half of a number that was a float is all but empty) */
#define KNOWN(op, table) \
	__asm__( \
		"movl 8(%esp), %edx; movl 4(%esp), %eax; movl %edx, %ecx; shrl $7, %ecx; xorl %edx, %ecx; shrl $9, %ecx; xorl %edx, %ecx; andl $31, %ecx; shll $4, %ecx\n" \
		"cmpl %edx, " table "+4(%ecx); jne 1f; cmpl %eax, " table "(%ecx); jne 1f; fldl " table "+8(%ecx); retl\n" \
		"1: fldl 4(%esp); " op "; fstpl " table "+8(%ecx); movl %eax, " table "(%ecx); movl %edx, " table "+4(%ecx); fldl " table \
		"+8(%ecx); retl")
__attribute__((naked)) double sin(double x) { KNOWN("fsin", "_known_sin"); }
__attribute__((naked)) double cos(double x) { KNOWN("fcos", "_known_cos"); }
#ifndef OLD_ATAN2
/* the homebrew library's two single instructions, without its way through the stack; the same rounding to 53 bits at the end */
__attribute__((naked)) double atan2(double y, double x)
{
	__asm__("fldl 4(%esp); fldl 12(%esp); fpatan; fstpl 4(%esp); fldl 4(%esp); retl");
}
/* one fprem, as there; divided by 0: not a number */
__attribute__((naked)) double fmod(double x, double y)
{
	__asm__("fldl 12(%esp); fldz; fucomip %st(1), %st; jne 1f; jp 1f; fstp %st(0); flds 2f; retl\n"
			"1: fldl 4(%esp); fprem; fstp %st(1); fstpl 4(%esp); fldl 4(%esp); retl; .p2align 2; 2: .long 0x7fc00000");
}
#endif

#endif
#ifndef OLD_QSORT
static __inline __attribute__((always_inline)) void swap(char *i, char *j, u32 size)
{
	if (!(size & 3)) do
		{
			u32 t = *(u32 *)i;
			*(u32 *)i = *(u32 *)j;
			*(u32 *)j = t;
			i += 4;
			j += 4;
		} while (size -= 4);
	else
		do {
			char t = *i;
			*i++ = *j;
			*j++ = t;
		} while (--size);
}
/* Raymond Gardner's public domain quicksort, as in PDCLib */
void qsort(void *base, u32 nmemb, u32 size, int(__cdecl *compar)(void const *, void const *))
{
	char *i, *j, *b = base, *limit = b + nmemb * size, *stack[64], **sp = stack;
	u32 const thresh = 7 * size;
	for (;;)
	{
		if ((u32)(limit - b) > thresh)
		{
			i = b + size;
			j = limit - size;
			swap((u32)(limit - b) / size / 2 * size + b, b, size);
			if (compar(i, j) > 0) swap(i, j, size);
			if (compar(b, j) > 0) swap(b, j, size);
			if (compar(i, b) > 0) swap(i, b, size);
			for (;;)
			{
				do i += size;
				while (compar(i, b) < 0);
				do j -= size;
				while (compar(j, b) > 0);
				if (i > j) break;
				swap(i, j, size);
			}
			swap(b, j, size);
			if (j - b > limit - i)
			{
				*sp++ = b;
				*sp++ = j;
				b = i;
			}
			else
			{
				*sp++ = i;
				*sp++ = limit;
				limit = j;
			}
		}
		else
		{
			for (j = b, i = j + size; i < limit; j = i, i += size)
				for (; compar(j, j + size) > 0; j -= size)
				{
					swap(j, j + size, size);
					if (j == b) break;
				}
			if (sp == stack) break;
			limit = *--sp;
			b = *--sp;
		}
	}
}
#endif
#ifndef OLD_FLOOR
/* round to the nearest whole number, then one down if that went up: the same number as with the rounding switched to "down" and back, which
   costs two slow fldcw */
__attribute__((naked)) double floor(double x)
{
	__asm__(
		"fldl 4(%esp); fld %st(0); frndint; fcomi %st(1), %st; fstp %st(1); jbe 1f; fsubs 2f; 1: retl; .p2align 2; 2: .long 0x3f800000");
}
__attribute__((naked)) float floorf(float x)
{
	__asm__(
		"flds 4(%esp); fld %st(0); frndint; fcomi %st(1), %st; fstp %st(1); jbe 1f; fsubs 2f; 1: retl; .p2align 2; 2: .long 0x3f800000");
}
#endif
#ifndef OLD_STRCMP
int strcmp(char const *a, char const *b)
{
	u8 const *p = (u8 const *)a, *q = (u8 const *)b;
	while (*p && *p == *q)
	{
		p++;
		q++;
	}
	return *p - *q;
}
#endif
#ifndef OLD_STRICMP
/* as the retail library's in the "C" locale: only A-Z are folded; the answer is -1, 0 or 1 */
int _stricmp(char const *a, char const *b)
{
	u8 const *p = (u8 const *)a, *q = (u8 const *)b;
	for (;; p++, q++)
	{
		u32 x = *p, y = *q;
		if (x != y)
		{
			if (x - 'A' < 26u) x += 32;
			if (y - 'A' < 26u) y += 32;
			if (x != y) return x < y ? -1 : 1;
		}
		else if (!x)
			return 0;
	}
}
#endif
