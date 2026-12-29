/* particle_update.h, second half: the functions (after particles.c's own helpers) */
#ifdef PARTICLE_STEP_CHECK		/* every step that skips the test is tested after all: stops the machine if the answer is another */
#include "collisions.h"
#endif
struct particle_step_kind
{
	__m128 gravity[2];									/* by under water or not, as mass and friction */
	real mass[2], friction[2], initial, change;
	struct particle_definition const *definition;
	long index;
	unsigned long flags, dies[2];
	byte wind_flags, simple, solid, media;
};
extern int port_tree_there(void);
struct particle_step_wind { __m128 base, shift, scale, damping; long weather, blowing; };

/* kept from picture to picture: tags do not change while a level is played. All forgotten with a new level, and when one of the numbers is another */
enum { PARTICLE_STEP_KINDS = 64 };		/* the old way uses the first 16: two kinds in the same place put each other out, over and over */
static struct particle_step_kind particle_kinds[PARTICLE_STEP_KINDS];
static real particle_step_known[4];

static __attribute__((noinline)) struct particle_step_kind *particle_step_kind_get(struct particle_step_kind *k, long index, real dt)
{
	struct particle_definition const *definition;

	if (POINT_STARTS(4) && k->index != NONE)
	{	/* taken: a second place */
		k = &particle_kinds[(k - particle_kinds) ^ 1];
		if (k->index == index) return k;
	}

	definition = particle_definition_get(index);
	k->index = index;
	k->definition = definition;
	k->flags = definition->flags;
	k->simple = FALSE;
	k->initial = definition->initial_radius_modifier;
	k->change = definition->final_radius_modifier - definition->initial_radius_modifier;
	k->dies[0] = TEST_FLAG(definition->flags, _particle_dies_on_contact_with_air_bit);
	k->dies[1] = TEST_FLAG(definition->flags, _particle_dies_on_contact_with_water_bit);

	if (definition->physics.index != NONE && dt > 0.f)
	{
		struct point_physics_definition const *physics = point_physics_definition_get(definition->physics.index);
		real buoyancy[2] = { physics->runtime_air_buoyancy_scale, physics->runtime_water_buoyancy_scale };
		short i;

		k->simple = TRUE;
		k->media = TEST_FLAG(physics->flags, _point_physics_water_collisions_bit) != 0;
		k->solid = TEST_FLAG(physics->flags, _point_physics_structure_collisions_bit) != 0 || k->media;		/* with water alone the old test still ends at the level's surfaces, and answers with the leaf there */
		k->wind_flags = (TEST_FLAG(physics->flags, _point_physics_simple_wind_bit) ? FLAG(_scenario_current_simple_bit) : 0) | (TEST_FLAG(physics->flags, _point_physics_damped_wind_bit) ? FLAG(_scenario_current_damped_bit) : 0);
		/* as point_physics_initialize_for_new_map */
		k->mass[0] = physics->runtime_mass_over_radius_cubed + global_air_density * ((4.f/3.f*_pi)*(METERS_PER_UNIT*METERS_PER_UNIT*METERS_PER_UNIT)*1000.f);
		k->mass[1] = physics->runtime_mass_over_radius_cubed + global_water_density * ((4.f/3.f*_pi)*(METERS_PER_UNIT*METERS_PER_UNIT*METERS_PER_UNIT)*1000.f);
		k->friction[0] = physics->air_friction;
		k->friction[1] = physics->water_friction;

		for (i = 0; i < 2; i++)
		{
			if (TEST_FLAG(physics->flags, _point_physics_no_gravity_bit)) buoyancy[i] = 0.f;
			k->gravity[i] = _mm_setr_ps(-0.f, -0.f, ((global_gravity * TICKS_PER_SECOND) * TICKS_PER_SECOND) * buoyancy[i] * dt, -0.f);		/* adding -0 changes nothing, not even a 0 */
		}
	}

	return k;
}

static __inline __attribute__((always_inline)) real particle_step_sum(__m128 a)	/* (x + y) + z */
{
	return _mm_cvtss_f32(_mm_add_ss(_mm_add_ss(a, _mm_shuffle_ps(a, a, 0x55)), _mm_movehl_ps(a, a)));
}
/* x, y, z and whatever follows */
#define particle_step_load(v) _mm_loadu_ps(v)
static __inline __attribute__((always_inline)) void particle_step_store(real *v, __m128 a) { _mm_storel_pi((__m64 *)v, a); _mm_store_ss(v + 2, _mm_movehl_ps(a, a)); }

/* is this point in the leaf of n for certain? margin: so far from the noted planes at least */
static __inline __attribute__((always_inline)) boolean particle_step_inside(struct particle_step_near const *n, real_plane3d const *planes, __m128 p, real margin)
{
	__m128 d = _mm_sub_ps(p, _mm_load_ps(&n->x));
	real moved = particle_step_sum(_mm_mul_ps(d, d));
	int i;

	if (moved < n->near2) return TRUE;
	if (!(moved < n->last2)) return FALSE;

	for (i = 0; i < PARTICLE_STEP_PLANES; i++)
	{
		real_plane3d const *plane = &planes[n->plane[i] & SHORT_MAX];
		real distance = particle_step_sum(_mm_mul_ps(_mm_loadu_ps(&plane->n.i), p)) - plane->d;

		if ((distance >= 0.f) != n->plane[i] >> 15 || !(__builtin_fabsf(distance) >= margin)) return FALSE;
	}

	return TRUE;
}

/* the walk down the tree (as in port_particle_locate): the leaf, or NONE; notes the nearest planes */
static __attribute__((noinline)) long particle_step_walk(struct particle_step_near *n, struct bsp3d const *bsp, real_point3d const *point)
{
	struct bsp3d_node const *nodes = (struct bsp3d_node const *)bsp->nodes.address;
	real_plane3d const *planes = (real_plane3d const *)bsp->planes.address;
	real const x = point->x, y = point->y, z = point->z;
	real sizes[PARTICLE_STEP_PLANES + 1], last = 60.f;
	long noted[PARTICLE_STEP_PLANES + 1], node_index = 0;
	int i;

#if PARTICLE_STEP_PLANES == 2
	if (POINT_STARTS(1) && port_tree_there())
	{
		node_index = port_tree_point_near(point, sizes, noted);
		n->near2 = n->last2 = 0.f;

		if (node_index < UNSIGNED_SHORT_MAX)		/* NONE too */
		{
			real nearest = (sizes[0] - 1.f / 256.f) * 0.98f;		/* as below */

			last = (sizes[2] - 1.f / 256.f) * 0.98f;
			n->x = x; n->y = y; n->z = z;
			n->leaf = (word)node_index;
			if (nearest > 0.f) n->near2 = nearest * nearest;
			if (noted[0] >= 0) { n->plane[0] = (word)noted[0]; n->plane[1] = (word)noted[1]; if (last > 0.f) n->last2 = last * last; }
		}

		return node_index;
	}
#endif
	for (i = 0; i <= PARTICLE_STEP_PLANES; i++) { sizes[i] = 60.f; noted[i] = LONG_MAX; }

	do
	{
		struct bsp3d_node const *node = COL_NODE_AT(nodes, node_index);
		long plane = COL_NODE_PLANE(node);
		real distance = planes[plane].n.i * x + planes[plane].n.j * y + planes[plane].n.k * z - planes[plane].d;
		real size = __builtin_fabsf(distance);
		long front = distance >= 0.f;

		node_index = COL_NODE_CHILD(node, front);

		if (size < last)
		{
			plane = plane > SHORT_MAX ? LONG_MAX : plane | front << 15;
			for (i = PARTICLE_STEP_PLANES; i > 0 && size < sizes[i - 1]; i--) { sizes[i] = sizes[i - 1]; noted[i] = noted[i - 1]; }
			sizes[i] = size; noted[i] = plane; last = sizes[PARTICLE_STEP_PLANES];
		}
	}
	while (!(node_index & LONG_MIN));

	n->near2 = n->last2 = 0.f;

	if (node_index == NONE || (node_index & LONG_MAX) < UNSIGNED_SHORT_MAX)
	{
		{
			real nearest = (sizes[0] - 1.f / 256.f) * 0.98f;		/* rounding, and normals that are not exactly 1 long */

			last = (last - 1.f / 256.f) * 0.98f;
			n->x = x; n->y = y; n->z = z;
			n->leaf = (word)node_index;
			if (nearest > 0.f) n->near2 = nearest * nearest;
			for (i = 0; i < PARTICLE_STEP_PLANES && noted[i] != LONG_MAX; i++) n->plane[i] = (word)noted[i];
			if (i == PARTICLE_STEP_PLANES && last > 0.f) n->last2 = last * last;		/* fewer planes than that on the way (a small level): only near2 */
		}
	}

	return node_index == NONE ? NONE : node_index & LONG_MAX;
}

static __attribute__((noinline)) void particle_step_update(real dt)
{
	enum { WINDS = 16 };
	struct particle_step_wind winds[WINDS];
	struct port_wind wind;
	struct particle_datum *particles = (struct particle_datum *)particle_data->data;
	struct bsp3d const *bsp = global_bsp3d_get();
	real_plane3d const *planes = bsp ? (real_plane3d const *)bsp->planes.address : NULL;
	__m128 const dt4 = _mm_set1_ps(dt);
	long frame_index = render.frame_index;
	long kinds = POINT_STARTS(4) ? PARTICLE_STEP_KINDS - 1 : 15, folded = POINT_STARTS(4) ? 63 : 0;
	long slot;

	port_wind_begin(&wind);
	particle_list_begin();

	if (particle_step_known[0] != dt || particle_step_known[1] != global_gravity || particle_step_known[2] != global_air_density || particle_step_known[3] != global_water_density || particle_step_forget)
	{
		for (slot = 0; slot < PARTICLE_STEP_KINDS; slot++) particle_kinds[slot].index = NONE;
		particle_step_known[0] = dt; particle_step_known[1] = global_gravity; particle_step_known[2] = global_air_density; particle_step_known[3] = global_water_density; particle_step_forget = FALSE;
	}

	for (slot = 0; slot < WINDS; slot++) winds[slot].weather = LONG_MIN;

	if (bsp && (port_near_bsp != bsp || port_near_nodes != bsp->nodes.address))
	{
		particle_step_clear();
		port_near_bsp = bsp;
		port_near_nodes = bsp->nodes.address;
	}

	for (slot = 0; slot < particle_data->count; slot++)
	{
		struct particle_datum *particle = &particles[slot];
		struct particle_step_kind *kind;
		long particle_index;
		real life_time;

		/* the first line of a slot tells whether there is anything in it (a third of them are empty): the rest only if so */
		__builtin_prefetch((byte const *)particle + 5 * sizeof(struct particle_datum) + 0x00, 0, 3);

		if (slot + 2 < particle_data->count && particle[2].identifier)
		{
			__builtin_prefetch((byte const *)particle + 2 * sizeof(struct particle_datum) + 0x20, 0, 3);
			__builtin_prefetch((byte const *)particle + 2 * sizeof(struct particle_datum) + 0x40, 0, 3);
			__builtin_prefetch((byte const *)particle + 2 * sizeof(struct particle_datum) + 0x60, 0, 3);
			__builtin_prefetch(&particle_step_nears[slot + 2], 0, 3);
		}

		__asm__("" : "+r"(particle));		/* one address in one register: the compiler added up three for every field */

		if (!particle->identifier)
		{
			continue;
		}

		particle_index = DATUM_INDEX_NEW(slot, particle->identifier);

		if (frame_index - particle->last_rendered_frame_index > MAXIMUM_PARTICLE_UNRENDERED_FRAMES)
		{
			particle_delete(particle_index);
			continue;
		}

		kind = &particle_kinds[(particle->definition_index ^ (particle->definition_index >> 6 & folded)) & kinds];
		__asm__("" : "+r"(kind));
		if (kind->index != particle->definition_index) kind = particle_step_kind_get(kind, particle->definition_index, dt);

		life_time = particle->life_time;
		particle->life_time = life_time + dt;

		if (particle->life_time >= particle->life_span && life_time != 0.f && !kind->definition->final_sequence_count)
		{
			particle_die(particle_index);
			continue;
		}

		if (dt > 0.f &&
			!TEST_FLAG(kind->flags, _particle_animates_at_frame_time_bit) &&
			!TEST_FLAG(particle->flags, _particle_at_rest_bit) &&
			particle->frame_time != -1.f &&
			!(particle->frame_span - particle->frame_time <= dt))
		{
			particle->frame_time += dt;
		}
		else if (!particle_update_frame_time(particle_index, dt))
		{
			continue;
		}

		if (kind->simple && particle->object_index == NONE && !TEST_FLAG(particle->flags, _particle_at_rest_bit) && particle->location.cluster_index != NONE && bsp)
		{
			real radius = (kind->change * (particle->life_time / particle->life_span) + kind->initial) * particle->radius;
			real radius_squared = radius * radius;
			real mass;
			real friction;
			real t;
			real speed_squared;
			__m128 start = particle_step_load(&particle->position.x);
			__m128 velocity;
			__m128 end;
			__m128 blow = _mm_setzero_ps();
			struct particle_step_near *near = &particle_step_nears[slot];
			long under;		/* water */
			{
				long cluster = particle->location.cluster_index;
				long c = cluster & (PORT_WIND_CLUSTERS - 1);
				long below;
				short weather;
				struct particle_step_wind *w;

				if (wind.clusters[c].cluster != cluster) port_wind_cluster(&wind, cluster);
				below = !wind.clusters[c].plane || plane3d_distance_to_point(wind.clusters[c].plane, &particle->position) + wind.clusters[c].offset < 0.f;
				weather = wind.clusters[c].weather[below];
				under = wind.clusters[c].water[below] != 0;
				w = &winds[(weather & 3) << 2 | kind->wind_flags];

				if (w->weather != weather)
				{
					port_wind_weather(&wind, kind->wind_flags, weather);
					w->weather = weather;
					w->blowing = wind.winds[kind->wind_flags].blowing;

					if (w->blowing)
					{
						w->base = particle_step_load(wind.winds[kind->wind_flags].base);
						w->shift = particle_step_load(wind.winds[kind->wind_flags].shift);
						w->scale = _mm_set1_ps(wind.winds[kind->wind_flags].scale);
						w->damping = _mm_set1_ps(TEST_FLAG(kind->wind_flags, _scenario_current_damped_bit) ? wind.winds[kind->wind_flags].damping : 1.f);
					}
				}

				if (w->blowing)
				{	/* wind_variance_get: the bits of |(shift + position) * 8| + 2^23 are the index */
					static unsigned long const size[4] __attribute__((aligned(16))) = { LONG_MAX, LONG_MAX, LONG_MAX, LONG_MAX };
					union { __m128 v; unsigned long n[4]; } at;

					at.v = _mm_add_ps(_mm_and_ps(_mm_mul_ps(_mm_add_ps(w->shift, start), _mm_set1_ps(8.f)), _mm_load_ps((real const *)size)), _mm_set1_ps(8388608.f));
					blow = _mm_add_ps(_mm_add_ps(_mm_add_ps(blow, particle_step_load(&wind_globals.variance[0][at.n[0] & 63].i)), particle_step_load(&wind_globals.variance[1][at.n[1] & 63].i)), particle_step_load(&wind_globals.variance[2][at.n[2] & 63].i));
					blow = _mm_mul_ps(_mm_add_ps(w->base, _mm_mul_ps(blow, w->scale)), w->damping);
				}

			}

			/* point_physics_update */
			mass = kind->mass[under] * (radius_squared * radius);
			friction = kind->friction[under] * radius_squared;

			if (mass == 0.0f)
			{
				t = (friction == 0.0f) ? 0.0f : 1.0f;
			}
			else
			{
				t = dt / mass * friction;
				t = PIN(t, 0.0f, 1.0f);
			}

			velocity = _mm_add_ps(particle_step_load(&particle->translational_velocity.i), kind->gravity[under]);
			velocity = _mm_add_ps(velocity, _mm_mul_ps(_mm_sub_ps(blow, velocity), _mm_set1_ps(t)));
			end = _mm_add_ps(_mm_mul_ps(velocity, dt4), start);

			if (!kind->solid)
			{
				particle_step_store(&particle->position.x, end);

				{	/* outside of the level the location stays as it is */
					long leaf_index = !particle_step_inside(near, planes, end, 0.f) ? particle_step_walk(near, bsp, &particle->position) : near->leaf == UNSIGNED_SHORT_MAX ? NONE : near->leaf;

					if (leaf_index != NONE && leaf_index != particle->location.leaf_index)
					{
						particle->location.leaf_index = leaf_index;
						particle->location.cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index, struct structure_leaf)->cluster_index;
					}
				}
			}
			else
			{
				if (near->leaf == UNSIGNED_SHORT_MAX || !particle_step_inside(near, planes, end, PARTICLE_STEP_MARGIN) || !particle_step_inside(near, planes, start, PARTICLE_STEP_MARGIN))
				{
					real_point3d point;

					particle_step_store(&point.x, end);
					if (particle_step_walk(near, bsp, &point) == NONE || !particle_step_inside(near, planes, end, PARTICLE_STEP_MARGIN) || !particle_step_inside(near, planes, start, PARTICLE_STEP_MARGIN)) goto old;
				}

				{
					short cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, near->leaf, struct structure_leaf)->cluster_index;

					/* the surface of water may be near: as collision_test_vector, the cluster at the end of the step decides, not the one noted in the particle */
					if (kind->media && cluster_index != NONE)
					{
						short fog_designator = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, struct structure_cluster)->fog_designator;

						if (fog_designator != NONE && (fog_designator & 0x8000)) goto old;
					}

#ifdef PARTICLE_STEP_CHECK
					{
						struct collision_result collision; real_vector3d delta; real_point3d at;

						particle_step_store(&delta.i, _mm_mul_ps(velocity, dt4)); particle_step_store(&at.x, end);
						if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | (kind->media ? FLAG(_collision_test_media_bit) : 0), &particle->position, &delta, NONE, &collision) || collision.location.leaf_index != near->leaf || collision.location.cluster_index != cluster_index || memcmp(&collision.point, &at, 12)) __asm__ volatile("ud2");
					}
#endif
					particle_step_store(&particle->position.x, end);
					particle->location.leaf_index = near->leaf;
					particle->location.cluster_index = cluster_index;
				}
			}

			particle_step_store(&particle->translational_velocity.i, velocity);

			if (kind->dies[under])
			{
				particle_die(particle_index);
				continue;
			}

			speed_squared = particle_step_sum(_mm_mul_ps(velocity, velocity));

			if (!(speed_squared < PARTICLE_AT_REST_VELOCITY_SQUARED))
			{
				particle_step_store(&particle->direction.i, velocity);
			}

			particle->rotation += dt * particle->angular_velocity;
		}
		else
		{
		old:
			particle_update_physics(particle_index, dt);
		}

		particle_list_add(particle, slot);
	}

	return;
}
