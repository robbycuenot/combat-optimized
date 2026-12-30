/* 1920x1080 with one screen buffer: the copy of the finished picture may begin a few ms before the refresh. Included by output.h.

   Until now the chip waited for the refresh and then copied, in front of the line the television is being sent. A picture that was finished
   just too late for one refresh stood still until the next, 33 ms on.
   The copy is much faster than the scan. So near the end of a refresh it may also run BEHIND the scan: when it begins W before the refresh,
   the lines sent before W are out already, and the last lines, which are not, are only reached when the scan is past them, as long as the
   copy as a whole takes longer than W. What is sent next is the new picture from its first line on. No half picture is seen either way.

   How: before the chip waits (CHIP_FLIP_STALL) it calls the processor (port_copy_asked, inside Direct3D's interrupt work). That sets a timer
   for the moment W before the refresh, or lets the chip go at once if that is past. Letting go is the same count in the chip that Direct3D
   raises at the refresh when it shows the buffer. Direct3D still does that, one time too many then, and as there are two buffers the count
   goes round after two: one more at the refresh (port_copy_refresh) and it is right again. If anything is unusual nothing is done, and the
   chip waits for the refresh as before.

   W is never more than three quarters of the shortest copy measured so far, less .3 ms, and the copy is sent in eight bands from top to
   bottom, so that the last lines are certain to come last.

   Option: O_early_copy_1080, the most W may be, in tenths of a ms. 0: off, and the commands are the same as before.
   Needs: port_copy_refresh from the game's refresh interrupt, port_copy_seen from frame.c, port_copy_end before another program starts.
   All three functions called by Direct3D or the kernel run one after the other, never inside each other. No SSE there. */
#define EARLY_COPY_CODE __attribute__((noinline, target("no-sse,no-mmx")))
__declspec(dllimport) void __stdcall KeInitializeTimerEx(void *timer, int kind);
__declspec(dllimport) void __stdcall KeInitializeDpc(void *dpc, void *function, void *context);
__declspec(dllimport) unsigned char __stdcall KeSetTimer(void *timer, __int64 due, void *dpc);
__declspec(dllimport) unsigned char __stdcall KeCancelTimer(void *timer);
extern int port_mhz;
/* counts to look at: [0] copies begun early, [1] at the refresh, [2] timers set, [3] a second picture before the refresh */
unsigned long port_early_copies[4];
unsigned long port_copy_least; /* us, the shortest copy so far; 0: none measured */
static struct {
	unsigned long long timer[6], dpc[5]; /* the kernel's own: 40 and 28 bytes */
	int ready, waiting /* the chip, for a refresh */, owed /* let go early: Direct3D's own count is still to come */;
	unsigned long refresh /* processor clock */, period /* us between two, 0: not known */, flips;
} port_copy_state;
void port_copy_seen(unsigned long us)
{
	if (us >= 1000 && us <= 20000 && (!port_copy_least || us < port_copy_least)) port_copy_least = us;
}
static EARLY_COPY_CODE void early_copy_go(void)
{
	CHIP_REGISTER(CHIP_FLIP_COUNT) |= 2; /* a buffer has been shown */
}
/* us from now until the copy may begin; -1: wait for the refresh */
static EARLY_COPY_CODE long early_copy_wait(void)
{
	unsigned long since = (processor_clock() - port_copy_state.refresh) / port_mhz, lead = port_opt[O_early_copy_1080] * 100, most = port_copy_least / 4 * 3;
	if (port_opt[O_early_copy_1080] <= 0 || most < 800 || !port_copy_state.period || since >= port_copy_state.period) return -1;
	most -= 300;
	if (lead > most) lead = most;
	lead = port_copy_state.period - lead;
	return since >= lead ? 0 : lead - since;
}
static EARLY_COPY_CODE void early_copy_try(void)
{
	long us;
	if (!port_copy_state.waiting || port_copy_state.owed) return;
	us = early_copy_wait();
	if (us < 0) return;
	if (!us)
	{
		port_copy_state.waiting = 0;
		port_copy_state.owed = 1;
		port_early_copies[0]++;
		early_copy_go();
		return;
	}
	port_early_copies[2]++;
	KeSetTimer(port_copy_state.timer, -(__int64)(us * 10), port_copy_state.dpc);
}
static EARLY_COPY_CODE void __stdcall early_copy_timer(void *dpc, void *context, void *a, void *b) { early_copy_try(); }
static EARLY_COPY_CODE void __cdecl port_copy_asked(unsigned long context)
{
	port_copy_state.waiting = 1;
	early_copy_try();
}
/* in every refresh, after Direct3D's own work for it */
EARLY_COPY_CODE void port_copy_refresh(void)
{
	unsigned long now = processor_clock(), us, flips;
	if (!port_one_screen || !port_copy_state.ready) return;
	us = (now - port_copy_state.refresh) / port_mhz;
	port_copy_state.refresh = now;
	port_copy_state.period = us > 32700 && us < 34000 ? 33367 : us > 16300 && us < 17100 ? 16683 : 0;
	flips = D3D_DEVICE[(D3D_MINIPORT + D3D_FLIPS_DONE) / 4];
	if (flips == port_copy_state.flips) return;
	port_copy_state.flips = flips;
	if (!port_copy_state.owed)
	{ /* Direct3D has let it go */
		port_early_copies[1] += port_copy_state.waiting;
		port_copy_state.waiting = 0;
	}
	else if (port_copy_state.waiting)
	{ /* the next picture is waiting already, and Direct3D's count has let that one go: its own is owed now */
		port_copy_state.waiting = 0;
		port_early_copies[3]++;
	}
	else
	{
		early_copy_go();
		port_copy_state.owed = 0;
	}
}
/* before the chip's wait. 1: the copy may begin early and has to go from top to bottom */
static int early_copy_ask(void)
{
	unsigned long *d = D3D_DEVICE, *p;
	if (port_opt[O_early_copy_1080] <= 0 || !port_one_screen || port_second_screen || d[D3D_PRESENT_INTERVAL / 4] == D3DPRESENT_INTERVAL_IMMEDIATE)
		return 0;
	if (!port_copy_state.ready)
	{
		KeInitializeTimerEx(port_copy_state.timer, 0);
		KeInitializeDpc(port_copy_state.dpc, early_copy_timer, 0);
		port_copy_state.flips = d[(D3D_MINIPORT + D3D_FLIPS_DONE) / 4] - 1;
		port_copy_state.ready = 1;
		return 0; /* from the next picture on */
	}
	p = D3D_START_PUSH(d); /* as D3DDevice_InsertCallback, which this library has not */
	*p++ = CHIP_COMMAND(CHIP_WAIT_FOR_IDLE, 1);
	*p++ = 0;
	*p++ = CHIP_COMMAND(CHIP_CALL_FUNCTION, 1);
	*p++ = (unsigned long)port_copy_asked;
	*p++ = CHIP_COMMAND(CHIP_CALL, 1);
	*p++ = CHIP_CALL_IS_FUNCTION;
	*d = (unsigned long)p;
	return 1;
}
void port_copy_end(void) /* before the game starts another program */
{
	port_opt[O_early_copy_1080] = 0;
	if (port_copy_state.ready) KeCancelTimer(port_copy_state.timer);
}
