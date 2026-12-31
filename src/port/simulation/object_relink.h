/* object_translate for characters and projectiles: they are taken off the map and put back on it in every step, and nearly always reach the same clusters as before. Then their entries in the clusters' lists are renewed
   in place (moving_relink.h), and the flags that would be cleared and set again are left alone: the same result in every word. In all other cases the original does it. (Included in objects.c; O_many_bodies: 32) */
extern int cluster_partition_move(struct cluster_partition *partition, long datum_index, long *first, real_point3d const *position, real radius, short cluster_index);
__attribute__((noinline)) void port_object_translate(long object_index, real_point3d const *new_position, struct location const *new_location)
{
	struct object_header_datum *header = object_header_get(object_index); struct object_datum *object = header->datum; struct location at;

	if (!(port_opt[O_many_bodies] & 32) || object->object.parent_object_index != NONE || object->object.type >= _object_type_scenery || !TEST_FLAG(header->flags, _object_header_connected_to_map_bit)) goto original;
	if (new_location) at = *new_location;
	else
	{
		scenario_location_from_point(&at, &object->object.bounding_sphere_center);
		if (at.cluster_index == NONE) scenario_location_from_point(&at, new_position);
	}
	if (at.cluster_index == NONE) goto original;
	if (TEST_FLAG(header->flags, _object_header_automatically_deactivate_bit) && (!TEST_FLAG(header->flags, _object_header_active_bit) || TEST_FLAG(object->object.flags, _object_cannot_be_activated_bit) ||
		!BIT_VECTOR_TEST_FLAG(players_get_combined_pvs(), at.cluster_index))) goto original;		/* it would fall asleep or be deleted */
	still_touch(object_index);
	object->object.position = *new_position; object->object.location = at; header->cluster_index = at.cluster_index;
	SET_FLAG(object->object.flags, _object_outside_of_map_bit, FALSE); SET_FLAG(header->flags, _object_header_child_bit, FALSE);
	objects_flags(object_index, header);
	cluster_partition_move(TEST_FLAG(object->object.flags, _object_has_collision_model_bit) ? &collideable_object_cluster_partition : &noncollideable_object_cluster_partition,
		object_index, &object->object.first_cluster_reference_index, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, at.cluster_index);
	return;
original:
	object_translate(object_index, new_position, new_location);
}
