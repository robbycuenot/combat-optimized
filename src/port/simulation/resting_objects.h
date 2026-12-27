/* things that lie still (weapons and equipment on the ground): their bones, placed again from the same position and directions, come out the same. Remembered: from what they were placed last. (Included in objects.c)
   Only for objects without animations, parent or scale; a new object always places its bones (objects_still_forget) */
enum { OBJECTS_STILL = 127 };
static struct objects_still { long identifier; unsigned long place[9]; } objects_still[OBJECTS_STILL + 1]; static byte objects_still_slot[MAXIMUM_OBJECTS_PER_MAP]; static int objects_still_count; static long objects_still_reset;
static void objects_still_clear(void) { memset(objects_still_slot, 0, sizeof objects_still_slot); objects_still_count = 0; objects_still_reset = game_time_get(); }
static __inline void objects_still_forget(long object_index) { objects_still[objects_still_slot[OBJECTS_AT(object_index)]].identifier = 0; }
/* 1: nothing to do */
static __inline int objects_still_same(long object_index, struct object_datum const *o, struct object_definition const *d)
{
	int i = OBJECTS_AT(object_index), slot = objects_still_slot[i], k; long identifier = ((struct object_header_datum const *)object_header_data->data)[i].identifier; struct objects_still *r; unsigned long const *w, *v;
	if (o->object.parent_object_index != NONE || d->object.animation_graph.index != NONE || d->object.model.index == NONE || o->object.animation.animation_graph_index != NONE ||
		*(unsigned long const *)&o->object.scale | (unsigned short)o->object.animation.interpolation_frame_count | (o->object.flags & FLAG(_object_mirrored_bit))) { if (slot) objects_still[slot].identifier = 0; return 0; }
	w = (unsigned long const *)&o->object.position; v = (unsigned long const *)&o->object.forward;
	if (!slot)
	{
		if (objects_still_count == OBJECTS_STILL) { if (game_time_get() - objects_still_reset < 300) return 0; objects_still_clear(); }
		slot = objects_still_slot[i] = ++objects_still_count; r = &objects_still[slot];
	}
	else
	{
		r = &objects_still[slot];
		if (!((r->identifier ^ identifier) | (r->place[0] ^ w[0]) | (r->place[1] ^ w[1]) | (r->place[2] ^ w[2]) | (r->place[3] ^ v[0]) | (r->place[4] ^ v[1]) | (r->place[5] ^ v[2]) | (r->place[6] ^ v[3]) | (r->place[7] ^ v[4]) | (r->place[8] ^ v[5]))) return 1;
	}
	r->identifier = identifier; for (k = 0; k < 3; k++) r->place[k] = w[k]; for (k = 0; k < 6; k++) r->place[3 + k] = v[k];
	return 0;
}
