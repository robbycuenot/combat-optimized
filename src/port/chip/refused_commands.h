/* When the graphics chip refuses a command, Direct3D's interrupt code (0x18a630) prints an error and stops with int 3: the whole console freezes. The chip has only left the command out, so note it and go on.
   Runs inside the interrupt: no SSE registers, no waiting. port_refused_log() writes it down from the game later. Read with refused2.py */
struct port_refused { u32 source, channel, class, method, data, get, put, sub, state, pictures, phase, block, regs[96], stream[1024]; };
struct port_refused port_refusals[2]; volatile u32 port_refused_count; extern int port_pictures; static int g_phase, mapped(u32, u32);
__attribute__((used, target("no-sse,no-mmx"))) void __cdecl port_refused(char const *text, u32 source, u32 channel, u32 class, u32 method, u32 data)
{
	struct port_refused *r = port_refusals; u32 i, n = port_refused_count++, a;
	(void)text; if (n >= 2) return;
	r += n; r->source = source; r->channel = channel; r->class = class; r->method = method; r->data = data; r->pictures = port_pictures; r->phase = g_phase;
	r->regs[95] = 1; r->get = *(volatile u32 *)0xFD003244; r->put = *(volatile u32 *)0xFD003240; r->sub = *(volatile u32 *)0xFD00324C; r->state = *(volatile u32 *)0xFD003228;
	for (i = 0; i < 24; i++) r->regs[i] = *(volatile u32 *)(0xFD400820 + 4 * i);		/* surfaces: base, offset, line length, limits */
	for (i = 0; i < 8; i++) r->regs[24 + i] = *(volatile u32 *)(0xFD400700 + 4 * i);
	for (i = 0; i < 32; i++) r->regs[32 + i] = *(volatile u32 *)(0xFD100240 + 4 * i);		/* tiles: place, limit, line length, state */
	a = (0x80000000 | (r->get & 0x03fffffc)) - 768 * 4;
	for (i = 0; i < 1024; i++) r->stream[i] = mapped(a + 4 * i, 4) ? *(volatile u32 *)(a + 4 * i) : 0xEEEEEEEE;
}
static void port_refused_on(void)
{
	u32 flags, cr0; u8 *at = (u8 *)0x18a758; static int done; static u32 told; u32 n = port_refused_count;
	if (n != told) { struct port_refused *r = port_refusals; port_log("!chip refused: a command, %u in all: source %X class %X method %X data %X, surface %X %X pitch %X", n, r->source, r->class, r->method, r->data, r->regs[2], r->regs[3], r->regs[14]); told = n; }
	if (done) return;
	done = 1; if (*at != 0xE8 || at[8] != 0xCC) { port_log("!refused: other code there"); return; }
	__asm__ volatile("pushfl; popl %0; cli; movl %%cr0, %1" : "=r"(flags), "=r"(cr0)); __asm__ volatile("movl %0, %%cr0" : : "r"(cr0 & ~0x10000u));
	*(u32 *)(at + 1) = (u32)port_refused - (u32)at - 5; at[8] = 0x90;
	__asm__ volatile("movl %0, %%cr0" : : "r"(cr0) : "memory"); __asm__ volatile("pushl %0; popfl" : : "r"(flags) : "cc", "memory");
}
