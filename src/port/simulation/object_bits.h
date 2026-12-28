/* which object headers a step has to look at, one bit each: 1000 headers are 12 KB, and a third of them matter. (Included in objects.c)
   active, posed: as the flags in the header (active; active or child). marked: just created, attached or being deleted.
   awake: the active ones without the scenery that is passed over (still_scenery.h, where the bits themselves are).
   A bit too many does no harm (whoever uses them looks at the header as well); every place in objects.c that sets one of these flags sets the bit */
static long objects_time = -5, objects_objects, objects_loaded; static int objects_checked; extern long port_state_loaded;      /* data.c */
#define OBJECTS_AT(index) ((unsigned long)(index) & 0xffff)
#define OBJECTS_SET(set, index) (objects_bits.set[OBJECTS_AT(index) >> 5] |= 1ul << (OBJECTS_AT(index) & 31))
#define OBJECTS_CLEAR(set, index) (objects_bits.set[OBJECTS_AT(index) >> 5] &= ~(1ul << (OBJECTS_AT(index) & 31)))
#define OBJECTS_MARKS (FLAG(_object_header_do_not_update_bit) | FLAG(_object_header_being_created_bit) | FLAG(_object_header_being_deleted_bit))
/* the first at or after this one, -1: none. Reads the bits as they are now: what an update changes further on counts at once, as with the headers */
static __inline int objects_first(unsigned long const *set, int from)
{
	int w = from >> 5; unsigned long b;
	if (w >= OBJECTS_WORDS) return -1;
	for (b = set[w] & ~0ul << (from & 31); !b; b = set[w]) if (++w == OBJECTS_WORDS) return -1;
	return w * 32 + __builtin_ctzl(b);
}
/* changes with every object made or deleted */
static __inline long objects_signature(void) { return (long)((unsigned long)(unsigned short)object_header_data->next_identifier << 16 | (unsigned short)object_header_data->actual_count); }
static void objects_flags(long index, struct object_header_datum const *h)          /* after a change of the header's flags */
{
	if (h->flags & FLAG(_object_header_active_bit)) OBJECTS_SET(active, index); else OBJECTS_CLEAR(active, index);
	objects_awake[OBJECTS_AT(index) >> 5] &= ~(1ul << (OBJECTS_AT(index) & 31)); objects_awake[OBJECTS_AT(index) >> 5] |= objects_bits.active[OBJECTS_AT(index) >> 5] & 1ul << (OBJECTS_AT(index) & 31);
	if (h->flags & (FLAG(_object_header_active_bit) | FLAG(_object_header_child_bit))) OBJECTS_SET(posed, index); else OBJECTS_CLEAR(posed, index);
	if (h->flags & OBJECTS_MARKS) OBJECTS_SET(marked, index); else OBJECTS_CLEAR(marked, index);
}
static void objects_still_clear(void);
/* at the start of a step. Another level or a loaded game shows in the time, which otherwise goes up by one, or in the number of objects made and deleted behind our back */
static void objects_step(int again)
{
	long now = game_time_get(); int known = objects_objects == objects_signature() && objects_loaded == port_state_loaded;
	if (!(known && (again && objects_checked ? now == objects_time : now == objects_time + 1)))
	{
		struct object_header_datum const *h = (struct object_header_datum const *)object_header_data->data; int i;
		memset(&objects_bits, 0, sizeof objects_bits); memset(objects_awake, 0, sizeof objects_awake); objects_still_clear();
		for (i = 0; i < object_header_data->count; i++, h++) if (h->identifier) objects_flags(i, h);
		objects_objects = objects_signature(); objects_loaded = port_state_loaded;
	}
	objects_time = now; objects_checked = !again;
}
