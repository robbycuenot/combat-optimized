/* reading memory before it is needed. TOUCH really reads a line (this also brings in the page's address, without which the Pentium III ignores a prefetch) but nothing waits for the value; AHEAD only asks for it */
#pragma once
#define TOUCH(p) do { long touched_; __asm__ volatile("movl %1, %0" : "=r"(touched_) : "m"(*(long const *)(p))); } while (0)
#define AHEAD(p) __builtin_prefetch((p), 0, 3)
struct bitmap_data; struct model_geometry_part; struct shader; struct model;
/* one drawn part of a model, with everything found out about it that never changes within a map: 32 bytes, one line */
struct port_part { struct model_geometry_part *part; struct shader *shader; short permutation; signed char kind, index; struct bitmap_data *map[4]; unsigned short *list; };
struct port_parts { struct model const *model; unsigned long permutations[2]; short level, count[3]; struct port_part *first; struct port_parts *next; };
struct port_parts *port_parts_get(struct model const *model, char const *region_permutation_indices, short level);
enum { PORT_PARTS = 640 };
extern struct port_part port_part_pool[PORT_PARTS]; extern unsigned short port_part_bounds[PORT_PARTS]; extern int port_bounds_used;     /* boxes around what follows each bone: rasterizer_xbox_models.c */
extern struct port_part const *port_part_now;      /* the part being drawn, when its maps may be used */
extern unsigned short *port_list_head;             /* where the corner list drawn last hangs (port/chip/corner_lists.c) */
void port_list_ahead(unsigned short const *head), port_list_ahead_second(unsigned short const *head);
extern int port_tags_changed;                      /* counts maps loaded and left */
extern char *port_texture_base;                    /* where the texture cache keeps its entries: a guess, only for reading ahead */
/* for level data; needs model_send_options.h */
#define TOUCH_TAG(p) do { if (MODEL_SEND(4)) AHEAD(p); else TOUCH(p); } while (0)
