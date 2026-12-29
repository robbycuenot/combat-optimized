/* The order in which transparent things are drawn, without the library's quicksort and its thousands of calls to compare two of them. The steps are exactly those of that quicksort
   (port/system/fast_libc.c), so that equal ones come out in the same order as well; but compared are whole numbers that lie beside each other. Only where two are equal the old comparison
   is asked. Water and what is held in the hand get the lowest and the highest number. Included by rasterizer_transparent_geometry.c. */
#ifdef GROUP_ORDER_FORCE		/* for checks whose option list is older */
#define GROUP_ORDER_ON GROUP_ORDER_FORCE
#else
#define GROUP_ORDER_ON (port_opt[O_group_order] != 0)
#endif

struct group_place { unsigned long key; short index, unused; };

static __attribute__((noinline)) int group_order_equal(struct group_place const *a, struct group_place const *b) { return port_sort_compare(&a->index, &b->index); }
#define GROUP_AFTER(a, b) ((a)->key > (b)->key || (a)->key == (b)->key && group_order_equal(a, b) > 0)
#define GROUP_BEFORE(a, b) ((a)->key < (b)->key || (a)->key == (b)->key && group_order_equal(a, b) < 0)
static __inline __attribute__((always_inline)) void group_order_swap(struct group_place *a, struct group_place *b) { struct group_place t = *a; *a = *b; *b = t; }

/* FALSE: nothing done. More than two waters: each comes before the other for the old comparison, and the old quicksort may then look behind the end */
static __attribute__((noinline)) boolean group_order(short *sorted, long count)
{
	struct group_place places[RASTERIZER_MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS], *b = places, *limit = places + count, *stack[64], **sp = stack, *i, *j;
	long n, waters = 0;

	if (count < 2 || count > RASTERIZER_MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS) return FALSE;

	for (n = 0; n < count; n++)
	{
		union { real r; unsigned long n; } z; long const kind = port_sort_keys[n].kind; unsigned long k;

		z.r = port_sort_keys[n].z_sort; k = z.n;
		if ((k & LONG_MAX) >= 0x7f800000) return FALSE;		/* no number */
		if (k == 0x80000000) k = 0;		/* -0 is 0 */
		k = (long)k < 0 ? ~k : k | 0x80000000;		/* in the same order as whole numbers */
		if (kind)
		{
			if (kind & (PORT_WATER_DECAL | PORT_WATER)) waters++;
			k = kind & (PORT_CORTANA | PORT_FIRST_PERSON) && !(kind & (PORT_WATER_DECAL | PORT_WATER)) || kind & PORT_CORTANA ? 0xffffffff : 0;
		}
		places[n].key = k; places[n].index = (short)n;
	}
	if (waters > 2) return FALSE;

	for (;;)
	{
		if (limit - b > 7)
		{
			i = b + 1; j = limit - 1;
			group_order_swap(b + (limit - b) / 2, b);
			if (GROUP_AFTER(i, j)) group_order_swap(i, j);
			if (GROUP_AFTER(b, j)) group_order_swap(b, j);
			if (GROUP_AFTER(i, b)) group_order_swap(i, b);
			for (;;)
			{
				do i++; while (GROUP_BEFORE(i, b));
				do j--; while (GROUP_AFTER(j, b));
				if (i > j) break;
				group_order_swap(i, j);
			}
			group_order_swap(b, j);
			if (j - b > limit - i) { *sp++ = b; *sp++ = j; b = i; }
			else { *sp++ = i; *sp++ = limit; limit = j; }
		}
		else
		{
			for (i = b + 1; i < limit; i++)
			{
				struct group_place const t = *i;

				for (j = i; j > b && GROUP_AFTER(j - 1, &t); j--) *j = j[-1];
				*j = t;
			}
			if (sp == stack) break;
			limit = *--sp; b = *--sp;
		}
	}
	for (n = 0; n < count; n++) sorted[n] = places[n].index;

	return TRUE;
}
