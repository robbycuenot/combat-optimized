/* Names for what our code reaches by its address: functions and data of the libraries in the player's default.xbe (Direct3D, films, sound),
   the page tables, registers and commands of the graphics chip. Functions with a symbol in build/libsyms.json are called by name instead
   where a header declares them. */
#pragma once

/* ---- Direct3D */
/* the device. Its first word says where the next command for the chip goes: p = D3D_START_PUSH(d); *p++ = ...; *d = (unsigned long)p; */
#define D3D_DEVICE (*(unsigned long **)0x192390)
#define D3D_START_PUSH(device) (((unsigned long *(__stdcall *)(void *))0x188660)(device)) /* XMETAL_StartPush */
#define D3D_START_PUSH_COUNT(device, words) (((unsigned long *(__stdcall *)(void *, unsigned long))0x188680)(device, words))
#define D3D_KICK_PUSH_BUFFER() (((void(__stdcall *)(void))0x181070)()) /* D3DDevice_KickPushBuffer: the chip may read all there is */
#define D3D_SET_FENCE(flags) (((unsigned long(__stdcall *)(unsigned long))0x188230)(flags)) /* D3D::SetFence */
#define D3D_BLOCK_ON_TIME(fence, always) (((void(__stdcall *)(unsigned long, int))0x1882d0)(fence, always)) /* D3D::BlockOnTime */
#define D3D_GET_PITCH(surface) (((unsigned long(__stdcall *)(void *))0x1811e0)(surface)) /* D3D::PixelJar::GetPitch */
#define D3D_DISPLAY_CAPABILITIES() (((unsigned long(__stdcall *)(void))0x189F80)()) /* D3D::CMiniport::GetDisplayCapabilities */
#define D3D_IS_FLIP_PENDING(miniport) (((int(__fastcall *)(void *))0x18a1a0)(miniport)) /* D3D::CMiniport::IsFlipPending */
#define D3D_BLOCK_UNTIL_VERTICAL_BLANK() (((void(__stdcall *)(void))0x181170)()) /* D3DDevice_BlockUntilVerticalBlank */
#define D3D_DISPLAY_MODES 0x18E748 /* D3D::g_DisplayModes, 191 lines */
#define D3D_TILE_PITCHES 0x18df84 /* the last but one of D3D::g_TilePitches */
#define D3D_MULTISAMPLE_TYPE (*(unsigned long *)0x18F598) /* D3D__RenderState[D3DRS_MULTISAMPLETYPE] */
#define D3D_MULTISAMPLE_ANTIALIAS (*(unsigned long *)0x18F590) /* D3D__RenderState[D3DRS_MULTISAMPLEANTIALIAS] */
#define AV_SET_DISPLAY_MODE ((unsigned long *)0x1D67C4) /* the game's link to the kernel's AvSetDisplayMode */
#define XAPI_SLEEP(ms) (((void(__stdcall *)(unsigned long))0x12ebb)(ms))
#define XAPI_CREATE_THREAD(security, stack, start, argument, flags, id) \
	(((void *(__stdcall *)(void *, unsigned long, void *, void *, unsigned long, unsigned long *))0x12be3)( \
		security, stack, start, argument, flags, id))
#define XAPI_SET_THREAD_PRIORITY(thread, priority) (((int(__stdcall *)(void *, int))0x129d5)(thread, priority))
/* Direct3D counts its pieces of work: how far the chip has come, and the number given out last */
#define D3D_CHIP_TIME (**(unsigned long **)&D3D_DEVICE[0x3f0 / 4])
#define D3D_NEW_TIME D3D_DEVICE[0x1c / 4]
/* places in the device, in bytes */
enum {
	D3D_RENDER_TARGET = 0x40c, /* the surface that is drawn into */
	D3D_DEPTH_TARGET = 0x410,
	D3D_SAMPLE_SCALE = 0x500, /* two floats: dots of a sample across and down */
	D3D_BUFFER_COUNT = 0x214c, /* how many screen buffers */
	D3D_BUFFERS = 0x2150, /* their surfaces, 6 words each: Common, Data, Lock, Format, Size, Parent */
	D3D_MINIPORT = 0x2308,
	D3D_MINIPORT_FLAGS = 0x208, /* in the miniport */
	D3D_FLAG_FIELDS = 0x200000, /* interlaced: every second field is shown from one line further on */
	D3D_FLIPS_DONE = 0x210, /* in the miniport: pictures shown so far */
	D3D_PRESENT_INTERVAL = 0x2b64 /* read by every Present */
};

/* what D3D_DISPLAY_CAPABILITIES says: the cable, and what the dashboard allows */
enum { CAPABILITY_CABLE = 0xff, CAPABILITY_HD_CABLE = 4, CAPABILITY_720 = 0x20000, CAPABILITY_1080 = 0x40000, CAPABILITY_480 = 0x80000 };

/* ---- the film library (Bink) */
#define BINK_TAKE_MEMORY (*(void **)0x3acd80) /* what radmalloc and radfree call */
#define BINK_GIVE_MEMORY (*(void **)0x3acd84)
#define BINK_READER (*(void ***)0x3acd9c) /* its thread that reads ahead; [3]: the handle */
enum { BINK_SECTIONS = 0x1b6c80, BINK_SECTIONS_END = 0x1cf4cc }; /* BINK to BINK32M, the code */

/* ---- the sound library */
/* GetHRTFFilterPair */
#define SOUND_FILTER_PAIR ((void(__stdcall *)(unsigned long, unsigned long, unsigned long, unsigned long *, unsigned long *))0x1963fb)
#define SOUND_SAMPLES_TO_BYTES ((unsigned long(__fastcall *)(char *, unsigned long, unsigned long))0x19643e)
#define SOUND_BYTES_TO_SAMPLES ((unsigned long(__fastcall *)(char *, unsigned long, unsigned long))0x198cea)
/* GetPhysicalMemoryProperties */
#define SOUND_PHYSICAL ((unsigned long(__stdcall *)(unsigned long, unsigned long, unsigned long *, unsigned long *))0x19acdd)
#define SOUND_REMOVE_ENTRY ((void(__stdcall *)(unsigned long *))0x194b7b) /* RemoveEntryList */
#define SOUND_REGISTER(at) (*(volatile unsigned long *)(0xfe800000 + (at)))
enum {
	SOUND_NEW_VOICE_RETURN = 0x197902, /* behind AllocateVoiceResources' call of LoadHRTFFilter */
	SOUND_FREE = 0x20010, /* words the sound chip can take now */
	SOUND_LIST_PAGE = 0x20190, /* which 64 entries of the lists the next two show */
	SOUND_LIST_ADDRESS = 0x20600, /* + 8 * entry */
	SOUND_LIST_SAMPLES = 0x20604
};

/* ---- commands for the chip: how many words follow, and where the first of them goes (names as in the NV097 lists of the open drivers) */
#define CHIP_COMMAND(method, words) ((words) << 18 | (method))
enum {
	CHIP_CALL = 0x100, /* stops for the processor: Direct3D's interrupt code (0x18a430) does what the word says */
	CHIP_CALL_IS_FUNCTION = 0x314, /* that word: call the function CHIP_CALL_FUNCTION names */
	CHIP_CALL_FUNCTION = 0x1d8c, /* the depth to clear to, which Direct3D uses to hand over a value */
	CHIP_WAIT_FOR_IDLE = 0x110,
	CHIP_FLIP_READ = 0x120, /* 3 words: buffer shown, buffer drawn, how many */
	CHIP_FLIP_STALL = 0x130, /* waits until the buffer drawn next has left the screen */
	CHIP_CLIP_HORIZONTAL = 0x200, /* 2 words: width << 16, height << 16 */
	CHIP_SURFACE_FORMAT = 0x208,
	CHIP_SURFACE_PITCH = 0x20c, /* 3 words: line lengths, colour, depth */
	CHIP_WINDOW_HORIZONTAL = 0x2c0, /* window 0: first | last << 16, both included */
	CHIP_WINDOW_VERTICAL = 0x2e0,
	CHIP_REPORT = 0x17d0,
	CHIP_VERTEX_2F = 0x1880, /* + 8 * register: two floats */
	CHIP_VERTEX_2S = 0x1900, /* + 4 * register: two shorts */
	CHIP_VERTEX_4F = 0x1a00, /* + 16 * register: four floats */
	CHIP_ANTIALIASING = 0x1d7c
};

/* ---- memory */
#define PHYSICAL(address) ((unsigned long)(address) & 0x3ffffff) /* as the chip counts: 64 MB from 0 */
#define PHYSICAL_END 0x3ffb000 /* the kernel's own memory begins here */
/* memory for the chip, not kept in the processor's cache; needs MmAllocateContiguousMemoryEx */
#define CHIP_MEMORY(size, alignment) MmAllocateContiguousMemoryEx(size, 0, PHYSICAL_END, alignment, 0x404)
/* an entry per 4 KB; bits: 1 there, 2 may be written, 0x20 used, 0x40 changed */
#define PAGE_TABLES ((unsigned long volatile *)0xC0000000)
#define PAGE_DIRECTORY ((unsigned long volatile *)0xC0300000) /* an entry per 4 MB; 0x80: one page of 4 MB */
#define XBE_SECTION_COUNT (*(int *)0x1011c) /* in the head of the running default.xbe */
#define XBE_SECTIONS 0x10120 /* the address of the list of sections is here */

/* ---- registers of the chip */
#define CHIP_REGISTER(at) (*(volatile unsigned long *)(0xfd000000 + (at)))
enum {
	CHIP_FLIP_COUNT = 0x40071c, /* writing bit 1 counts a buffer as shown */
	CHIP_CLOCK_REGISTER = 0x680500, /* bits 8 to 15: multiplier, 16.667 MHz * n / 2 */
	CHIP_LINES = 0x680800, /* the picture that is sent, less 1 */
	CHIP_LINES_TOTAL = 0x680804, /* with those between two pictures, less 1 */
	CHIP_LINES_RESTART = 0x680808, /* in this line the part that reads the picture from memory begins the next one */
	CHIP_LINES_SYNC = 0x68080C,
	CHIP_DOTS = 0x680820
};
