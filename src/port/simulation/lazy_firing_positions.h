/* where should a soldier go to fight? actor_select_firing_position works out the way to every place of the encounter, 10 to 60 of them, and to know that some cannot be reached it has to walk over all ground within 15
   units: 400 surfaces, half of a millisecond. But the length of the way is only one part of a place's worth, the shorter the better, and a way is never shorter than the straight line. So each place gets the worth it
   would have by the straight line, and the best one by that is looked at first: only then the way to it is searched, and only as far as that place could still be the best one. What is worth less by the straight line
   than the best one is worth by its way never needs a way.
   The same places are looked at in the same order as before, with the same numbers, until the same place is chosen. Where two places are worth exactly the same the order of the old sorting decides, and where none can be
   reached a random one is taken: then this gives up (FALSE), and everything is done as before.
   Only for the kinds of search in which a longer way is never better, without a direction of the way being asked for and without something that is to be avoided on the way. Included by actor_firing_position.c */
boolean port_path_reach(struct path_state *state, real_point3d const *end_point, long surface_index, real limit, real *at_least);		/* path.c */
enum { _lazy_open, _lazy_known, _lazy_done };
static boolean lazy_firing_position_try(
	long actor_index,
	struct firing_position_evaluation_context *context,
	short count,
	struct firing_position *positions,
	struct path_state *paths,
	short *best_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	real const range = context->maximum_search_range, bound_range = context->maximum_allowable_range;
	byte state[MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER];
	real best = 0.f, best_before = 0.f, weight = 8.f, bound;
	short best_index = NONE, i, later;
	boolean any = FALSE, bounded, rejected;

	if (context->find_path_direction_from_actor || context->flying || context->directional_driving || paths->input.attractor_valid ||
		!TEST_FLAG(FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover) | FLAG(_firing_point_evaluation_mode_avoid), context->evaluation_mode))
	{
		return FALSE;
	}
	if (context->has_target)
	{
		real const reach = actor_combat_get_firing_variant_definition(actor_index)->ranged_combat.maximum_firing_range;

		weight = context->target_current_distance > reach ? 0.f : (1.f - context->target_current_distance / reach) * 8.f;		/* pre_evaluator_combatmove; here only to choose how far to search */
	}
	for (i = 0; i < count; i++)
	{
		struct firing_position *p = &positions[i];
		real_vector3d from_actor;

		if (context->has_target) p->linear_distance_squared_to_target = distance_squared3d(&context->target_point, &p->definition->position);
		vector_from_points3d(&actor->input.position.body_position, &p->definition->position, &from_actor);
		p->valid = magnitude_squared3d(&from_actor) < range * range;
		p->path_distance_from_actor = distance3d(&paths->input.start_point, &p->definition->position) * .999f;		/* never more than the way, however that is rounded */
		if (!(p->path_distance_from_actor < range)) p->valid = FALSE;
	}
	/* firing_position_pre_evaluate, in two parts: the way only counts in the second */
	pre_evaluator_global(actor_index, context, count, positions);
	if (context->evaluation_mode == _firing_point_evaluation_mode_fight || context->evaluation_mode == _firing_point_evaluation_mode_uncover) pre_evaluator_attack(actor_index, context, count, positions);
	for (i = 0; i < count; i++) { positions[i].pre_evaluation = positions[i].evaluation; state[i] = positions[i].valid ? _lazy_open : _lazy_done; }
	pre_evaluator_combatmove(actor_index, context, count, positions);
	bounded = context->post_evaluation_bounded = firing_positions_get_post_evaluation_bound(actor_index, context);
	bound = context->post_evaluation_bound;

	for (rejected = FALSE; rejected <= TRUE; rejected++)		/* those that are rejected come after all others */
	{
		boolean only_any = FALSE;		/* the rest is not worth looking at; but is there any that can be reached? If so, the rejected ones are not looked at either */

		for (;;)
		{
			short top = NONE;
			real second = -1.f;
			struct firing_position *p;

			for (i = 0; i < count; i++)
			{
				real const value = positions[i].evaluation;

				if (state[i] == _lazy_done || positions[i].rejected != rejected) continue;
				if (top == NONE || value > positions[top].evaluation) { if (top != NONE) second = positions[top].evaluation; top = i; }
				else if (value > second) second = value;
			}
			if (top == NONE) break;
			p = &positions[top];
			if (!only_any && bounded && p->evaluation + bound <= best)
			{
				if (p->evaluation == best_before) return FALSE;		/* might have come before the best one */
				if (rejected) goto done;
				for (later = 0; later < count && !(state[later] != _lazy_done && positions[later].rejected); later++) ;
				if (later == count) goto done;
				only_any = TRUE;
			}
			if (state[top] == _lazy_open)
			{
				real limit = range, distance;

				if (!only_any && weight > 0.f)
				{	/* as far as it stays ahead of the second one */
					real const stay = p->path_distance_from_actor + (p->evaluation - second) / weight * bound_range + .25f;

					if (stay < limit) limit = stay;
				}
				if (!port_path_reach(paths, &p->definition->position, p->definition->surface_index, limit, &distance))
				{	/* the way is at least that long */
					if (distance >= range) { state[top] = _lazy_done; continue; }
					p->path_distance_from_actor = distance;
				}
				else
				{
					path_state_estimated_distance(paths, &p->definition->position, p->definition->surface_index, &p->path_distance_from_actor, &p->path_closest_approach_to_target, NULL);
					if (!(p->path_distance_from_actor < range)) { state[top] = _lazy_done; continue; }
					state[top] = _lazy_known; any = TRUE;
				}
				if (only_any && any) goto done;
				p->evaluation = p->pre_evaluation; pre_evaluator_combatmove(actor_index, context, 1, p);
				continue;
			}
			if (only_any) goto done;		/* (known: it can be reached) */
			/* its turn: as in actor_select_firing_position */
			state[top] = _lazy_done;
			{
				real const before = p->evaluation;

				if (context->has_target) firing_position_compute_line_of_sight(actor_index, context, p);
				p->pre_evaluation = before;
				if (firing_position_post_evaluate(actor_index, context, p))
				{
					if (p->evaluation > best) { best = p->evaluation; best_index = top; best_before = before; }
					else if (best_index != NONE && p->evaluation == best && before == best_before) return FALSE;
				}
				/* (what the look decided does not change whose turn it is: done is done) */
			}
		}
	}
done:
	if (!any && context->allow_outside_range) return FALSE;
	*best_reference = best_index;
	return TRUE;
}
static __attribute__((noinline)) boolean lazy_firing_position(long actor_index, struct firing_position_evaluation_context *context, short count, struct firing_position *positions, struct path_state *paths, short *best_reference)
{
	short i;

	if (context->flying) return FALSE;		/* (no paths then) */
	if (lazy_firing_position_try(actor_index, context, count, positions, paths, best_reference)) return TRUE;
	for (i = 0; i < count; i++)
	{	/* as actor_select_firing_position made them */
		struct firing_position *p = &positions[i];

		p->line_of_sight = _ai_line_of_sight_clear; p->path_distance_from_actor = p->path_closest_approach_to_target = REAL_MAX; p->linear_distance_squared_to_target = p->pre_evaluation = p->evaluation = 0.f;
		p->valid = TRUE; p->rejected = FALSE;
	}
	return FALSE;
}
/* is there a place of these groups within 4 units of way? actor_select_firing_position asks that about each place itself when it looks for a lost enemy: mostly it is one of them itself, and else the search only has to
   go as far as it can still find one. For those on foot; test_point is on the ground test_surface_index */
static __attribute__((noinline)) boolean lazy_nearby_firing_positions(real_point3d const *test_point, long test_surface_index, unsigned long groups, struct encounter_definition const *encounter_definition, real pathfinding_radius)
{
	struct firing_position_definition const *positions = (struct firing_position_definition const *)encounter_definition->firing_positions.address;
	long const count = encounter_definition->firing_positions.count;
	struct path_input input;
	struct path_state paths;
	long i;

	if (test_point->z > -1000.f)
	{
		for (i = 0; i < count; i++)
		{
			if (positions[i].surface_index == test_surface_index && TEST_FLAG(groups, positions[i].group_index) &&
				positions[i].position.x == test_point->x && positions[i].position.y == test_point->y && positions[i].position.z == test_point->z) return TRUE;
		}
	}
	path_input_new(&input, pathfinding_radius, TRUE, NONE);
	path_input_set_start(&input, test_point, test_surface_index);
	path_input_set_search_bounds(&input, 4.0f);
	path_state_new(&input, &paths, NULL);
	path_state_find(&paths);
	for (i = 0; i < count; i++)
	{
		real distance;

		if (!TEST_FLAG(groups, positions[i].group_index) || !(distance_squared3d(test_point, &positions[i].position) < 16.0f) ||
			!port_path_reach(&paths, &positions[i].position, positions[i].surface_index, 4.0f, &distance)) continue;
		path_state_estimated_distance(&paths, &positions[i].position, positions[i].surface_index, &distance, NULL, NULL);
		if (distance < 4.0f) return TRUE;
	}
	return FALSE;
}
