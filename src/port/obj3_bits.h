/* which object headers a step has to look at, one bit each: 1000 headers are 12 KB, and a third of them matter. (Included in objects.c)
   active, posed: as the flags in the header (active; active or child). marked: just created, attached or being deleted.
   A bit too many does no harm (whoever uses them looks at the header as well); every place in objects.c that sets one of these flags sets the bit */
enum { OBJ3_WORDS = (MAXIMUM_OBJECTS_PER_MAP + 31) / 32 };
static struct { unsigned long active[OBJ3_WORDS], posed[OBJ3_WORDS], marked[OBJ3_WORDS]; } obj3_bits;
static long obj3_time = -5, obj3_objects, obj3_loaded; static int obj3_checked; extern long port_state_loaded;      /* data.c */
#define OBJ3_AT(index) ((unsigned long)(index) & 0xffff)
#define OBJ3_SET(set, index) (obj3_bits.set[OBJ3_AT(index) >> 5] |= 1ul << (OBJ3_AT(index) & 31))
#define OBJ3_CLEAR(set, index) (obj3_bits.set[OBJ3_AT(index) >> 5] &= ~(1ul << (OBJ3_AT(index) & 31)))
#define OBJ3_MARKS (FLAG(_object_header_do_not_update_bit) | FLAG(_object_header_being_created_bit) | FLAG(_object_header_being_deleted_bit))
/* the first at or after this one, -1: none. Reads the bits as they are now: what an update changes further on counts at once, as with the headers */
static __inline int obj3_first(unsigned long const *set, int from)
{
	int w = from >> 5; unsigned long b;
	if (w >= OBJ3_WORDS) return -1;
	for (b = set[w] & ~0ul << (from & 31); !b; b = set[w]) if (++w == OBJ3_WORDS) return -1;
	return w * 32 + __builtin_ctzl(b);
}
/* changes with every object made or deleted */
static __inline long obj3_signature(void) { return (long)((unsigned long)(unsigned short)object_header_data->next_identifier << 16 | (unsigned short)object_header_data->actual_count); }
static void obj3_flags(long index, struct object_header_datum const *h)          /* after a change of the header's flags */
{
	if (h->flags & FLAG(_object_header_active_bit)) OBJ3_SET(active, index); else OBJ3_CLEAR(active, index);
	if (h->flags & (FLAG(_object_header_active_bit) | FLAG(_object_header_child_bit))) OBJ3_SET(posed, index); else OBJ3_CLEAR(posed, index);
	if (h->flags & OBJ3_MARKS) OBJ3_SET(marked, index); else OBJ3_CLEAR(marked, index);
}
static void obj3_still_clear(void);
/* at the start of a step. Another level or a loaded game shows in the time, which otherwise goes up by one, or in the number of objects made and deleted behind our back */
static void obj3_step(int again)
{
	long now = game_time_get(); int known = obj3_objects == obj3_signature() && obj3_loaded == port_state_loaded;
	if (!(known && (again && obj3_checked ? now == obj3_time : now == obj3_time + 1)))
	{
		struct object_header_datum const *h = (struct object_header_datum const *)object_header_data->data; int i;
		memset(&obj3_bits, 0, sizeof obj3_bits); obj3_still_clear();
		for (i = 0; i < object_header_data->count; i++, h++) if (h->identifier) obj3_flags(i, h);
		obj3_objects = obj3_signature(); obj3_loaded = port_state_loaded;
	}
	obj3_time = now; obj3_checked = !again;
}
