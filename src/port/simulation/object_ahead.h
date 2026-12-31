/* fetching what the update of an object reads next, while something else is still being worked out: in a fight everything about an object has left the cache since the last step. Nothing here changes a result.
   (Included in objects.c. O_many_bodies: 2 the definition, its functions and the note of what lay still; 4 the bones to be written and the next unit, a line at a time; 16 fewer objects ahead) */
#include "port/simulation/trickle.h"
struct port_trickle port_trickle_bones = { (char const *)&port_trickle_bones, (char const *)&port_trickle_bones }, port_trickle_next = { (char const *)&port_trickle_next, (char const *)&port_trickle_next };
/* where the part of a unit starts that is fetched: of the five lines before 0x180 four are not read in most updates (counted in two fights with fifty characters) */
#define OBJECT_AHEAD_UNIT (0xe0 + (port_opt[O_many_bodies] & 4) * 40)
/* how many objects ahead are fetched: 4, or 2: what is fetched four characters ahead has left the cache again before it is its turn */
#define OBJECT_AHEAD_COUNT (4 - (port_opt[O_many_bodies] >> 3 & 2))
static void object_ahead_definition(struct object_datum const *o)
{
	char const *d = (char const *)object_definition_get(o->definition_index);

	PORT_FETCH(d + 0x44); PORT_FETCH(d + 0x7c); PORT_FETCH(d + 0x110); PORT_FETCH(d + 0x158);
}
/* at the start of an object's update */
static __attribute__((noinline)) void object_ahead_first(long object_index, struct object_datum const *o)
{
	int const slot = objects_still_slot[OBJECTS_AT(object_index)];

	if (!(port_opt[O_many_bodies] & 2)) return;
	object_ahead_definition(o);
	if (slot) { PORT_FETCH(&objects_still[slot]); PORT_FETCH(&objects_still[slot].place[8]); }
}
/* before its bones: the object has moved, its functions and the object it holds come next */
static __attribute__((noinline)) void object_ahead_bones(long object_index, struct object_datum const *o, struct object_definition const *d)
{
	int const how = port_opt[O_many_bodies]; int i;

	if (how & 2)
	{
		char const *f = (char const *)d->object.functions.address;

		for (i = 0; i < d->object.functions.count && i < 4; i++, f += sizeof(struct object_function_definition)) { PORT_FETCH(f + 8); PORT_FETCH(f + 0x38); PORT_FETCH(f + 0x144); }
		if (o->object.first_child_object_index != NONE) object_ahead_definition(object_get(o->object.first_child_object_index));
	}
	if (how & 4)
	{
		char const *bones = (char const *)o + o->object.node_matrices.offset, *end = bones + o->object.node_matrices.size;

		if (!TEST_FLAG(_object_mask_unit, o->object.type)) { for (i = 0; bones < end && i < 8; bones += 32, i++) PORT_FETCH(bones); return; }
		port_trickle_bones.at = bones; port_trickle_bones.end = end;
		for (i = OBJECTS_AT(object_index); (i = objects_first(objects_awake, i + 1)) >= 0 && i < object_header_data->count; )
		{
			struct object_header_datum const *h = (struct object_header_datum const *)object_header_data->data + i;

			if (!h->identifier || !TEST_FLAG(_object_mask_unit, h->type)) continue;
			port_trickle_next.at = (char const *)h->datum + OBJECT_AHEAD_UNIT; port_trickle_next.end = (char const *)h->datum + 0x460;
			break;
		}
	}
}
