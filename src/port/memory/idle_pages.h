/* Fixed tables that lie idle most of the time give their pages back to the system and get them again, as zeros, when they are wanted.
   Option O_idle_pages, bits (0: nothing is given back):
   - 1: our own menus (settings_screens.h), 88 KB. They are there only while the main menu or a pause menu of the campaign is.
   - 2: the 44 KB list of what a limp body can touch. It is on the stack instead: collision_get_features_in_sphere empties it before
     every use.
   - 4: what 1 and 2 save goes to the texture cache, from the next start on.
   The kernel does the same with the sections of the xbe (XeUnloadSection): it decommits whole pages of the image. All of this happens on
   the game's thread. */
#pragma once
#include "port/system/port.h"
enum { IDLE_PAGES_MENUS = 1, IDLE_PAGES_LIMP = 2, IDLE_PAGES_TEXTURES = 4, IDLE_PAGES_SIZE = 4096 };
/* at and size: whole pages */
struct idle_pages {
	void *at;
	unsigned long size;
	int gone;
};
int port_idle_pages_give(struct idle_pages *p); /* 1: they are gone */
int port_idle_pages_take(struct idle_pages *p); /* 1: they are there. 0: no memory, nothing has changed */
extern struct idle_pages port_idle_menus, port_idle_limp;
void port_idle_pages_start(void); /* before anything large is allocated */
