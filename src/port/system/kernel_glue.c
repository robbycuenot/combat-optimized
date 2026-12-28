/* What the game needs that neither the retail executable's libraries nor the C library supplies.
   Everything else that is Microsoft's or RAD's is called at its address in the player's own default.xbe. */
#include <stdarg.h>
#define EXP __stdcall
#include "port/memory/idle_memory_code.h"
unsigned long EXP GetLastError(void);

/* ---- C library bits (the FILE functions are the retail CRT's, so FILE is its layout) */
struct msfile {
	char *ptr;
	int cnt;
	char *base;
	int flag, file, charbuf, bufsiz;
	char *tmp;
};
extern struct msfile _iob[];
struct msfile *const stdout_ = &_iob[1];
int _output(struct msfile *, char const *, va_list);
int _woutput(struct msfile *, wchar_t const *, va_list);
int ferror(struct msfile *f) { return f->flag & 0x20; }
static int g_errno;
int *_PDCLIB_errno_func(void) { return &g_errno; }

int _vsnprintf(char *b, unsigned n, char const *f, va_list v)
{
	struct msfile s = { 0 };
	int r;
	s.ptr = s.base = b;
	s.cnt = n > 0x7fffffff ? 0x7fffffff : n;
	s.flag = 0x42;
	r = _output(&s, f, v);
	if (--s.cnt >= 0)
		*s.ptr = 0;
	else if (n)
		b[n - 1] = 0;
	return r;
}
int vsprintf(char *b, char const *f, va_list v) { return _vsnprintf(b, 0x7fffffff, f, v); }
int vsnprintf(char *b, unsigned n, char const *f, va_list v) { return _vsnprintf(b, n, f, v); }
int snprintf(char *b, unsigned n, char const *f, ...)
{
	int r;
	va_list v;
	va_start(v, f);
	r = _vsnprintf(b, n, f, v);
	va_end(v);
	return r;
}
int _vsnwprintf(wchar_t *b, unsigned n, wchar_t const *f, va_list v)
{
	struct msfile s = { 0 };
	int r;
	s.ptr = s.base = (char *)b;
	s.cnt = n >= 0x3fffffff ? 0x7ffffffe : n * 2;
	s.flag = 0x42;
	r = _woutput(&s, f, v);
	if (s.cnt >= 2)
		*(wchar_t *)s.ptr = 0;
	else if (n)
		b[n - 1] = 0;
	return r;
}
int vswprintf(wchar_t *b, wchar_t const *f, va_list v) { return _vsnwprintf(b, 0x3fffffff, f, v); } /* MSVC 7 signature */
int swprintf(wchar_t *b, wchar_t const *f, ...)
{
	int r;
	va_list v;
	va_start(v, f);
	r = vswprintf(b, f, v);
	va_end(v);
	return r;
}
wchar_t *_wcslwr(wchar_t *s)
{
	wchar_t *p;
	for (p = s; *p; p++)
		if (*p >= 'A' && *p <= 'Z') *p += 32;
	return s;
}
wchar_t *_wcsupr(wchar_t *s)
{
	wchar_t *p;
	for (p = s; *p; p++)
		if (*p >= 'a' && *p <= 'z') *p -= 32;
	return s;
}
int _wtoi(wchar_t const *s)
{
	int n = 0, m = 0;
	while (*s == ' ' || *s == 9) s++;
	if (*s == '-')
		m = 1, s++;
	else if (*s == '+')
		s++;
	while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
	return m ? -n : n;
}

/* ---- Direct3D and D3DX */
void *EXP Direct3DCreate8(unsigned v) { return (void *)1; } /* as the Xbox library: there is no object */
void EXP D3DVertexBuffer_MoveResourceMemory(void *r, int where) {} /* one memory pool */
void EXP D3DDevice_InsertCallback(int type, void *cb, unsigned long ctx) {} /* profiling only */
long EXP D3DXGetErrorStringA(long hr, char *b, unsigned n)
{
	snprintf(b, n, "hresult 0x%08X", hr);
	return 0;
}
float *EXP D3DXMatrixOrthoLH(float *m, float w, float h, float zn, float zf)
{
	int i;
	for (i = 0; i < 16; i++) m[i] = 0;
	m[0] = 2 / w;
	m[5] = 2 / h;
	m[10] = 1 / (zf - zn);
	m[14] = zn / (zn - zf);
	m[15] = 1;
	return m;
}
float *EXP D3DXMatrixPerspectiveLH(float *m, float w, float h, float zn, float zf)
{
	int i;
	for (i = 0; i < 16; i++) m[i] = 0;
	m[0] = 2 * zn / w;
	m[5] = 2 * zn / h;
	m[10] = zf / (zf - zn);
	m[11] = 1;
	m[14] = zn * zf / (zn - zf);
	return m;
}
float *EXP D3DXVec4Transform(float *o, float const *v, float const *m)
{
	float r[4];
	int i;
	for (i = 0; i < 4; i++) r[i] = v[0] * m[i] + v[1] * m[4 + i] + v[2] * m[8 + i] + v[3] * m[12 + i];
	for (i = 0; i < 4; i++) o[i] = r[i];
	return o;
}

/* ---- Bink's allocator hooks: what RADSetMemory stores (addresses from radmalloc in the retail code) */
void EXP RADSetMemory(void *a, void *f)
{
	*(void **)0x3acd80 = a; /* takes memory */
	*(void **)0x3acd84 = f; /* gives it back */
}

/* ---- debug keyboard: none in a retail console */
unsigned long EXP XInputDebugInitKeyboardQueue(void *p) { return 0; }
unsigned long EXP XInputDebugGetKeystroke(void *k) { return 38; }

/* ---- debug drawing that only exists in the debug variant */
#define NOP(n) \
	void n(void) {}
NOP(ai_debug_change_selected_actor)
NOP(ai_debug_change_selected_encounter)
NOP(ai_debug_render)
NOP(players_debug_render)
NOP(render_debug_collision_features)
NOP(render_debug_collision_surface)
NOP(render_debug_object_damage)
NOP(render_debug_obstacle_path)
NOP(render_debug_recording)
NOP(texture_cache_debug_render)

/* ---- odds and ends the linker asks for */
int iswalnum(int c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c < 0x250); }
int iswgraph(int c) { return c > 0x20 && c != 0x7f && c != 0xa0; }
unsigned long EXP LocalSize(void *p) { return 0; } /* debug allocator statistics only */
unsigned char tiff_export(void) { return 0; } /* screenshots */
extern void port_log(char const *, ...);
void debugPrint(char const *f, ...) { port_log("nxdk: %s", f); }
int undecorated_WriteFile(void) __asm__("_WriteFile");
int undecorated_WriteFile(void) { return 0; } /* pdclib file code, unused */
int undecorated_GetLastError(void) __asm__("_GetLastError");
int undecorated_GetLastError(void) { return 0; }

/* ---- block copies: the C library's are byte loops, the original compiler inlined string instructions. Used by the interrupt side of the
   network code too, so no SSE registers. Short blocks (nearly all are 8 to 250 bytes): plain moves, one word a cycle; the string
   instructions need about 3 cycles a word there and 20 to start. Long ones: string instructions (they fetch no lines they fill), the source
   asked for ahead of them. Words are moved in rising order, one after the other, as the string instructions do. */
__attribute__((naked)) void *memcpy(void *d, void const *s, unsigned n)
{
	__asm__(
		"pushl %esi; pushl %edi; movl 12(%esp), %edi; movl 16(%esp), %esi; movl 20(%esp), %edx; cmpl $256, %edx; jae 5f; subl $16, %edx; jb 2f\n"
		".p2align 4\n1: movl (%esi), %eax; movl %eax, (%edi); movl 4(%esi), %ecx; movl %ecx, 4(%edi); movl 8(%esi), %eax; movl %eax, 8(%edi); movl 12(%esi), %ecx; movl %ecx, 12(%edi)\n"
		"addl $16, %esi; addl $16, %edi; subl $16, %edx; jae 1b\n"
		"2: testb $8, %dl; je 3f; movl (%esi), %eax; movl %eax, (%edi); movl 4(%esi), %ecx; movl %ecx, 4(%edi); addl $8, %esi; addl $8, %edi\n"
		"3: testb $4, %dl; je 4f; movl (%esi), %eax; movl %eax, (%edi); addl $4, %esi; addl $4, %edi\n"
		"4: andl $3, %edx; je 9f; 6: movb (%esi), %al; movb %al, (%edi); incl %esi; incl %edi; decl %edx; jne 6b\n"
		"9: movl 12(%esp), %eax; popl %edi; popl %esi; retl\n"
		/* long: 1 KB at a time */
		"5: cld; 7: movl $1024, %ecx; cmpl %ecx, %edx; jae 8f; movl %edx, %ecx; andl $-4, %ecx\n"
		"8: subl %ecx, %edx; leal (%esi,%ecx), %eax; pushl %eax; movl %esi, %eax\n"
		"0: prefetcht0 (%eax); addl $32, %eax; cmpl (%esp), %eax; jb 0b; popl %eax; shrl $2, %ecx; rep movsl; cmpl $4, %edx; jae 7b; jmp 4b");
}
__attribute__((naked)) void *memset(void *d, int c, unsigned n)
{
	__asm__(
		"pushl %edi; movzbl 12(%esp), %eax; movl 8(%esp), %edi; movl 16(%esp), %edx; imull $0x1010101, %eax, %eax; cmpl $256, %edx; jae 5f; subl $16, %edx; jb 2f\n"
		".p2align 4\n1: movl %eax, (%edi); movl %eax, 4(%edi); movl %eax, 8(%edi); movl %eax, 12(%edi); addl $16, %edi; subl $16, %edx; jae 1b\n"
		"2: testb $8, %dl; je 3f; movl %eax, (%edi); movl %eax, 4(%edi); addl $8, %edi\n"
		"3: testb $4, %dl; je 4f; movl %eax, (%edi); addl $4, %edi\n"
		"4: andl $3, %edx; je 9f; 6: movb %al, (%edi); incl %edi; decl %edx; jne 6b\n"
		"9: movl 8(%esp), %eax; popl %edi; retl\n"
		"5: cld; movl %edx, %ecx; shrl $2, %ecx; rep stosl; jmp 4b");
}
#include "port/display/widescreen.h"
float port_anchor;
int port_anchor_locked, port_keep_shape;
unsigned long port_present_flag = PORT_PRESENT_WIDE;
int port_hd, port_native, port_texture_pages = 1408;
float port_sx = 1.f, port_sy = 1.f;

int __llvm_profile_runtime; /* asked for by a build that counts how often code runs, for build/halo.profdata */
