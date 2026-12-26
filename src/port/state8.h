/* state8: memory that lies idle most of the time. Chosen at start (O_state8, default STATE8_START): the blocks are made once, so changing it later does nothing.
   1  the picture's own index lists (192 KB, read by the processor only: Direct3D copies them into the command buffer) and the pool of matrices and lights for things drawn later (96 KB) live in the bottom of the main thread's stack instead of the heap. The stack is 512 KB because
      looking for a place to flee or to shoot from needs up to ~372 KB of it, in the game's step. Drawing needs at most ~175 KB (lightning 148). Both start empty in every
      window and are done with at its end, so the step may write over them between two pictures. 72 pages of the heap less
   2  the 144 KB for counting corners (a developer's statistic) are only taken when something is counted. 36 pages
   4  the code for films (Bink, 24 whole pages) is thrown away at start and read again from the xbe for a film */
#pragma once
#include "prof.h"
#ifndef STATE8_START
#define STATE8_START 0
#endif
enum { STATE8_STACK = 1, STATE8_COUNTING = 2, STATE8_FILMS = 4, STATE8_INDICES_AT = 0, STATE8_POOL_AT = 0x30000, STATE8_SHARED = 0x48000 };
void *port_state8_stack(unsigned long at, unsigned long size);		/* 0: not here, use the heap */
int port_state8_films(int on);		/* 0: could not be read */
