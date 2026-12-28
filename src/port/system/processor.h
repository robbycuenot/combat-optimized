/* The few instructions of the processor that C has no words for, for all of our own code. */
#pragma once
static __inline unsigned long processor_clock(void) /* the low half of the time stamp counter, 733 to a microsecond */
{
	unsigned long low;
	__asm__ volatile("rdtsc" : "=a"(low) : : "edx");
	return low;
}
/* nothing may come in between: flags = interrupts_off(); ... interrupts_back(flags); */
static __inline unsigned long interrupts_off(void)
{
	unsigned long flags;
	__asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
	return flags;
}
static __inline void interrupts_back(unsigned long flags) { __asm__ volatile("pushl %0; popfl" : : "r"(flags) : "cc", "memory"); }
/* the same, and write-protected tables of the library may be changed until then */
static __inline unsigned long write_protection_off(unsigned long *flags)
{
	unsigned long cr0;
	__asm__ volatile("pushfl; popl %0; cli; movl %%cr0, %1" : "=r"(*flags), "=r"(cr0));
	__asm__ volatile("movl %0, %%cr0" : : "r"(cr0 & ~0x10000ul));
	return cr0;
}
static __inline void write_protection_back(unsigned long cr0, unsigned long flags)
{
	__asm__ volatile("movl %0, %%cr0; pushl %1; popfl" : : "r"(cr0), "r"(flags) : "memory", "cc");
}
