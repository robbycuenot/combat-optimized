/* texmem: the texture cache may consist of several pieces of memory (port_opt[O_texture_pieces]; 0: one piece, as ever). Code:
   port/memory/texture_pieces_code.h, compiled into xbox_texture_cache.c. All from the game's own thread. Memory handed over must be
   gap-free, at its ordinary address (0x80000000 | physical), 4 KB pages, at least 16 KB, readable by the chip; its contents are lost. While
   the cache has it, it is write-combined like the cache itself; it goes back as ordinary memory. A texture needs one gap-free place, so
   pieces under 64 KB serve little: of the levels' textures (by bytes) a quarter fits into 64 KB, half into 128, three quarters into 256,
   95% into 352. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int port_texture_run_add(
	void *at, unsigned long size); /* between texture_cache_open and _close, not while a film has the cache's memory. 1: taken */
/* waits for the chip and the disk; afterwards nothing of it is used any more. The end of a level gives back all by itself */
void port_texture_run_back(void *at);
/* the part of the tag block below the level's section: NULL before another section is read, its address afterwards */
void port_texmem_section(void *start);
/* instead of port_texmem_section(NULL), if known: another section is about to be read and writes from here on */
void port_texmem_section_next(unsigned long low);
void port_texmem_level(void); /* all tags are in memory: takes the free run of slim_corners.h */
extern unsigned long port_slim_at, port_slim_size; /* that run; the same tentative definition stands in texture_pieces_code.h, so either
                                                      workspace links alone and both together (-fcommon) */
extern long port_texmem_pages; /* 4 KB pages the pieces add at the moment */
#ifdef __cplusplus
}
#endif
