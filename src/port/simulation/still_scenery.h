/* scenery is not even looked at any more (one or two lines of memory instead of eight): 280 pieces are most of the active objects of an open level. (Included in objects.c after port_resting_note)
   sure: found as it was after its last full update (port_resting_same), and since then nothing in objects.c has changed any of the values that are compared there. Every place that writes one of them clears the bit
   (still_touch); one bit too few set does no harm. The values other files write - damage.c: the decay timers and damage flags; scenery.c: the animation a script starts - are still read each step.
   sways: trees that move in the wind (an animation that always runs, nothing else): of their update only the bones are needed */
#ifndef STILL_HOOKS
#define STILL_HOOKS 0          /* 1: damage.c and scenery.c call still_object_changed where they write those values; then sure ones are not read at all */
#endif
static unsigned long still_sure[MAXIMUM_OBJECTS_PER_MAP / 32], still_sways[MAXIMUM_OBJECTS_PER_MAP / 32];
#define STILL_BIT(set, index) ((set)[(unsigned long)(index) >> 5] >> ((index) & 31) & 1)
static __inline void still_touch(long object_index) { unsigned long slot = (unsigned long)object_index & 0xffff, bit = ~(1ul << (slot & 31)); still_sure[slot >> 5] &= bit; still_sways[slot >> 5] &= bit; }
void still_object_changed(long object_index) { still_touch(object_index); }
static void still_touch_all(void) { memset(still_sure, 0, sizeof still_sure); memset(still_sways, 0, sizeof still_sways); }
enum { STILL_DAMAGE = FLAG(_object_die_act_of_god_bit) | FLAG(_object_die_act_of_god_silent_bit) | FLAG(_object_die_act_of_god_no_statistics_bit) | FLAG(_object_shield_charging_bit) };
static __inline int still_unhurt(struct object_datum const *o) { return !(~o->object.shield_damage_decay_timer | ~o->object.body_damage_decay_timer | (o->object.damage_flags & STILL_DAMAGE)); }
static __inline int still_still(struct object_datum const *o) { return still_unhurt(o) && o->object.animation.state.index == NONE; }
static __inline int still_swaying(struct object_datum const *o)
{
	return still_unhurt(o) && (o->object.flags & (FLAG(_object_garbage_bit) | FLAG(_object_has_attached_lights_bit) | FLAG(_object_animates_automatically_bit) | FLAG(_object_do_not_recompute_node_matrices_bit))) == FLAG(_object_animates_automatically_bit) && o->object.animation.state.index != NONE;
}
/* after a full update of a piece of scenery */
static void still_note(int i, struct object_header_datum const *header)
{
	struct object_datum const *o = header->datum; struct object_definition const *d;
	if (!STILL_ON(STILL_SWAY) || header->type != _object_type_scenery || !header->identifier || !o || o->object.type != header->type || !still_swaying(o) || o->object.animation.interpolation_frame_count || o->object.maximum_shield_vitality != 0.f ||
		o->object.first_child_object_index != NONE || o->object.parent_object_index != NONE) return;
	d = object_definition_get(o->definition_index);
	if (d->object.functions.count || d->object.function_modes[0] || d->object.function_modes[1] || d->object.function_modes[2] || d->object.function_modes[3] || TEST_FLAG(d->object.runtime_flags, _object_runtime_scaled_change_colors_bit)) return;
	still_sways[i >> 5] |= 1ul << (i & 31);
}
/* a test build (-DTAGS4_TEST) stops when a piece of scenery that is passed over is not what it was */
#if STILL_TEST == 2        /* with the hooks: nothing may have changed without a call */
#define STILL_CHECK if (!port_resting_same(&port_resting[port_resting_slot[i] - 1], object_header->identifier, object_header->datum)) __builtin_trap();
#elif STILL_TEST
#define STILL_CHECK if (port_resting_same(&port_resting[port_resting_slot[i] - 1], object_header->identifier, object_header->datum) != still_still(object_header->datum) || (object_header->type != _object_type_scenery && object_header->type != _object_type_sound_scenery)) __builtin_trap();
#else
#define STILL_CHECK
#endif
