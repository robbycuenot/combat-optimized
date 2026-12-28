/* two functions of the sound library that did the same work again for each playing sound and each picture (hooks: table in d3d_fast.c; 0:
   the old functions, whole). LoadHRTFFilter sends 19 words to the sound chip over the slow bus: the ear filter for a sound's direction. The
   filters are 3 to 12 degrees apart, so from one picture to the next it is nearly always the filter the chip has already for that voice:
   then nothing is sent. A voice that is set up anew (AllocateVoiceResources takes the filter away and calls from 0x1978fd) always gets it.
   All in whole numbers: no floating point registers, wherever the library calls from. */
#include "port/system/port.h"
#include "port/system/library.h"
#ifndef SIGHT_CHECK
#define SIGHT_CHECK 0
#endif
enum { SIGHT_VOICES = 256 };
static struct {
	u32 left, right, minus;
} sight_filter[SIGHT_VOICES];
/* the first instructions, which the jump to ours has replaced, then on behind them; the same way for the other two */
__attribute__((naked)) static void __fastcall sight_old_filter(void *voice)
{
	__asm__("pushl %ebp; movl %esp, %ebp; subl $0x1c, %esp; movl $0x196fdb, %eax; jmp *%eax");
}
__attribute__((used)) void __fastcall sight_LoadHRTFFilter(char *voice)
{
	u32 handle = *(u32 *)(voice + 0x10), left, right, minus, azimuth = *(u32 *)(voice + 0x108),
		kind = *(u32 *)(*(char **)(*(char **)(voice + 0xc) + 0xcc) + 8);

	if (handle < SIGHT_VOICES)
	{
		if (!SIGHT_CHECK && !port_opt[O_kept_ear_filters])
			sight_filter[handle].left = 0;
		else
		{
			SOUND_FILTER_PAIR(azimuth, *(u32 *)(voice + 0x10c), (kind & 0xffff) == 2 || (kind & 0x80010000) == 0x10000, &left, &right);
			minus = azimuth > 0x80000000; /* below 0: the sign of the delay between the ears */
			if (left == sight_filter[handle].left && right == sight_filter[handle].right && minus == sight_filter[handle].minus &&
				(u32)__builtin_return_address(0) != SOUND_NEW_VOICE_RETURN)
				return;
			sight_filter[handle].left = left;
			sight_filter[handle].right = right;
			sight_filter[handle].minus = minus;
		}
	}
	sight_old_filter(voice);
}
/* CSensauraI3DL2Source::Get1PoleLoPass: a cosine, a root and a power of ten from the settings of a sound, which hardly ever change: the
   last answers are kept */
static struct {
	u32 key[4];
	int value;
} sight_pole[16];
__attribute__((naked)) static int __stdcall sight_old_pole(u32 a, u32 b, u32 c, u32 d)
{
	__asm__("pushl %ebp; movl %esp, %ebp; pushl %ecx; pushl %ecx; movl $0x198637, %eax; jmp *%eax");
}
__attribute__((used)) int __stdcall sight_Get1PoleLoPass(u32 a, u32 b, u32 c, u32 d)
{
	u32 i = (b ^ b >> 4 ^ b >> 8) & 15;
	int value;

	if (!SIGHT_CHECK && !port_opt[O_kept_ear_filters] || (int)a <= -10000 || !b) return sight_old_pole(a, b, c, d);
	if (sight_pole[i].key[1] == b && sight_pole[i].key[0] == a && sight_pole[i].key[2] == c && sight_pole[i].key[3] == d)
		return sight_pole[i].value;
	value = sight_old_pole(a, b, c, d);
	sight_pole[i].key[0] = a;
	sight_pole[i].key[1] = b;
	sight_pole[i].key[2] = c;
	sight_pole[i].key[3] = d;
	sight_pole[i].value = value;
	return value;
}
