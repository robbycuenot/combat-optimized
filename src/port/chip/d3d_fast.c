/* Faster replacements for functions of the original Xbox Direct3D 8 library (the copy inside this game's executable). Each one writes exactly the same
   commands for the graphics chip and leaves the same library state as the function it replaces, except where its comment says otherwise.
   mkxbe.py writes a jump to the new function over the start of the old one, from the table at the end; the old addresses are this executable's
   (another game: find the functions again by their first bytes, and check the offsets inside the device structure).
   Assumptions for all: one thread draws; the device is the library's static one; never called from interrupts (SSE registers are used). */
#include <xmmintrin.h>
#include "port/system/port.h"
#include "port/chip/program_reuse_options.h"
#include "port/models/model_send_options.h"
typedef unsigned long u32; typedef unsigned char u8; typedef unsigned short u16;
#define FAST static __inline __attribute__((always_inline))
#define LIKELY(x) __builtin_expect(!!(x), 1)
#define RARE(x) __builtin_expect(!!(x), 0)
#define DEV ((u32 *)0x18f800)              /* D3D::g_Device */
#define D(offset) DEV[(offset) / 4]        /* 0 write position, 4 limit, 8 what must be sent again, 0xc flags, 0x1c current time */
#define STATE ((u32 *)0x18f380)            /* D3D__RenderState */
#define TEXTURE ((u32 *)0x18f180)          /* D3D__TextureState, 32 words per stage */
#define STREAM ((struct stream *)0x18f5c0) /* D3D::g_Stream */
#define METHODS ((u32 const *)0x1f08c8)    /* the chip's method for each simple render state */
struct stream { u32 stride, offset; u32 *buffer; };
#define MakeSpace() (((u32 *(__fastcall *)(u32 *))0x1883c0)(DEV))
#define DestroyResource(r) (((void (__stdcall *)(u32 *))0x184870)(r))
#define GetPitch(r) (((u32 (__stdcall *)(u32 *))0x1811e0)(r))
#define LAZY(address) (((void (__stdcall *)(u32 *))(address))(DEV))

FAST u32 *start(void) { u32 *p = (u32 *)D(0); return LIKELY((u32)p < D(4)) ? p : MakeSpace(); }
FAST u32 *start_count(u32 words) { u32 *p = (u32 *)D(0); return LIKELY((u32)(p + words) < D(4) + 0x200) ? p : MakeSpace(); }
FAST void finish(u32 *p) { D(0) = (u32)p; }

/* words to write-combined memory; for the short copies here the string instructions need 3 cycles a word and 20 to start */
FAST u32 *copy(u32 *d, u32 const *s, u32 n)
{
	for (; n >= 4; n -= 4, s += 4, d += 4) _mm_storeu_ps((float *)d, _mm_loadu_ps((float const *)s));
	if (n & 2) { u32 a = s[0], b = s[1]; d[0] = a; d[1] = b; s += 2; d += 2; }
	if (n & 1) *d++ = *s;
	return d;
}

#include "port/chip/known_state.h"

int port_no_lights_there;		/* program_reuse: the chip's constants 17 to 22 say "no point light" (rasterizer_set_model_lighting) */

/* D3DDevice_SetVertexShaderConstant. The original also keeps a copy of all constants in the device (0xcc0), which nothing in the library ever reads: not kept here. */
static __attribute__((noinline)) void library_constants(u32 reg, u32 const *data, u32 count)
{
	u32 n, *p;
	if ((long)(reg + 0x60) < 23 && (long)(reg + 0x60 + count) > 17) port_no_lights_there = 0;
#ifdef XDK_SHADOW
	{ u32 i; for (i = 0; i < count * 4; i++) DEV[0x4b0 + 4 * (long)reg + i] = data[i]; }
#endif
	if (SAME(1) && count - 1 < 192 && reg + 0x60 <= 192 - count)
	{	/* only from the first to the last that differs */
		u32 (*c)[4] = chip.constant + (reg + 0x60), i; u8 *known = chip.known + (reg + 0x60);
		while (*known && !((c[0][0] ^ data[0]) | (c[0][1] ^ data[1]) | (c[0][2] ^ data[2]) | (c[0][3] ^ data[3]))) { c++; known++; data += 4; reg++; if (!--count) return; }
		for (i = count - 1; i && known[i] && !((c[i][0] ^ data[4 * i]) | (c[i][1] ^ data[4 * i + 1]) | (c[i][2] ^ data[4 * i + 2]) | (c[i][3] ^ data[4 * i + 3])); i--) ;
		count = i + 1;
		if (count > 3) for (i = 0; i < count; i++) { _mm_storeu_ps((float *)c[i], _mm_loadu_ps((float const *)data + 4 * i)); known[i] = 1; }
		else for (i = 0; i < count; i++) { c[i][0] = data[4 * i]; c[i][1] = data[4 * i + 1]; c[i][2] = data[4 * i + 2]; c[i][3] = data[4 * i + 3]; known[i] = 1; }
		if (reg + 0x60 < 60 && reg + 0x60 + count > 58) chip.view_known = 0;
	}
	n = count * 4; p = start_count(n + 0x1a);
	p[0] = 0x41ea4; p[1] = reg + 0x60; p += 2;
	for (; RARE((long)n > 32); n -= 32, data += 32) { *p = 0x800b80; copy(p + 1, data, 32); p += 33; }
	*p++ = n << 18 | 0xb80;
	if (n <= 12)
	{	/* mostly written just before as single floats: reading four of them at once would have to wait until they have left the processor */
		for (; n; n -= 4, data += 4, p += 4) { u32 a = data[0], b = data[1], c, d; p[0] = a; p[1] = b; c = data[2]; d = data[3]; p[2] = c; p[3] = d; }
		finish(p); return;
	}
	finish(copy(p, data, n));
}

/* The same commands, what the chip has and what it gets written in one pass. The two searches are written out: clang keeps six counters on the stack for them */
#define BOTH(load, k) { __m128 v = load((float const *)data + 4 * (k)); _mm_store_ps((float *)c + 4 * (k), v); _mm_storeu_ps((float *)p + 4 * (k), v); }
#define BOTH_ALL(load) \
	for (; count > 8; count -= 8, data += 32, c += 32, p += 32) \
	{ \
		*p++ = 0x800b80; \
		BOTH(load, 0) BOTH(load, 1) BOTH(load, 2) BOTH(load, 3) BOTH(load, 4) BOTH(load, 5) BOTH(load, 6) BOTH(load, 7) \
	} \
	*p++ = count << 20 | 0xb80; \
	if (count > 3) { do { BOTH(load, 0) data += 4; c += 4; p += 4; } while (--count); finish(p); return; }
void __stdcall port_SetVertexShaderConstant(u32 reg, u32 const *data, u32 count)
{
	u32 at = reg + 0x60, i, *p, *c; u8 *known;
#ifndef XDK_SHADOW
	if (LIKELY(MODEL_SEND(1) && SAME(1) && count - 1 < 192 && at <= 192 - count))
	{
		if ((long)at < 23 && (long)(at + count) > 17) port_no_lights_there = 0;
		c = chip.constant[at]; known = chip.known + at;
		at += count;
		__asm__("1: cmpb $0, (%2); je 2f; movl (%0), %4; cmpl (%1), %4; jne 2f; movl 4(%0), %4; cmpl 4(%1), %4; jne 2f; movl 8(%0), %4; cmpl 8(%1), %4; jne 2f; movl 12(%0), %4; cmpl 12(%1), %4; jne 2f;"
			"addl $16, %0; addl $16, %1; incl %2; decl %3; jnz 1b; 2:" : "+r"(c), "+r"(data), "+r"(known), "+r"(count), "=&r"(i) : : "cc", "memory");
		if (!count) return;
		at -= count;
		if (count > 1)
		{
			u32 *ce = c + 4 * count; u32 const *de = data + 4 * count;
			__asm__("1: cmpb $0, -1(%2,%3); je 2f; movl -16(%0), %4; cmpl -16(%1), %4; jne 2f; movl -12(%0), %4; cmpl -12(%1), %4; jne 2f; movl -8(%0), %4; cmpl -8(%1), %4; jne 2f; movl -4(%0), %4; cmpl -4(%1), %4; jne 2f;"
				"subl $16, %0; subl $16, %1; decl %3; cmpl $1, %3; jne 1b; 2:" : "+r"(ce), "+r"(de), "+r"(known), "+r"(count), "=&r"(i) : : "cc", "memory");
		}
		if (at < 60 && at + count > 58) chip.view_known = 0;
		if (count < 4) { i = count; do known[i - 1] = 1; while (--i); }
		else { for (i = count - 4; (long)i > 0; i -= 4) *(u32 *)(known + i) = 0x1010101; *(u32 *)known = 0x1010101; }
		p = start_count(count * 4 + 0x1a);
		p[0] = 0x41ea4; p[1] = at; p += 2;
		if (count > 3)
		{
			if ((u32)data & 15) { BOTH_ALL(_mm_loadu_ps) } else { BOTH_ALL(_mm_load_ps) }
		}
		else *p++ = count << 20 | 0xb80;
		/* mostly written just before as single floats: reading four of them at once would have to wait until they have left the processor */
		do { u32 a = data[0], b = data[1]; c[0] = a; p[0] = a; c[1] = b; p[1] = b; a = data[2]; b = data[3]; c[2] = a; p[2] = a; c[3] = b; p[3] = b; data += 4; c += 4; p += 4; } while (--count);
		finish(p); return;
	}
#endif
	library_constants(reg, data, count);
}

/* D3DDevice_LoadVertexShader. The original first makes a copy of the program in the device (ShadowVertexShaderState), read only when an antialiased
   picture is shown: that copy is made only if the picture is of that kind. Assumes that kind is chosen before programs are loaded, as at the creation of the device. */
void __stdcall port_LoadVertexShader(u32 handle, u32 address)
{
	u32 *shader = (u32 *)(handle - 1), n, *p; u8 const *s = (u8 const *)shader + 0x168;
	_mm_prefetch(s, _MM_HINT_T0); _mm_prefetch(s + 32, _MM_HINT_T0); _mm_prefetch(s + 64, _MM_HINT_T0); _mm_prefetch(s + 96, _MM_HINT_T0);
#ifndef XDK_SHADOW
	if (RARE(STATE[134] & 0x3000))
#endif
	if (!(D(0xc) & 0x10)) ((void (__stdcall *)(u32 *, u32))0x1835a0)(shader, address);
	n = shader[5]; p = start_count(n + 2);
	p[0] = 0x41e9c; p[1] = address; p += 2;
	for (; n >= 8; n -= 8, p += 8, s += 32)
	{
		if (n > 40) _mm_prefetch(s + 128, _MM_HINT_T0);
		_mm_storeu_ps((float *)p, _mm_loadu_ps((float const *)s)); _mm_storeu_ps((float *)(p + 4), _mm_loadu_ps((float const *)(s + 16)));
	}
	finish(copy(p, (u32 const *)s, n));
}

/* D3D::CommonSetViewport: the viewport as shader constants and the depth range. Gives back the last answer while nothing it is made from has changed. */
__attribute__((naked)) static u32 *__fastcall old_viewport(u32 *dev, u32 *p) { __asm__("fildl 0xb00(%ecx); movl $0x182906, %eax; jmp *%eax"); }
u32 *__fastcall port_CommonSetViewport(u32 *dev, u32 *p)
{
	static u32 key[10] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, ~0ul }, words, kept[16];
	u32 k = (((u32 *)D(0x470))[1] & 6) | (D(0xc) & 0x200) | ((STATE[134] & 0x1000) && STATE[132] && D(0x40c) == (u32)DEV + 0x2150), i;
	static u32 target; if (RARE(D(0x40c) != target)) { target = D(0x40c); port_xdk_forget(); }		/* SetRenderTarget has just changed the surface: the viewport must follow, see port_surface_again */
	if (RARE(!(((u32 *)D(0x470))[1] & 4))) { port_xdk_forget(); chip.program = 0; port_no_lights_there = 0; }
	else if (RARE(!chip.program)) { port_xdk_forget(); chip.program = 1; }
	if (RARE((key[0] ^ D(0xb00)) | (key[1] ^ D(0xb04)) | (key[2] ^ D(0xb08)) | (key[3] ^ D(0xb0c)) | (key[4] ^ D(0xb10)) | (key[5] ^ D(0xb14)) | (key[6] ^ D(0x4f8)) | (key[7] ^ D(0x500)) | (key[8] ^ D(0x504)) | (key[9] ^ k)))
	{
		for (i = 0; i < 6; i++) key[i] = D(0xb00 + 4 * i);
		chip.view_known = 0; key[6] = D(0x4f8); key[7] = D(0x500); key[8] = D(0x504); key[9] = k; words = old_viewport(DEV, kept) - kept;
		/* the last word is where the chip cuts off depth. The library puts the very end there whatever MaxZ says, so all that is too far away got the depth of the sky */
		if (((float *)DEV)[0xb14 / 4] < 1.f) ((float *)kept)[words - 1] = ((float *)DEV)[0xb14 / 4] * ((float *)DEV)[0x4f8 / 4];
	}
	if (SAME(2)) { if (chip.view_known) return p; chip.view_known = 1; chip.known[58] = chip.known[59] = 0; }
	return copy(p, kept, words);
}

/* D3DDevice_SelectVertexShader */
void __stdcall port_SelectVertexShader(u32 handle, u32 address)
{
	u32 *p;
	if (handle)
	{
		D(0x470) = handle - 1; D(0x474) = handle; D(8) |= 0x3a0;
		u32 mode = ((u32 *)(handle - 1))[1] & 1; p = start();
		if (!(SAME(2) && chip.mode_known && chip.mode == mode)) { p[0] = 0x81e94; p[1] = 6; p[2] = mode; p += 3; }
		p = port_CommonSetViewport(DEV, p); chip.mode = mode; chip.mode_known = 1; finish(p);
	}
	p = start(); p[0] = 0x41ea0; p[1] = address; finish(p + 2);
}

/* D3D::InternalAddRef and the release that goes with it */
static void add_parent(u32 *r) { for (;;) { u32 v = r[0]; u32 *up = (v & 0x70000) == 0x50000 && !(v & 0x780000) ? (u32 *)r[5] : 0; r[0] = v + 0x80000; if (!up) return; r = up; } }
FAST void add(u32 *r) { u32 v = r[0]; if (RARE((v & 0x70000) == 0x50000)) add_parent(r); else r[0] = v + 0x80000; }
FAST void release(u32 *r) { u32 v = r[0] - 0x80000; r[0] = v; if (RARE(!(v & 0x78ffff))) DestroyResource(r); }

/* D3DDevice_SetTexture. Setting the texture that is already there leaves its use count alone (the original lowers and raises it). */
void __stdcall port_SetTexture(u32 stage, u32 *texture)
{
	u32 *old = (u32 *)DEV[0xba0 / 4 + stage], *p, method = stage << 6, size, format;
	if (old) old[2] = D(0x1c);
	if (old != texture || !old)
	{
		if (old) release(old);
		DEV[0xba0 / 4 + stage] = (u32)texture;
		if (!texture)
		{
			p = start(); p[0] = method + 0x41b0c; p[1] = 0; finish(p + 2); chip.texture[stage][1] = 0;
			DEV[0x4dc / 4 + stage] = ~0ul; D(8) |= 0x408; return;
		}
		add(texture);
	}
	p = start(); format = texture[3]; size = texture[4];
	if (!(SAME(32) && !size && chip.source_known >> stage & 1 && chip.source[stage][0] == texture[1] && chip.source[stage][1] == format)) { p[0] = method + 0x81b00; p[1] = texture[1]; p[2] = format; p += 3; }
	chip.source[stage][0] = texture[1]; chip.source[stage][1] = format; chip.source_known |= 1 << stage;
	if (RARE(size)) { p[0] = method + 0x41b10; p[1] = GetPitch(texture) << 16; p[2] = method + 0x41b1c; p[3] = ((size & 0xfff) + 1) << 16 | ((size >> 12 & 0xfff) + 1); p += 4; }
	format &= 0xf4;
	if (DEV[0x4dc / 4 + stage] != format)
	{
		DEV[0x4dc / 4 + stage] = format; p[0] = method + 0x41b0c; p[1] = chip.texture[stage][1] = DEV[0x4cc / 4 + stage]; p += 2;
		D(8) |= old ? 0x400 : 0x408;
	}
	finish(p);
}

/* D3DDevice_SetStreamSource */
void __stdcall port_SetStreamSource(u32 number, u32 *buffer, u32 stride)
{
	struct stream *s = &STREAM[number]; u32 *old = s->buffer;
	if (old) old[2] = D(0x1c);
	if (old != buffer) { if (buffer) add(buffer); if (old) release(old); s->buffer = buffer; }
	D(8) |= stride == s->stride ? 0x200 : 0x280; s->stride = stride;
}

/* D3DDevice_SetIndices */
void __stdcall port_SetIndices(u32 *indices, u32 base)
{
	u32 *old = (u32 *)D(0x47c);
	*(u32 *)0x18f17c = indices ? indices[1] : 0;
	if (old != indices) { if (indices) add(indices); if (old) release(old); D(0x47c) = (u32)indices; }
	D(0x478) = base;
}

/* D3DDevice_SetRenderState_Simple and NotInline, _ZBias, _CullMode */
FAST void simple(u32 method, u32 value)
{
	u32 *p = (u32 *)D(0) + 2;
	if (RARE((u32)p >= D(4))) p = MakeSpace() + 2;
	D(0) = (u32)p; p[-2] = method; p[-1] = value;
}
void __stdcall port_SetRenderStateNotInline(u32 state, u32 value)
{
	if (LIKELY((long)state < 0x52)) { simple(METHODS[state], value); STATE[state] = value; }
	else if ((long)state < 0x74) { D(8) |= ((u32 const *)0x18df08)[state]; STATE[state] = value; }
	else ((void (__stdcall *)(u32))((u32 const *)0x18de10)[state])(value);
}
void __stdcall port_SetRenderState_ZBias(u32 value)
{
	static u32 known = 0, offset = 0, factor = 0; static int any; u32 on = value != 0;
	if (RARE(value != known || !any))
	{
		unsigned long long v = value; float f, o;
		__asm__("fildll %2; fchs; fsts %0; fmuls 0x1f0ac0; fstps %1" : "=m"(f), "=m"(o) : "m"(v)); factor = *(u32 *)&f; offset = *(u32 *)&o; known = value; any = 1;
	}
	simple(METHODS[0x4d], offset); simple(METHODS[0x4e], factor); simple(METHODS[0x4f], on); simple(METHODS[0x50], on); simple(METHODS[0x51], on);
	STATE[0x4d] = offset; STATE[0x4e] = factor; STATE[0x4f] = STATE[0x50] = STATE[0x51] = on; *(u32 *)0x18f584 = value;
}
void __stdcall port_SetRenderState_CullMode(u32 value)
{
	u32 *p = start(); p[0] = 0x40308;
	if (!value) { p[1] = 0; p += 2; } else { p[1] = 1; p[2] = 0x4039c; p[3] = 0x404 + (value != *(u32 *)0x18f578); p += 4; }
	finish(p); *(u32 *)0x18f57c = value;
}

/* D3D::LazySetTextureState: address, size limits and filter of the four textures, sent when any of them changed */
static __attribute__((noinline)) void library_texture_state(void)
{
	int same = SAME(8);
	static struct { u32 of, scale; int bias; } kept[4] = { { 0, ~0ul }, { 0, ~0ul }, { 0, ~0ul }, { 0, ~0ul } }; u32 i, *t = TEXTURE, *p = start();
	D(8) &= ~0x10ul;
	for (i = 0; i < 4; i++, t += 32)
	{
		u32 address = (t[12] << 16) | (t[11] << 8) | STATE[88 + (t[28] & 0xffff)] | t[10], control = t[17] << 26 | t[21] | t[19] | 0x3ffc0;
		u32 min = t[14], mag = t[13], kernel = 0x2000, method = 0x41b14 + 0x40 * i;
		if (DEV[0xba0 / 4 + i]) control |= 0x40000000;
		if (RARE(min >= 3 || mag >= 3))
		{
			if (min <= 3 && mag <= 3) { u32 a = t[18]; if (!a) min = mag = 1; else { min = mag = 2; control |= (a - 1) << 4; } }
			else { kernel = min == 5 || mag == 5 ? 0x74000 : 0x72000; min = 2; mag = 4; }
		}
		DEV[0x4cc / 4 + i] = control | 0x40000000;
		if (RARE(t[16] != kept[i].of || D(0x50c) != kept[i].scale))
		{	/* in the x87's precision, rounded once, as the original */
			float f; int bias; __asm__("flds %1; fadds %2; fmuls 0x1f0d60; fadds 0x1f0aa0; fstps %0" : "=m"(f) : "m"(t[16]), "m"(D(0x50c)));
			bias = _mm_cvttss_si32(_mm_load_ss(&f)); if (bias < -4096) bias = -4096; if (bias > 4095) bias = 4095;
			kept[i].bias = bias & 0x1fff; kept[i].of = t[16]; kept[i].scale = D(0x50c);
		}
		{
			u32 filter = kept[i].bias | mag << 24 | ((u32 const *)0x18e484)[min * 3 + t[15]] | (RARE(t[0] >= 0x19) ? 0xc0000000 : t[20]) | kernel, *c = chip.texture[i], known = same && chip.texture_known >> i & 1;
			if (!known || c[0] != address || c[1] != control) { p[0] = method + 0x3fff4; p[1] = c[0] = address; p[2] = c[1] = control; p += 3; }
			if (!known || c[2] != filter) { p[0] = method; p[1] = c[2] = filter; p += 2; }
		}
	}
	chip.texture_known = 15; finish(p);
}

/* the same with the rare cases out of the way */
static struct { u32 of, scale; int bias; } mip_bias[4] = { { 0, ~0ul }, { 0, ~0ul }, { 0, ~0ul }, { 0, ~0ul } };
static __attribute__((noinline)) void mip_bias_make(u32 i, u32 const *t)
{	/* in the x87's precision, rounded once, as the original */
	float f; int bias; __asm__("flds %1; fadds %2; fmuls 0x1f0d60; fadds 0x1f0aa0; fstps %0" : "=m"(f) : "m"(t[16]), "m"(D(0x50c)));
	bias = _mm_cvttss_si32(_mm_load_ss(&f)); if (bias < -4096) bias = -4096; if (bias > 4095) bias = 4095;
	mip_bias[i].bias = bias & 0x1fff; mip_bias[i].of = t[16]; mip_bias[i].scale = D(0x50c);
}
static __attribute__((noinline)) u32 *send_texture(u32 *p, u32 i, u32 address, u32 control, u32 filter, u32 known)
{
	u32 *c = chip.texture[i], method = 0x41b14 + 0x40 * i;
	if (!known || c[0] != address || c[1] != control) { p[0] = method + 0x3fff4; p[1] = c[0] = address; p[2] = c[1] = control; p += 3; }
	if (!known || c[2] != filter) { p[0] = method; p[1] = c[2] = filter; p += 2; }
	return p;
}
void __stdcall port_LazySetTextureState(u32 *dev)
{
	u32 i, *t, *p, known;
	if (RARE(!MODEL_SEND(2))) { library_texture_state(); return; }
	for (i = 0, t = TEXTURE; i < 4; i++, t += 32) if (RARE(t[14] >= 3 || t[13] >= 3)) { library_texture_state(); return; }
	known = SAME(8) ? chip.texture_known : 0 /* all four or none */; p = start(); D(8) &= ~0x10ul;
	for (i = 0, t = TEXTURE; i < 4; i++, t += 32)
	{
		u32 control = t[17] << 26 | t[21] | t[19] | 0x3ffc0, address, filter, *c;
		DEV[0x4cc / 4 + i] = control | 0x40000000;
		if (DEV[0xba0 / 4 + i]) control |= 0x40000000;
		if (RARE(t[16] != mip_bias[i].of || D(0x50c) != mip_bias[i].scale)) mip_bias_make(i, t);
		filter = mip_bias[i].bias | t[13] << 24 | ((u32 const *)0x18e484)[t[14] * 3 + t[15]] | 0x2000;
		filter |= RARE(t[0] >= 0x19) ? 0xc0000000 : t[20];
		address = (t[12] << 16) | (t[11] << 8) | STATE[88 + (t[28] & 0xffff)] | t[10];
		c = chip.texture[i];
		if (!known || c[0] != address || c[1] != control || c[2] != filter) p = send_texture(p, i, address, control, filter, known);
	}
	chip.texture_known = 15; finish(p);
}

/* D3D::LazySetLights, the part for vertex programs (the library's own lighting is left to the original) */
__attribute__((naked)) static void __stdcall old_lights(u32 *dev) { __asm__("subl $0x2c, %esp; pushl %ebx; pushl %ebp; movl $0x186e25, %eax; jmp *%eax"); }
void __stdcall port_LazySetLights(u32 *dev)
{
	u32 *p;
	if (!(((u32 *)D(0x470))[1] & 6) && STATE[92]) { chip.lights_known = 0; old_lights(dev); return; }
	{
		u32 specular = STATE[93] || (D(0xc) & 0x40), now = specular | *(u32 *)0x18f564 << 1;
		D(8) &= ~0x20ul;
		if (SAME(16) && chip.lights_known && chip.lights == now) return;
		chip.lights = now; chip.lights_known = 1;
	}
	p = start();
	p[0] = 0x40314; p[1] = 0; p[2] = 0x403b8; p[3] = STATE[93] || (D(0xc) & 0x40); p[4] = 0x40294; p[5] = 0x20001; p[6] = 0x417c4; p[7] = *(u32 *)0x18f564; finish(p + 8);
}

#include "port/chip/corner_places.h"

/* CDevice::SetStateVB: everything that changed since the last draw, then where each part of a vertex lies */
void __attribute__((thiscall)) port_SetStateVB(u32 *dev, u32 base)
{
	u32 f = D(8), *shader, *p, i, last, *a; int slim;
	if (f)
	{	/* D3D::SetState */
		if (f & 1) LAZY(0x185dc0);
		if (f & 0x400) LAZY(0x185f30);
		if (f & 8) LAZY(0x1860b0);
		if (f & 0x10) port_LazySetTextureState(DEV);
		if (f & 0x40) LAZY(0x1864b0);
		if (f & 4) LAZY(0x186690);
		if (f & 0x20) port_LazySetLights(DEV);
		if (f & 2) LAZY(0x187140);
		f = D(8);
	}
	if (f & 0x40000000) return;
	if (REUSE(2) && places_send(f, base)) return;
	{ u32 *s = (u32 *)D(0x470) + 0x28 / 4 + 4 * 6; slim = s[1] == 30 && s[2] != 2 && s[6] == 2 && !s[0] && STREAM[0].stride == 24; }	/* slim_corners.h */
	if (f & 0x80)
	{
		shader = (u32 *)D(0x470); f = (f & 0xbfffff7f) | 0x300; D(8) = f;
		if (RARE(!(shader[1] & 4)))
		{	/* the library's own vertex processing: texture coordinates may be taken from another set */
			for (i = 0; i < 4; i++)
			{
				u32 from = TEXTURE[32 * i + 28] & 0xffff, *to = shader + (0xb8 / 4) + 4 * i;
				if (from < shader[3]) { u32 *s = shader + (0x128 / 4) + 4 * from; to[0] = s[0]; to[1] = s[1]; to[2] = s[2]; to[3] = s[3]; } else to[2] = 2;
			}
			p = start();
			if (!(shader[1] & 0x400)) { p[0] = 0x4194c; p[1] = ~0ul; p += 2; }
			if (!(shader[1] & 0x800)) { p[0] = 0x41950; p[1] = 0; p += 2; }
			if (!(shader[1] & 0x1000)) { p[0] = 0x4195c; p[1] = ~0ul; p += 2; }
			if (!(shader[1] & 0x2000)) { p[0] = 0x41960; p[1] = 0; p += 2; }
			finish(p);
		}
		for (i = 15, a = shader + 0x120 / 4; i && *a == 2; i--) a -= 4;
		shader[2] = i;
		{
			u32 changed = !(SAME(4) && chip.form_known), v;
			for (i = 0, a = shader + 0x28 / 4; i < 16; i++, a += 4) { v = (STREAM[a[0]].stride << 8) + (slim && (i == 2 || i == 3) ? 2 : a[2]); changed |= v ^ chip.form[i]; chip.form[i] = v; }
			chip.form_known = 1; places_form = 0;
			if (changed) { p = start(); *p++ = 0x401760; for (i = 0; i < 16; i++) p[i] = chip.form[i]; finish(p + 16); }
		}
	}
	if (!(f & 0x200) && D(0x598) == base) return;
	D(8) = f & 0xbffffdff; D(0x598) = base; shader = (u32 *)D(0x470);
	p = start(); last = shader[2]; if (!SAME(4)) chip.place_known = 0;
	{
		u32 number = ~0ul, at = 0, there = 0;   /* nearly always all parts come from one stream */
		for (i = 0, a = shader + 0x28 / 4; i <= last; i++, a += 4)
		{
			if (a[2] == 2 || (slim && (i == 2 || i == 3))) continue;
			if (a[0] != number)
			{
				struct stream *s = &STREAM[a[0]]; number = a[0]; there = s->buffer != 0;
				if (there) at = s->buffer[1] + s->offset + (base ? s->stride * base : 0);
			}
			if (!there) continue;
			{
				u32 v = at + a[1] - (slim && i > 3 ? 8 : 0);
				if (chip.place_known >> i & 1 && chip.place[i] == v) continue;
				chip.place_known |= 1 << i; chip.place[i] = v; p[0] = 0x41720 + 4 * i; p[1] = v; p += 2;
			}
		}
	}
	finish(p);
}

/* D3DDevice_DrawIndexedVertices: lists of up to 1022 corners here, longer ones by the original. The list is asked for from memory before the state is sent, so both waits overlap.
   The original cuts lists of more than 61 corners into two to four commands, to have its copy in step with the lines of memory; here each is one command with the same corners. */
__attribute__((naked)) static void __stdcall old_draw(u32 type, u32 count, u16 const *list) { __asm__("pushl %ebp; movl %esp, %ebp; subl $8, %esp; movl $0x1842d6, %eax; jmp *%eax"); }
/* option long_lists: the original asks for its list past the second cache, so each of the five or six passes over the walls fetched the long ones from memory again. Here they are fetched into it first */
static __attribute__((noinline)) void __stdcall long_draw(u32 type, u32 count, u16 const *list)
{
	if (port_opt[O_long_lists])
	{
		char const *line = (char const *)((u32)list & ~31), *end = (char const *)(list + count);
		while (line < end)
		{
			char const *stop = (char const *)(((u32)line | 4095) + 1);
			(void)*(char volatile const *)line;		/* nothing is fetched ahead from a page that the processor has not looked up */
			if (stop > end) stop = end;
			for (line += 32; line < stop; line += 32) _mm_prefetch(line, _MM_HINT_T0);
		}
	}
	old_draw(type, count, list);
}
void __stdcall port_DrawIndexedVertices(u32 type, u32 count, u16 const *list)
{
	u32 *p, n;
	_mm_prefetch((char const *)list, _MM_HINT_NTA); _mm_prefetch((char const *)list + 32, _MM_HINT_NTA);
	if (count >= 0x3e) { _mm_prefetch((char const *)list + 64, _MM_HINT_NTA); _mm_prefetch((char const *)list + 96, _MM_HINT_NTA); if (count > 0x3fe) { long_draw(type, count, list); return; } }
	port_SetStateVB(DEV, D(0x478));
	p = (u32 *)D(0); if (RARE((u32)(p + 0x209) >= D(4) + 0x200)) { old_draw(type, count, list); return; }
	n = count >> 1; p[0] = 0x417fc; p[1] = type; p[2] = 0x40001800 + (n << 18); p += 3;
	{
		u32 const *s = (u32 const *)list;
		for (; n >= 8; n -= 8, s += 8, p += 8)
		{
			if (n > 32) _mm_prefetch((char const *)(s + 32), _MM_HINT_NTA);
			_mm_storeu_ps((float *)p, _mm_loadu_ps((float const *)s)); _mm_storeu_ps((float *)(p + 4), _mm_loadu_ps((float const *)(s + 4)));
		}
		p = copy(p, s, n);
	}
	if (count & 1) { p[0] = 0x41808; p[1] = list[count - 1]; p += 2; }
	p[0] = 0x417fc; p[1] = 0; finish(p + 2); D(0xc) &= 0xffffe7ff;
}

#include "port/sound/ear_filters.h"
#define SOUND_PAGES_CODE
#include "port/sound/scattered_sound_cache.h"

/* old address, new function, the first four bytes that must be there */
__attribute__((used)) struct { u32 at; void *to; u32 bytes; } const port_xdk_hooks[] =
{
	{ 0x183f90, port_SetVertexShaderConstant, 0x51ec8b55 }, { 0x183b60, port_LoadVertexShader, 0x901d8b53 }, { 0x182900, port_CommonSetViewport, 0x0b0081db },
	{ 0x183bc0, port_SelectVertexShader, 0x0424448b }, { 0x181950, port_SetTexture, 0x5c8b5351 }, { 0x183ad0, port_SetStreamSource, 0x245c8b53 }, { 0x181b30, port_SetIndices, 0x90358b56 },
	{ 0x1820f0, port_SetRenderStateNotInline, 0x24748b56 }, { 0x182440, port_SetRenderState_ZBias, 0xc0335651 }, { 0x182230, port_SetRenderState_CullMode, 0x90358b56 },
	{ 0x1862b0, port_LazySetTextureState, 0x8b1cec83 }, { 0x186e20, port_LazySetLights, 0x532cec83 }, { 0x1873a0, port_SetStateVB, 0xe98b5551 }, { 0x1842d0, port_DrawIndexedVertices, 0x83ec8b55 },
	{ 0x196fd5, sight_LoadHRTFFilter, 0x83ec8b55 }, { 0x198632, sight_Get1PoleLoPass, 0x51ec8b55 }, { 0x199a82, sound_pages_MapPacket, 0x83ec8b55 }, { 0 }
};
