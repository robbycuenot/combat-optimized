/* Parts of models as runs of their own strip: which stretches of the corner list can be left out because they are outside of the picture or face away. The order of the triangles and of their
   corners stays as it was. Shared by port/lists.c, which makes and draws them, and rasterizer_xbox_models.c, which finds out what can be seen. Only at 480 lines */
#pragma once
#ifdef BODY5_ON		/* the offline check: the frozen game has these switches at 0 */
#define BODY5_OPT(o) ((o) == O_body5_pieces ? (BODY5_ON) & 7 : (BODY5_ON) >> 3 & 1)
#else
#define BODY5_OPT(o) port_opt[o]
#endif
enum { BODY5_MASK = 8, BODY5_MOST = 32 * BODY5_MASK, BODY5_ALL = 255 };
enum { BODY5_WHOLE = 1, BODY5_SMALL = 2 };	/* asked for: both sides are drawn, so no sides; one run only, for parts that are drawn or not */
struct body5_run
{
	float centre[3], radius, axis[3], back, open;	/* a ball around it; the point axis * back behind the centre is behind all its triangles, open tells how much their directions differ. In the bone's space */
	unsigned short first; unsigned char count, bone;	/* triangles of the strip; BODY5_ALL: not one bone, or not worth a look: always drawn */
};
struct body5_part
{
	unsigned short const *source; unsigned long key;	/* corners << 4 | what was asked for */
	struct body5_run *run; unsigned short runs, next;
	unsigned char state, useful, unused[2];			/* 0 waits, 1 ready, 2 not for us; useful: leaving out runs is expected to pay */
};
struct body5_wish { struct body5_part const *part; unsigned long const *mask; };	/* what port_draw_list draws in place of the strip it is given; no mask: all */
extern struct body5_wish body5_wish;
#ifdef BODY5_RUN
#define body5_looked (*(unsigned long *)0x840fff20)
#else
extern unsigned long body5_looked;
#endif
struct body5_part const *body5_get(unsigned short const *source, long corners, char const *vertices, int asked);	/* NULL: not (yet) */
