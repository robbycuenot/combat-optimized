/* A thing that is taken off the map and put back on it in the same moment - every light of every moving object, every step (100 of them in a battle) - nearly always reaches
   the same clusters as before. Then the game's lists change in one way only: its entries get new numbers and move to the front. That is written down here directly, with the same result in every word:
   the entries keep their places if those are the first free ones after they were deleted, in the same order (checked), else the long way. Included by cluster_partitions.c (MOVING_PARTITIONS),
   structures.c (MOVING_WAYS); the others only use the declarations */
#ifdef MOVING_FORCE		/* the offline check: the frozen game has no such switch */
#define MOVING (MOVING_FORCE)
#else
#define MOVING port_opt[O_moving_lights]
#endif
struct moving_light { long light_index, *first; real_point3d position; float radius; long cluster; };
extern void cluster_partition_lights(struct cluster_partition *partition, struct moving_light const *lights, int count); extern void lights_again(void);
extern int moving_ways_sure(short const *clusters, int count, real_point3d const *position, float radius, float move); extern unsigned long moving_ways_level(void);

#ifdef MOVING_PARTITIONS
#ifndef MOVING_MOVE
#define MOVING_MOVE 0.25f
#endif
/* more than 160 lights in one step (some 60 characters with their weapons): each threw out the one that came next in the following step, so nothing was ever found and all the work of keeping was in vain.
   With O_crowd_lights there are 384 places, and one that was used in this step or the last is not given away: a light that finds none is worked out without being kept */
#ifndef CROWD_LIGHTS
#define CROWD_LIGHTS port_opt[O_crowd_lights]
#endif
enum { MOVING_CLUSTERS = 8, MOVING_NEAR = 384, MOVING_NEAR_FEW = 160, MOVING_TRIES = 8 };
/* lights: as long as one starts in the same cluster and has not moved farther than `move` from here, it reaches the same clusters (every test of the way there was looked at: moving_ways_sure) */
static struct moving_near { long index, first; real_point3d center; float radius, move2; long cluster; } moving_nears[MOVING_NEAR] __attribute__((aligned(32))); static unsigned short moving_near_at[MAXIMUM_LIGHTS_PER_MAP]; static byte moving_near_when[MOVING_NEAR]; static int moving_near_next; static long moving_loaded; static unsigned long moving_level;
/* the entries before first_free are all in use, but renewing one near the start sets first_free back to there, and the next thing had to look through thousands of entries again. Remembered for each partition: up to
   where all entries were in use after the last renewal. Holds as long as nothing was added, taken out or loaded since: every addition counts next_identifier up, everything taken out counts actual_count down */
static struct moving_full { struct cluster_partition const *partition; long loaded, clusters, things; int first_clusters, first_things, upto; } moving_full[4]; static int moving_full_next;
#define MOVING_STATE(a) ((long)((unsigned long)(unsigned short)(a)->next_identifier << 16 | (unsigned short)(a)->actual_count))
static __attribute__((noinline)) int moving_full_upto(struct cluster_partition const *partition)
{
	struct data_array const *ca = partition->cluster_reference_data, *da = partition->data_reference_data; int i;

	if (!(port_opt[O_many_bodies] & 64)) return 0;
	for (i = 0; i < 4; i++) if (moving_full[i].partition == partition)
	{
		struct moving_full const *f = &moving_full[i];
		return f->loaded == port_state_loaded && f->clusters == MOVING_STATE(ca) && f->things == MOVING_STATE(da) && f->first_clusters == ca->first_free_absolute_index && f->first_things == da->first_free_absolute_index ? f->upto : 0;
	}
	return 0;
}
static __attribute__((noinline)) void moving_full_note(struct cluster_partition const *partition, int upto)
{
	struct data_array const *ca = partition->cluster_reference_data, *da = partition->data_reference_data; struct moving_full *f; int i;

	if (!(port_opt[O_many_bodies] & 64)) return;
	for (i = 0; i < 4 && moving_full[i].partition != partition; i++) ;
	if (i == 4) { i = moving_full_next; moving_full_next = (i + 1) & 3; }
	f = &moving_full[i]; f->partition = partition; f->loaded = port_state_loaded; f->clusters = MOVING_STATE(ca); f->things = MOVING_STATE(da);
	f->first_clusters = ca->first_free_absolute_index; f->first_things = da->first_free_absolute_index; f->upto = upto;
}
static void moving_full_void(void) { memset(moving_full, 0, sizeof moving_full); }		/* the lists are made new or copied */
/* the entries of this thing are renewed in place. 0: nothing was changed, do it the long way */
static int moving_renew(struct cluster_partition *partition, long datum_index, long *first, short const *clusters, int count)
{
	struct data_array *ca = partition->cluster_reference_data, *da = partition->data_reference_data; struct data_reference *cr = (struct data_reference *)ca->data, *dr = (struct data_reference *)da->data; struct objects_list *l = objects_list_of(da);
	int at[MOVING_CLUSTERS], before[MOVING_CLUSTERS], i, last, upto, from_clusters, from_things; long next = *first, one = NONE;

	if (!l || (unsigned)(count - 1) >= MOVING_CLUSTERS) return 0;
	for (i = count - 1; i >= 0; i--)
	{
		int a = next & 0xffff; struct data_reference *c = &cr[a], *d = &dr[a]; long number;

		if (next == NONE || a >= OBJECTS_REFERENCES || c->identifier != (short)(next >> 16) || c->datum_index != clusters[i] || !d->identifier || d->datum_index != datum_index) return 0;
		if (i < count - 1 && a >= at[i + 1]) return 0;
		number = DATUM_INDEX_NEW(a, d->identifier); before[i] = -1;
		if (partition->cluster_first_data_references[clusters[i]] != number)
		{
			int b = l->before[a] & (OBJECTS_REFERENCES - 1);
			if (!dr[b].identifier || dr[b].next_reference_index != number) return 0;
			before[i] = b;
		}
		at[i] = a; next = c->next_reference_index;
	}
	if (next != NONE) return 0;
	last = at[count - 1];
	upto = moving_full_upto(partition); from_clusters = ca->first_free_absolute_index; from_things = da->first_free_absolute_index;
	if (from_clusters < upto) from_clusters = upto;
	if (from_things < upto) from_things = upto;
	for (i = from_clusters; i < last; i++) if (!cr[i].identifier) return 0;
	for (i = from_things; i < last; i++) if (!dr[i].identifier) return 0;
	for (i = 0; i < count; i++)
	{
		int a = at[i]; struct data_reference *c = &cr[a], *d = &dr[a]; long *f = &partition->cluster_first_data_references[clusters[i]];

		c->identifier = ca->next_identifier++; if (!ca->next_identifier) ca->next_identifier = SHORT_MIN;
		c->pad = 0; c->next_reference_index = one; one = DATUM_INDEX_NEW(a, c->identifier);
		if (before[i] >= 0)
		{
			long n = d->next_reference_index;
			dr[before[i]].next_reference_index = n; if (n != NONE) l->before[n & (OBJECTS_REFERENCES - 1)] = (short)before[i];
			d->next_reference_index = *f;
		}
		if (d->next_reference_index != NONE) l->before[d->next_reference_index & (OBJECTS_REFERENCES - 1)] = (short)a;
		d->identifier = da->next_identifier++; if (!da->next_identifier) da->next_identifier = SHORT_MIN;
		d->pad = 0; *f = DATUM_INDEX_NEW(a, d->identifier);
	}
	*first = one; ca->first_free_absolute_index = da->first_free_absolute_index = last + 1; objects_list_last = -1;
	i = from_clusters < from_things ? from_clusters : from_things; moving_full_note(partition, i > last + 1 ? i : last + 1);
	return 1;
}
static __attribute__((noinline)) void moving_long_way(struct cluster_partition *partition, long datum_index, long *first, short const *clusters, int count)
{
	cluster_partition_disconnect(partition, datum_index, first);
	if (partition == &collideable_object_cluster_partition) sight_partition++;
	cluster_partition_add(partition, datum_index, first, clusters, count);
}
static __attribute__((noinline)) int moving_reached(short cluster, real_point3d const *position, float radius, short *clusters)
{
	int count = structure_clusters_in_sphere(cluster, position, radius, MAXIMUM_CLUSTERS_PER_DATUM, clusters);
	if (count > MAXIMUM_CLUSTERS_PER_DATUM) { error(_error_silent, "an object or light spanned %d clusters.", count); count = MAXIMUM_CLUSTERS_PER_DATUM; }
	return count;
}
/* cluster_partition_disconnect and cluster_partition_reconnect for the lights of a step, one after the other in the order they came (object_lights.c, light_again) */
#if MOVING_TEST		/* a test build stops when a kept answer is not what a new look gives: at places and sizes around the real one, and at random places up to `move` away from those */
unsigned long moving_test[3];
static float moving_random(void) { static unsigned long s = 1; s = s * 1664525 + 1013904223; return (int)(s >> 8 & 0xffff) / 32768.f - 1.f; }
static __attribute__((noinline)) void moving_check(struct moving_light const *q, float move)
{
	int a, b, k;
	for (a = 0; a < 40; a++)
	{
		short x[64], y[64]; real_point3d p = q->position, o; float radius = a ? q->radius * (1.1f + moving_random()) : q->radius, wide = a ? 6.f : 0.f; int n, m;
		p.x += wide * moving_random(); p.y += wide * moving_random(); p.z += wide * moving_random() * 0.3f;
		n = moving_reached(q->cluster, &p, radius, x); moving_test[0]++;
		if (n < 1 || n > MOVING_CLUSTERS || !moving_ways_sure(x, n, &p, radius, move + 0.01f)) continue;
		moving_test[1]++; if (n > 1) moving_test[2]++;
#if MOVING_TEST > 1
		if (moving_test[2] == MOVING_TEST) __builtin_trap();		/* did it look at so many? */
#endif
		for (b = 0; b < 30; b++)
		{
			do { o.x = moving_random(); o.y = moving_random(); o.z = moving_random(); } while (o.x * o.x + o.y * o.y + o.z * o.z > 1.f);
			if (b & 1) { float s = 1.f / square_root(o.x * o.x + o.y * o.y + o.z * o.z); o.x *= s; o.y *= s; o.z *= s; }
			o.x = p.x + o.x * move; o.y = p.y + o.y * move; o.z = p.z + o.z * move;
			m = moving_reached(q->cluster, &o, radius, y); if (m != n) __builtin_trap();
			for (k = 0; k < n; k++) if (x[k] != y[k]) __builtin_trap();
		}
	}
}
#endif
static __attribute__((noinline)) int moving_near_new(struct moving_near *r, struct moving_light const *q, short *clusters)
{
	int count = moving_reached(q->cluster, &q->position, q->radius, clusters); float const move = MOVING_MOVE;

#if MOVING_TEST
	if (q->cluster != NONE) moving_check(q, move);
#endif
	r->index = q->light_index; r->center = q->position; r->radius = q->radius; r->cluster = q->cluster;
	/* below 0: something is near its limit here, not looked at again before it has moved that far */
	r->move2 = q->cluster != NONE && count > 0 && count <= MOVING_CLUSTERS && q->radius > 0.f && moving_ways_sure(clusters, count, &q->position, q->radius, move + 0.01f) ? move * move : -move * move;
	return count;
}
/* a place for a new light, or 0 */
static __attribute__((noinline)) struct moving_near *moving_near_room(int light, byte now)
{
	int i;

	for (i = 0; i < MOVING_TRIES; i++)
	{
		moving_near_next = (moving_near_next + 1) % MOVING_NEAR;
		if (!moving_nears[moving_near_next].index || (byte)(now - moving_near_when[moving_near_next]) > 1) { moving_near_at[light] = moving_near_next; return &moving_nears[moving_near_next]; }
	}
	return 0;
}
void cluster_partition_lights(struct cluster_partition *partition, struct moving_light const *q, int n)
{
	struct data_reference const *cr = (struct data_reference const *)partition->cluster_reference_data->data, *dr = (struct data_reference const *)partition->data_reference_data->data; int i; int const crowd = CROWD_LIGHTS; byte const now = (byte)game_time_get();

	if (moving_loaded != port_state_loaded || moving_level != moving_ways_level()) { memset(moving_nears, 0, sizeof moving_nears); moving_loaded = port_state_loaded; moving_level = moving_ways_level(); }
	for (; n > 0; n--, q++)
	{
		short clusters[MAXIMUM_CLUSTERS_PER_DATUM]; int count = 0; struct moving_near *r; float moved2;

		if (n > 3) __builtin_prefetch(q[3].first);
		if (n > 2) { long next = *q[2].first; __builtin_prefetch(&moving_nears[moving_near_at[DATUM_INDEX_TO_ABSOLUTE_INDEX(q[2].light_index) % MAXIMUM_LIGHTS_PER_MAP]]); if (next != NONE) { __builtin_prefetch(&cr[next & 0xffff]); __builtin_prefetch(&dr[next & 0xffff]); } }
		i = DATUM_INDEX_TO_ABSOLUTE_INDEX(q->light_index) % MAXIMUM_LIGHTS_PER_MAP; r = &moving_nears[moving_near_at[i]];
		if (r->index != q->light_index && crowd)
		{
			if (!(r = moving_near_room(i, now)))
			{
				count = moving_reached(q->cluster, &q->position, q->radius, clusters);
				if (!moving_renew(partition, q->light_index, q->first, clusters, count)) moving_long_way(partition, q->light_index, q->first, clusters, count);
				continue;
			}
		}
		else if (r->index != q->light_index) { moving_near_next = (moving_near_next + 1) % MOVING_NEAR_FEW; moving_near_at[i] = moving_near_next; r = &moving_nears[moving_near_next]; }
		moving_near_when[r - moving_nears] = now;
		if (r->index == q->light_index && r->first == *q->first && r->cluster == q->cluster && r->radius == q->radius && (moved2 = distance_squared3d(&q->position, &r->center)) < fabs(r->move2))
		{
			if (r->move2 > 0.f)
			{
				long next = *q->first; int k; for (k = 0; next != NONE && k < MOVING_CLUSTERS; k++) next = cr[next & 0xffff].next_reference_index;
				if (next == NONE) for (count = k, next = *q->first; k > 0; next = cr[next & 0xffff].next_reference_index) clusters[--k] = (short)cr[next & 0xffff].datum_index;
			}
#if MOVING_TEST
			{ short now[MAXIMUM_CLUSTERS_PER_DATUM]; int c = moving_reached(q->cluster, &q->position, q->radius, now); if (count && (c != count || memcmp(now, clusters, c * 2))) __builtin_trap(); }
#endif
			if (!count) count = moving_reached(q->cluster, &q->position, q->radius, clusters);
		}
		else count = moving_near_new(r, q, clusters);
		if (!moving_renew(partition, q->light_index, q->first, clusters, count)) moving_long_way(partition, q->light_index, q->first, clusters, count);
		r->first = *q->first;
	}
}
/* cluster_partition_disconnect and cluster_partition_reconnect for an object that has moved (object_relink.h). 1: renewed in place */
__attribute__((noinline)) int cluster_partition_move(struct cluster_partition *partition, long datum_index, long *first, real_point3d const *position, real radius, short cluster_index)
{
	short clusters[MAXIMUM_CLUSTERS_PER_DATUM]; int const count = moving_reached(cluster_index, position, radius, clusters); int i;

	if (!moving_renew(partition, datum_index, first, clusters, count)) { moving_long_way(partition, datum_index, first, clusters, count); return 0; }
	if (partition != &collideable_object_cluster_partition) return 1;
	sight_partition += 2;
	for (i = count - 1; i >= 0; i--) if (nearby_state == 1) nearby_pack_take(datum_index, clusters[i]);
	for (i = 0; i < count; i++) if (nearby_state == 1) nearby_pack_put(datum_index, clusters[i]);
	return 1;
}
#endif

#ifdef MOVING_WAYS
unsigned long moving_ways_level(void) { return port_ways_use() ? port_ways_level : 0; }
/* does every test port_ways_in_sphere made (or may make) from these clusters come out the same for a sphere of this size anywhere within `move` of here? A place moves its distance from a point, a plane or an
   edge by no more than itself */
static int moving_way_sure(struct structure_bsp *structure, struct port_way const *w, real_point3d const *point, float radius, float move)
{
	float d2 = distance_squared3d(point, &w->centroid), far = radius + w->radius + move, near = radius + w->radius - move, distance, circle, most = 0.f; struct cluster_portal const *portal; real_plane3d const *plane; real_point3d const *vertex, *v0; int n;

	if (d2 > far * far) return 1;
	if (!(near > 0.f && d2 < near * near)) return 0;
	portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, w->portal, struct cluster_portal);
	plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
	distance = plane3d_distance_to_point(plane, point);
	if (fabs(distance) - move > radius) return 1;
	if (!(fabs(distance) + move < radius) || (n = portal->vertices.count) <= 0) return 0;
	{
		short const projection = projection_from_vector3d(&plane->n), sign = projection_sign_from_vector3d(&plane->n, projection), x = global_projection3d_mappings[projection][sign][0], y = global_projection3d_mappings[projection][sign][1];
		float const cx = point->n[x] - distance * plane->n.n[x], cy = point->n[y] - distance * plane->n.n[y];

		vertex = v0 = (real_point3d const *)portal->vertices.address;
		for (; n > 0; n--, vertex++)
		{
			real_point3d const *end = n == 1 ? v0 : vertex + 1; float ex = end->n[x] - vertex->n[x], ey = end->n[y] - vertex->n[y], cross = (cx - vertex->n[x]) * ey - (cy - vertex->n[y]) * ex, m2 = ex * ex + ey * ey;
			if (!(m2 > 0.0001f)) return 0;
			if (cross > 0.f) { float e = cross / square_root(m2); if (!(e <= most)) most = e; }
		}
	}
	circle = fabs(distance) + move; circle = radius * radius - circle * circle;
	if ((most + move) * (most + move) < circle) return 1;                                     /* reaches the opening */
	distance = fabs(distance) - move; if (distance < 0.f) distance = 0.f;
	return most > move && (most - move) * (most - move) > radius * radius - distance * distance;          /* passes beside it */
}
int moving_ways_sure(short const *clusters, int count, real_point3d const *position, float radius, float move)
{
	struct structure_bsp *s = global_structure_bsp_get(); int i;

	if (!port_ways_use()) return 0;
	for (i = 0; i < count; i++)
	{
		struct port_way const *w = &port_ways[port_way_first[clusters[i]]], *end = &port_ways[port_way_first[clusters[i] + 1]];
		for (; w < end; w++) if (!moving_way_sure(s, w, position, radius, move)) return 0;
	}
	return 1;
}
#endif
