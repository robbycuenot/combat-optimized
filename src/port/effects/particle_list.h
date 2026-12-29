/* Which places of the array of particles are taken, of which kind and in which cluster: 6 bytes for each particle, noted by particle_step_update, which has every particle in hand once a
   picture anyway. The first pass of render_particles used to find that out again from two or three lines of memory for each of up to 1024 places, taken or not.
   In the order of the places. Particles made afterwards (late) are looked at the old way, in their place in that order; those that go are struck out. The unusual ones (hidden from some
   players, in no cluster) are noted as such and looked at the old way too. Nothing here is believed after a loaded game, a new level or another part of the level. Included by particles.c.
   No branch for it in particle_step_update and render_particles themselves: they would lose their profile. */
#ifdef PARTICLE_LIST_FORCE		/* for checks whose option list is older */
#define PARTICLE_LIST_ON PARTICLE_LIST_FORCE
#else
#define PARTICLE_LIST_ON (port_opt[O_particle_list] != 0)
#endif
enum { PARTICLE_LATE = 32, LIST_PLACE = 0x3ff /* the lowest ten bits */, LIST_LOOK = 0x400, LIST_GONE = 0x800 };
typedef char particle_places_fit[MAXIMUM_PARTICLES_PER_MAP <= LIST_PLACE + 1 ? 1 : -1];
static long list_keys[MAXIMUM_PARTICLES_PER_MAP];		/* as in render_particles.c */
static word list_places[MAXIMUM_PARTICLES_PER_MAP], list_late[PARTICLE_LATE];
static long list_count, list_late_count, list_loaded, list_drawn;
static boolean list_ready;
static void const *list_data;
extern long port_state_loaded;

static void particle_list_forget(void) { list_ready = FALSE; }

static __attribute__((noinline)) void particle_list_begin(void)
{
	list_ready = PARTICLE_LIST_ON;
	list_count = list_late_count = 0; list_loaded = port_state_loaded; list_data = particle_data->data;

	return;
}

static __attribute__((noinline)) void particle_list_not_late(long place)
{
	long i;

	for (i = 0; i < list_late_count; i++) if (list_late[i] == place) { list_late_count--; for (; i < list_late_count; i++) list_late[i] = list_late[i + 1]; }

	return;
}

/* a particle was made at this place. If the update still comes to it, it is noted as usual */
static __attribute__((noinline)) void particle_list_new(long place)
{
	long i;

	if (!list_ready) return;
	if (list_late_count == PARTICLE_LATE) { particle_list_forget(); return; }
	for (i = list_late_count++; i > 0 && list_late[i - 1] > place; i--) list_late[i] = list_late[i - 1];
	list_late[i] = (word)place;

	return;
}

static __attribute__((noinline)) void particle_list_gone(long place)
{
	long low = 0, high = list_count;

	if (!list_ready) return;
	if (list_late_count) particle_list_not_late(place);
	while (low < high) { long middle = (low + high) / 2; if ((list_places[middle] & LIST_PLACE) < place) low = middle + 1; else high = middle; }
	if (low < list_count && (list_places[low] & LIST_PLACE) == place) list_places[low] |= LIST_GONE;

	return;
}

/* the update is done with this one */
static __attribute__((noinline)) void particle_list_add(struct particle_datum const *particle, long place)
{
	long n = list_count;

	if (!list_ready || !particle->identifier) return;
	if (list_late_count) particle_list_not_late(place);
	list_keys[n] = (long)((unsigned long)particle->definition_index << SHORT_BITS) | particle->location.cluster_index << 1;
	list_places[n] = (word)(place | (particle->flags & (FLAG(_particle_dont_draw_first_person_bit) | FLAG(_particle_dont_draw_third_person_bit)) || particle->location.cluster_index < 0 ? LIST_LOOK : 0));
	list_count = n + 1;

	return;
}

/* the first pass of render_particles for one particle, the old way */
static __attribute__((noinline)) long particle_list_look(long (*record)[2], long place, short local_player_index)
{
	struct particle_datum const *particle = (struct particle_datum const *)particle_data->data + place; unsigned long flags = particle->flags; boolean attached = FALSE;

	if (!particle->identifier || !render_location_visible((struct location *)&particle->location)) return 0;
	if (flags & (FLAG(_particle_dont_draw_first_person_bit) | FLAG(_particle_dont_draw_third_person_bit)))
	{
		boolean local_particle = particle->local_player_index == local_player_index;

		if (TEST_FLAG(flags, _particle_dont_draw_first_person_bit) && local_particle || TEST_FLAG(flags, _particle_dont_draw_third_person_bit) && !local_particle) return 0;
		attached = local_particle && TEST_FLAG(flags, _particle_dont_draw_third_person_bit);
	}
	(*record)[0] = (long)((unsigned long)particle->definition_index << SHORT_BITS) | particle->location.cluster_index << 1 | attached; (*record)[1] = place;

	return 1;
}

/* the first pass: pairs of key and place, in the same order. Returns the place from which on the old way has to look: 0 or behind the last */
__attribute__((noinline)) long particle_list_visible(long (*records)[2], short local_player_index)
{
	long i, late = 0, n = 0, late_place;

	list_drawn = 0;
	if (!list_ready || list_loaded != port_state_loaded || list_data != particle_data->data) return 0;

	late_place = list_late_count ? list_late[0] : LONG_MAX;
	for (i = 0; i < list_count; i++)
	{
		long const what = list_places[i], place = what & LIST_PLACE, key = list_keys[i];

		while (late_place <= place) { n += particle_list_look(&records[n], late_place, local_player_index); late_place = ++late < list_late_count ? list_late[late] : LONG_MAX; }
		if (what & (LIST_LOOK | LIST_GONE)) { if (!(what & LIST_GONE)) n += particle_list_look(&records[n], place, local_player_index); continue; }
		if (!BIT_VECTOR_TEST_FLAG(render.visible_cluster_flags, key >> 1 & SHORT_MAX)) continue;
		records[n][0] = key; records[n][1] = place; n++;
	}
	for (; late < list_late_count; late++) n += particle_list_look(&records[n], list_late[late], local_player_index);
	list_drawn = n;

	return MAXIMUM_PARTICLES_PER_MAP;
}
short particle_list_drawn(void) { return (short)list_drawn; }
