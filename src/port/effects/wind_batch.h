#pragma once
/* scenario_get_current (scenario/wind.c) for many points in one go: what only depends on the cluster, and what only depends on the weather, is worked out once per
   pass; the arithmetic for each point is the original's, in the same order. In a cluster with a fog plane there are two answers, below it and above.
   Lives on the caller's stack, so nothing is remembered from one pass to the next. */
struct wind_state { boolean valid; real velocity_variance; real_euler_angles2d angular_variance; real velocity; real_vector3d velocity3d; };	/* as in wind.c */
extern struct { boolean initialized; real_vector3d variance[3][64]; short count; struct wind_state wind_states[MAXIMUM_WEATHER_PALETTE_ENTRIES_PER_STRUCTURE]; long time; } wind_globals;	/* as in wind.c */

enum { PORT_WIND_CLUSTERS = 8 };

struct port_wind
{
	/* under [1]: below the fog plane, or anywhere if there is none; [0]: above it */
	struct { long cluster; real_plane3d const *plane; real offset; short weather[2]; boolean water[2]; } clusters[PORT_WIND_CLUSTERS];
	struct { long weather; long blowing; real base[3], shift[3], scale, damping; } winds[8];	/* by flags, and by below or above */
};

static __inline void port_wind_begin(struct port_wind *w)
{
	short i;

	for (i = 0; i < PORT_WIND_CLUSTERS; i++) w->clusters[i].cluster = NONE;
	for (i = 0; i < 8; i++) w->winds[i].weather = LONG_MIN;
}

/* scenario_fog_region_get_fog_index */
static __inline long port_wind_fog(struct structure_bsp *structure_bsp, short region_index)
{
	short palette_index = region_index != NONE ? TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, region_index, struct structure_fog_region)->fog_palette_index : NONE;

	return palette_index != NONE ? TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_palette, palette_index, struct structure_fog_palette_entry)->fog.index : NONE;
}

static __attribute__((noinline)) void port_wind_cluster(struct port_wind *w, long cluster_index)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
	long k = cluster_index & (PORT_WIND_CLUSTERS - 1);
	short region_index = NONE;

	w->clusters[k].cluster = cluster_index;
	w->clusters[k].plane = NULL;
	w->clusters[k].offset = 0.f;
	w->clusters[k].weather[0] = w->clusters[k].weather[1] = cluster->weather_palette_index;
	w->clusters[k].water[0] = w->clusters[k].water[1] = FALSE;

	/* scenario_get_fog_region_index */
	if (cluster->fog_designator != NONE)
	{
		region_index = cluster->fog_designator & MASK(SHORT_BITS - 1);

		if (cluster->fog_designator & FLAG(SHORT_BITS - 1))
		{
			struct structure_fog_plane *plane = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, region_index, struct structure_fog_plane);
			long fog_index = port_wind_fog(structure_bsp, plane->region_index);

			w->clusters[k].plane = &plane->plane;

			if (fog_index != NONE && TEST_FLAG(fog_definition_get(fog_index)->flags, _fog_definition_is_water_bit))
			{
				w->clusters[k].offset = fog_definition_get(fog_index)->distance_to_water_plane;
			}

			region_index = plane->region_index;
		}
	}

	/* scenario_get_current */
	if (region_index != NONE)
	{
		struct structure_fog_region *region = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, region_index, struct structure_fog_region);

		if (region->fog_palette_index != NONE && region->weather_palette_index != NONE)
		{
			struct structure_fog_palette_entry *fog = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_palette, region->fog_palette_index, struct structure_fog_palette_entry);

			if (fog->fog.index != NONE)
			{
				w->clusters[k].water[1] = TEST_FLAG(fog_definition_get(fog->fog.index)->flags, _fog_definition_is_water_bit) != 0;
				w->clusters[k].weather[1] = region->weather_palette_index;
			}
		}
	}
}

static __attribute__((noinline)) void port_wind_weather(struct port_wind *w, unsigned long entry, short index)
{
	static real const slope[3] = {0.1f, 0.2f, 0.07f};
	short i;

	w->winds[entry].weather = index;
	w->winds[entry].blowing = FALSE;

	if (index >= 0 && index < wind_globals.count && wind_globals.wind_states[index].valid)
	{
		struct wind_state *state = &wind_globals.wind_states[index];
		struct structure_weather_palette_entry *weather = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->weather_palette, index, struct structure_weather_palette_entry);
		struct wind_definition *wind = wind_definition_get(weather->wind.index);
		real weight = TEST_FLAG(entry, _scenario_current_simple_bit) ? 0.f : wind->local_variation_weight;
		real magnitude = wind->local_variation_weight * state->velocity;

		w->winds[entry].blowing = TRUE;
		w->winds[entry].scale = magnitude / 3.f;
		w->winds[entry].damping = 1.f - wind->damping;
		w->winds[entry].base[0] = (1.f - weight) * state->velocity3d.i;
		w->winds[entry].base[1] = (1.f - weight) * state->velocity3d.j;
		w->winds[entry].base[2] = (1.f - weight) * state->velocity3d.k;
		for (i = 0; i < 3; i++) w->winds[entry].shift[i] = wind_globals.time * slope[i] * wind->local_variation_rate;
	}
}

/* flags: only _scenario_current_simple_bit and _scenario_current_damped_bit */
static __inline __attribute__((always_inline)) boolean port_wind_get(struct port_wind *w, struct location const *location, real_point3d const *position, real_vector3d *v, unsigned long flags)
{
	long cluster = location->cluster_index;
	long k = cluster & (PORT_WIND_CLUSTERS - 1);
	long below;
	unsigned long e;
	real_vector3d const *a, *b, *c;
	real x, y, z;

	if (cluster == NONE) return scenario_get_current(location, position, v, flags);
	if (w->clusters[k].cluster != cluster) port_wind_cluster(w, cluster);
	below = !w->clusters[k].plane || plane3d_distance_to_point(w->clusters[k].plane, position) + w->clusters[k].offset < 0.f;
	e = flags | below << 2;
	if (w->winds[e].weather != w->clusters[k].weather[below]) port_wind_weather(w, e, w->clusters[k].weather[below]);

	if (!w->winds[e].blowing)
	{
		*v = *global_zero_vector3d;
		return w->clusters[k].water[below];
	}

	/* wind_variance_get: the bits of |(shift + position) * 8| + 2^23 are the index */
#define PORT_WIND_INDEX(i, p) ({ real f_ = __builtin_fabsf((w->winds[e].shift[i] + (p)) * 8) + 8388608.f; &wind_globals.variance[i][*(long *)&f_ & 63]; })
	a = PORT_WIND_INDEX(0, position->n[0]);
	b = PORT_WIND_INDEX(1, position->n[1]);
	c = PORT_WIND_INDEX(2, position->n[2]);
#undef PORT_WIND_INDEX
	x = ((0.f + a->i + b->i) + c->i) * w->winds[e].scale;
	y = ((0.f + a->j + b->j) + c->j) * w->winds[e].scale;
	z = ((0.f + a->k + b->k) + c->k) * w->winds[e].scale;
	x = w->winds[e].base[0] + x;
	y = w->winds[e].base[1] + y;
	z = w->winds[e].base[2] + z;

	if (TEST_FLAG(flags, _scenario_current_damped_bit))
	{
		x *= w->winds[e].damping;
		y *= w->winds[e].damping;
		z *= w->winds[e].damping;
	}

	v->i = x;
	v->j = y;
	v->k = z;

	return w->clusters[k].water[below];
}
