/* large pages, the safe side. Included by frame.c.
   The page tables of a program are ordinary pages to the kernel. It moves them when it needs a gap-free piece of memory, and gives one back
   when the last page in it goes. It then corrects its own directory only: ours would still lead to the old place, which already belongs to
   somebody else. In this kernel two functions do that: MmAllocateContiguousMemoryEx moves, NtFreeVirtualMemory gives back (XeUnloadSection
   calls it inside the kernel). MmSetAddressProtect can change the kind of memory below a large page. Each of them is reached through one
   entry of the program's import table, by the game, Direct3D, DirectSound, USB and network code alike. So those entries lead here: the
   kernel's own directory is loaded before the call, on whichever thread it comes, and ours only returns at the end of a picture, built
   anew, when no such call is running. New page tables are no danger: port_large_fault copies them. Without such a call this costs nothing.
 */
extern void *volatile guard_alloc_ex __asm__("__imp__MmAllocateContiguousMemoryEx@20");
extern void *volatile guard_alloc __asm__("__imp__MmAllocateContiguousMemory@4");
extern void *volatile guard_free __asm__("__imp__NtFreeVirtualMemory@12");
extern void *volatile guard_kind __asm__("__imp__MmSetAddressProtect@12");
extern void *volatile guard_unload __asm__("__imp__XeUnloadSection@4");
static void *(EXP *kernel_alloc_ex)(u32, u32, u32, u32, u32), *(EXP *kernel_alloc)(u32);
static long(EXP *kernel_free)(void **, u32 *, u32);
static void(EXP *kernel_kind)(void *, u32, u32);
static long(EXP *kernel_unload)(void *);
static volatile u32 guard_calls, guard_inside;
static volatile int port_large_resting;
volatile u32 port_large_rests;

/* any thread, any moment. The page fault gate stays: a checkpoint may have put its own before it */
static void guard_rest(void)
{
	u32 f = interrupts_off();
	guard_calls++;
	if (port_large_on && !port_large_resting)
	{
		large_load(port_large_theirs);
		port_large_resting = 1;
		port_large_rests++;
	}
	interrupts_back(f);
}
static void guard_enter(void)
{
	__asm__ volatile("incl %0" : "+m"(guard_inside) : : "cc");
	guard_rest();
}
static void guard_leave(void) { __asm__ volatile("decl %0" : "+m"(guard_inside) : : "cc"); }
static void *EXP guarded_alloc_ex(u32 size, u32 low, u32 high, u32 align, u32 kind)
{
	void *p;
	guard_enter();
	p = kernel_alloc_ex(size, low, high, align, kind);
	guard_leave();
	return p;
}
static void *EXP guarded_alloc(u32 size)
{
	void *p;
	guard_enter();
	p = kernel_alloc(size);
	guard_leave();
	return p;
}
static void EXP guarded_kind(void *at, u32 size, u32 kind)
{
	/* only "may be written" changes: every page stays ordinary cached memory */
	if (!(kind & 0x600))
	{
		kernel_kind(at, size, kind);
		return;
	}
	guard_enter();
	kernel_kind(at, size, kind);
	guard_leave();
}
static long EXP guarded_unload(void *section)
{
	long r;
	guard_enter();
	r = kernel_unload(section);
	guard_leave();
	return r;
}
/* would a page table be empty without these pages? */
static int guard_empties(u32 from, u32 to)
{
	u32 i, k, f;
	int kept;
	if (to < from || to >= 0x80000000) return 1;
	for (i = from >> 22; i <= to >> 22; i++)
	{
		f = interrupts_off();
		kept = !(PAGE_DIRECTORY[i] & 1);
		for (k = i << 10; !kept && k < i + 1 << 10; k++)
			if (PAGE_TABLES[k] && (k < from >> 12 || k > to >> 12)) kept = 1;
		interrupts_back(f);
		if (!kept) return 1;
	}
	return 0;
}
static long EXP guarded_free(void **at, u32 *size, u32 kind)
{
	long r;
	u32 from = (u32)*at, to = from + *size - 1, i;
	if (!*size || guard_empties(from, to))
	{
		guard_enter();
		r = kernel_free(at, size, kind);
		guard_leave();
		return r;
	}
	r = kernel_free(at, size, kind);
	/* a table may have gone all the same: two threads at once gave back a half each */
	for (i = from >> 22; i <= to >> 22; i++)
		if (!(PAGE_DIRECTORY[i] & 1))
		{
			guard_rest();
			break;
		}
	return r;
}
/* once, before our directory is used for the first time */
static void guard_start(void)
{
	u32 f, cr0;
	if (kernel_alloc_ex) return;
	kernel_alloc = guard_alloc;
	kernel_free = guard_free;
	kernel_kind = guard_kind;
	kernel_unload = guard_unload;
	f = interrupts_off();
	kernel_alloc_ex = guard_alloc_ex;
	__asm__ volatile("movl %%cr0, %0" : "=r"(cr0));
	__asm__ volatile("movl %0, %%cr0" : : "r"(cr0 & ~0x10000u) : "memory"); /* the table is read-only */
	guard_alloc_ex = guarded_alloc_ex;
	guard_alloc = guarded_alloc;
	guard_free = guarded_free;
	guard_kind = guarded_kind;
	guard_unload = guarded_unload;
	__asm__ volatile("movl %0, %%cr0" : : "r"(cr0) : "memory");
	interrupts_back(f);
}
/* our directory, all of it new, and in use from here on. 0: such a call runs, or came in between: the next picture tries again. known: only
   what was a large page before */
static int large_begin(int known)
{
	u32 calls = guard_calls, cr3, f;
	int i, n = 0, large, *count = (int *)&port_large_count;
	u32 *mine = port_large_dir;
	if (guard_inside) return 0;
	for (i = 0; i < 1024; i++)
	{
		large = i >= 0x200 && i < 0x210 && (!known || mine[i] & 0x80) && large_plain(i);
		n += large;
		mine[i] = large ? (i - 0x200) << 22 | 0xe3 : PAGE_DIRECTORY[i];
	}
	f = interrupts_off();
	if (guard_inside || calls != guard_calls)
	{
		interrupts_back(f);
		return 0;
	}
	if (!port_large_on)
	{
		__asm__ volatile("movl %%cr3, %0" : "=r"(cr3));
		port_large_theirs = cr3;
		large_gate((u32)port_large_fault);
	}
	large_load((port_large_theirs & 0xfff) | ((u32)mine & 0x7fffffff));
	port_large_on = 1;
	port_large_resting = 0;
	*count = n;
	interrupts_back(f);
	return 1;
}
