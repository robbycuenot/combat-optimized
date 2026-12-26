/* two functions of the sound library that did the same work again for each playing sound and each picture (hooks: table in xdk_fast.c; 0: the old functions, whole).
   LoadHRTFFilter sends 19 words to the sound chip over the slow bus: the ear filter for a sound's direction. The filters are 3 to 12 degrees apart, so from one picture to the next it is nearly
   always the filter the chip has already for that voice: then nothing is sent. A voice that is set up anew (AllocateVoiceResources takes the filter away and calls from 0x1978fd) always gets it.
   All in whole numbers: no floating point registers, wherever the library calls from. */
#include "prof.h"
#ifndef MIND6_CHECK
#define MIND6_CHECK 0
#endif
enum { MIND6_VOICES = 256 };
static struct { u32 left, right, minus; } mind6_filter[MIND6_VOICES];
__attribute__((naked)) static void __fastcall mind6_old_filter(void *voice) { __asm__("pushl %ebp; movl %esp, %ebp; subl $0x1c, %esp; movl $0x196fdb, %eax; jmp *%eax"); }
__attribute__((used)) void __fastcall mind6_LoadHRTFFilter(char *voice)
{
	u32 handle = *(u32 *)(voice + 0x10), left, right, minus, azimuth = *(u32 *)(voice + 0x108), kind = *(u32 *)(*(char **)(*(char **)(voice + 0xc) + 0xcc) + 8);

	if (handle < MIND6_VOICES)
	{
		if (!MIND6_CHECK && !port_opt[O_mind6_filter]) mind6_filter[handle].left = 0;
		else
		{
			((void (__stdcall *)(u32, u32, u32, u32 *, u32 *))0x1963fb)(azimuth, *(u32 *)(voice + 0x10c), (kind & 0xffff) == 2 || (kind & 0x80010000) == 0x10000, &left, &right);
			minus = azimuth > 0x80000000;		/* below 0: the sign of the delay between the ears */
			if (left == mind6_filter[handle].left && right == mind6_filter[handle].right && minus == mind6_filter[handle].minus && (u32)__builtin_return_address(0) != 0x197902) return;
			mind6_filter[handle].left = left; mind6_filter[handle].right = right; mind6_filter[handle].minus = minus;
		}
	}
	mind6_old_filter(voice);
}
/* CSensauraI3DL2Source::Get1PoleLoPass: a cosine, a root and a power of ten from the settings of a sound, which hardly ever change: the last answers are kept */
static struct { u32 key[4]; int value; } mind6_pole[16];
__attribute__((naked)) static int __stdcall mind6_old_pole(u32 a, u32 b, u32 c, u32 d) { __asm__("pushl %ebp; movl %esp, %ebp; pushl %ecx; pushl %ecx; movl $0x198637, %eax; jmp *%eax"); }
__attribute__((used)) int __stdcall mind6_Get1PoleLoPass(u32 a, u32 b, u32 c, u32 d)
{
	u32 i = (b ^ b >> 4 ^ b >> 8) & 15; int value;

	if (!MIND6_CHECK && !port_opt[O_mind6_filter] || (int)a <= -10000 || !b) return mind6_old_pole(a, b, c, d);
	if (mind6_pole[i].key[1] == b && mind6_pole[i].key[0] == a && mind6_pole[i].key[2] == c && mind6_pole[i].key[3] == d) return mind6_pole[i].value;
	value = mind6_old_pole(a, b, c, d);
	mind6_pole[i].key[0] = a; mind6_pole[i].key[1] = b; mind6_pole[i].key[2] = c; mind6_pole[i].key[3] = d; mind6_pole[i].value = value;
	return value;
}
