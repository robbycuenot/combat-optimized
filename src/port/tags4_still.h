/* scenery is not even looked at any more (one or two lines of memory instead of eight): 280 pieces are most of the active objects of an open level. (Included in objects.c after port_resting_note)
   sure: found as it was after its last full update (port_resting_same), and since then nothing in objects.c has changed any of the values that are compared there. Every place that writes one of them clears the bit
   (tags4_touch); one bit too few set does no harm. The values other files write - damage.c: the decay timers and damage flags; scenery.c: the animation a script starts - are still read each step.
   sways: trees that move in the wind (an animation that always runs, nothing else): of their update only the bones are needed */
#ifndef TAGS4_HOOKS
#define TAGS4_HOOKS 0          /* 1: damage.c and scenery.c call tags4_object_changed where they write those values (agents/tags4.hooks.patch); then sure ones are not read at all */
#endif
static unsigned long tags4_sure[MAXIMUM_OBJECTS_PER_MAP / 32], tags4_sways[MAXIMUM_OBJECTS_PER_MAP / 32];
#define TAGS4_BIT(set, index) ((set)[(unsigned long)(index) >> 5] >> ((index) & 31) & 1)
static __inline void tags4_touch(long object_index) { unsigned long slot = (unsigned long)object_index & 0xffff, bit = ~(1ul << (slot & 31)); tags4_sure[slot >> 5] &= bit; tags4_sways[slot >> 5] &= bit; }
void tags4_object_changed(long object_index) { tags4_touch(object_index); }
static void tags4_touch_all(void) { memset(tags4_sure, 0, sizeof tags4_sure); memset(tags4_sways, 0, sizeof tags4_sways); }
enum { TAGS4_DAMAGE = FLAG(_object_die_act_of_god_bit) | FLAG(_object_die_act_of_god_silent_bit) | FLAG(_object_die_act_of_god_no_statistics_bit) | FLAG(_object_shield_charging_bit) };
static __inline int tags4_unhurt(struct object_datum const *o) { return !(~o->object.shield_damage_decay_timer | ~o->object.body_damage_decay_timer | (o->object.damage_flags & TAGS4_DAMAGE)); }
static __inline int tags4_still(struct object_datum const *o) { return tags4_unhurt(o) && o->object.animation.state.index == NONE; }
static __inline int tags4_swaying(struct object_datum const *o)
{
	return tags4_unhurt(o) && (o->object.flags & (FLAG(_object_garbage_bit) | FLAG(_object_has_attached_lights_bit) | FLAG(_object_animates_automatically_bit) | FLAG(_object_do_not_recompute_node_matrices_bit))) == FLAG(_object_animates_automatically_bit) && o->object.animation.state.index != NONE;
}
/* after a full update of a piece of scenery */
static void tags4_note(int i, struct object_header_datum const *header)
{
	struct object_datum const *o = header->datum; struct object_definition const *d;
	if (!TAGS4_ON(TAGS4_SWAY) || header->type != _object_type_scenery || !header->identifier || !o || o->object.type != header->type || !tags4_swaying(o) || o->object.animation.interpolation_frame_count || o->object.maximum_shield_vitality != 0.f ||
		o->object.first_child_object_index != NONE || o->object.parent_object_index != NONE) return;
	d = object_definition_get(o->definition_index);
	if (d->object.functions.count || d->object.function_modes[0] || d->object.function_modes[1] || d->object.function_modes[2] || d->object.function_modes[3] || TEST_FLAG(d->object.runtime_flags, _object_runtime_scaled_change_colors_bit)) return;
	tags4_sways[i >> 5] |= 1ul << (i & 31);
}
/* a test build (-DTAGS4_TEST) stops when a piece of scenery that is passed over is not what it was */
#if TAGS4_TEST == 2        /* with the hooks: nothing may have changed without a call */
#define TAGS4_CHECK if (!port_resting_same(&port_resting[port_resting_slot[i] - 1], object_header->identifier, object_header->datum)) __builtin_trap();
#elif TAGS4_TEST
#define TAGS4_CHECK if (port_resting_same(&port_resting[port_resting_slot[i] - 1], object_header->identifier, object_header->datum) != tags4_still(object_header->datum) || (object_header->type != _object_type_scenery && object_header->type != _object_type_sound_scenery)) __builtin_trap();
#else
#define TAGS4_CHECK
#endif
