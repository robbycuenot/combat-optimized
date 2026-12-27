/* Level data the processor alone reads, taken out of memory and fetched again from the disk: the interface (cold_pages = HOW, animation_frames = WHAT and WHEN). Code: port/memory/cold_pages_code.h, compiled into cache_files.c.
   Everything is chosen at the start of the program (port_opt[O_cold_pages]); with 0 every call costs one test and answers "it is here".
   Order at a level load:  scenario_tags_load (all tags are in memory) -> port_cold_add(...) for every range -> port_cold_commit() -> the first section is read.
   add and commit may only be called there: cold_pages commits by itself in cold_tags_loaded (cold_pages_code.h), where a line marks the place for the port_cold_add and port_cold_give calls.
   Only whole 4 KB pages inside a range go; its ragged ends stay, always. Ranges may touch each other: neighbours are joined before the pages are counted.
   The data must never be written to: a page that goes is thrown away, not saved.
   All of these from the game's own thread only. A page never disappears between two calls: only inside port_cold_need (when something is missing), port_cold_commit, and
   port_cold_idle (once a picture, before the game's step). Pages needed in the last COLD_PAGES_CALM pictures go last, and what one port_cold_need call
   brought stays through that call. A touch of anything missing is caught, fetched and counted (port_cold_stats), so a forgotten call costs time, not correctness. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int  port_cold_add(void const *start, unsigned long size);              /* this range may be taken away; a number, or -1: nothing here can go (switched off, no whole page) */
void port_cold_give(void const *start, unsigned long size);             /* before commit: these whole pages of the tags hold nothing any more (model8), the pool gets them */
void *port_cold_window(void const *own, unsigned long own_size, unsigned long size);   /* one address for own memory plus level pages, see cold_pages_code.h (sound_pages) */
void port_cold_never(void const *start, unsigned long size);            /* after all adds: this part of what was added is never used (prog8): out first, never fetched ahead, need and the net still bring it */
void *port_cold_run(unsigned long *size, unsigned long *physical);       /* the gap-free run for the chip, for the whole life of the program: physical is what the chip gets; returned: a write combining address
                                                                           for the processor and the disk. NEVER physical | 0x80000000: level data has those addresses. size 0: there is none */
void port_cold_commit(void);                                            /* all ranges are known: frees the memory. Afterwards most of it is NOT in memory (the pool starts filled in the order of adding) */
int  port_cold_here(void const *p, unsigned long size);                 /* 1: all of it is in memory now (also for addresses that were never added) */
void port_cold_want(void const *p, unsigned long size, int urgency);    /* fetch in the background; the highest urgency first, the oldest first among equals. 0 to 255 */
void port_cold_need(void const *p, unsigned long size);                 /* returns only when it is in memory; marks it as just used */
void port_cold_used(void const *p, unsigned long size);                 /* marks as just used what is here; never waits */
void port_cold_idle(void);                                              /* once a picture: takes in what has arrived, sends the next request (cold_pages calls it itself) */
long port_cold_pool(void);                                              /* bytes of cold data that fit in memory now; differs from section to section. 0: switched off */
extern int port_cold_on;                                                /* 1 between commit and the end of the level */
#ifdef __cplusplus
}
#endif
