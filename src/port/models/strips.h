/* Parts of models as runs of their own strip: which stretches of the corner list can be left out because they are outside of the picture or face away. The order of the triangles and of their
   corners stays as it was. Shared by port/chip/corner_lists.c, which makes and draws them, and rasterizer_xbox_models.c, which finds out what can be seen. Only at 480 lines */
#pragma once
#ifdef STRIPS_ON		/* the offline check: the frozen game has these switches at 0 */
#define STRIPS_OPT(o) ((o) == O_model_strips ? (STRIPS_ON) & 7 : (STRIPS_ON) >> 3 & 1)
#else
#define STRIPS_OPT(o) port_opt[o]
#endif
enum { STRIPS_MASK = 8, STRIPS_MOST = 32 * STRIPS_MASK, STRIPS_ALL = 255 };
enum { STRIPS_WHOLE = 1, STRIPS_SMALL = 2 };	/* asked for: both sides are drawn, so no sides; one run only, for parts that are drawn or not */
struct strips_run
{
	float centre[3], radius, axis[3], back, open;	/* a ball around it; the point axis * back behind the centre is behind all its triangles, open tells how much their directions differ. In the bone's space */
	unsigned short first; unsigned char count, bone;	/* triangles of the strip; STRIPS_ALL: not one bone, or not worth a look: always drawn */
};
struct strips_part
{
	unsigned short const *source; unsigned long key;	/* corners << 4 | what was asked for */
	struct strips_run *run; unsigned short runs, next;
	unsigned char state, useful, unused[2];			/* 0 waits, 1 ready, 2 not for us; useful: leaving out runs is expected to pay */
};
struct strips_wish { struct strips_part const *part; unsigned long const *mask; };	/* what port_draw_list draws in place of the strip it is given; no mask: all */
extern struct strips_wish strips_wish;
#ifdef STRIPS_RUN
#define strips_looked (*(unsigned long *)0x840fff20)
#else
extern unsigned long strips_looked;
#endif
struct strips_part const *strips_get(unsigned short const *source, long corners, char const *vertices, int asked);	/* NULL: not (yet) */
