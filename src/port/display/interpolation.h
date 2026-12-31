/* Drawing between the game's 30 ticks per second (included at the end of objects.c).
   Before a tick every moving object's pose is kept; while a frame is drawn, objects stand between that pose and the present one, and get
   their real pose back afterwards, so the game itself never sees the in-between poses. At 30 frames per second nothing is changed at all.
 */
#if PORT_OFFCHECK /* the frozen game had the larger one */
#define PORT_POSE_BYTES (192 * 1024)
#else
#define PORT_POSE_BYTES (96 * 1024)
#endif
#define PORT_POSES 512
/* what is kept per object: 64 bytes read and written once a step past the small cache; its real place while it is drawn in between; whether
   that is so */
struct port_held {
	long index, parent, offset;
	short size, half;
	real_point3d position, center;
	real_vector3d forward, up;
};
struct port_held_now {
	real_point3d position, center;
	real_vector3d forward, up;
};
static struct port_held port_held[PORT_POSES] __attribute__((aligned(64)));
static struct port_held_now port_held_now[PORT_POSES] __attribute__((aligned(64)));
static byte port_held_applied[PORT_POSES];
static int port_pose_count;
int port_pose_applied; /* packed_spheres.h asks */
#define PORT_NEAR(p) __builtin_prefetch((char const *)(p), 0, 0)
/* every object keeps a place (of 64-byte pieces) in both halves: one holds its pose before the step, the other the present one while it is
   drawn in between. The present pose of this step is the one before the next: when nothing has touched the object since, the halves just
   change places */
static byte port_pose_store[2][PORT_POSE_BYTES] __attribute__((aligned(64)));
static int port_pose_top, port_pose_places;
static long port_pose_time;
/* the other half holds the present pose; this half does (it did not move); this half is meant to, but the bones are still only in the object: they were
   not written since the step began, and whoever does it copies them first (O_late_poses) */
enum { PORT_POSE_SAVED = 1, PORT_POSE_STILL = 2, PORT_POSE_LATE = 4 };
typedef float port_v4 __attribute__((vector_size(16)));
typedef float port_u4 __attribute__((vector_size(16), aligned(4), may_alias));
/* copies past the small cache instead of through it: the poses of a step are as large as the whole second-level cache. Always 64-byte
   pieces of the pose buffer */
static __inline void port_stream(void *to, void const *from, int size, void const *also) /* also: fetched along the way */
{
	float *d = to;
	float const *s = from;
	char const *more = (char const *)also + 128;
	for (; size > 0; size -= 64, d += 16, s += 16, more += 64)
	{
		if (also)
		{
			PORT_NEAR(more);
			PORT_NEAR(more + 32);
		}
		port_v4 a, b, c, e;
		__builtin_prefetch((char const *)s + 128, 0, 0);
		__builtin_prefetch((char const *)s + 160, 0, 0);
		a = *(port_u4 const *)s;
		b = size > 16 ? *(port_u4 const *)(s + 4) : a;
		c = size > 32 ? *(port_u4 const *)(s + 8) : a;
		e = size > 48 ? *(port_u4 const *)(s + 12) : a;
		__builtin_nontemporal_store(a, (port_v4 *)(d));
		__builtin_nontemporal_store(b, (port_v4 *)(d + 4));
		__builtin_nontemporal_store(c, (port_v4 *)(d + 8));
		__builtin_nontemporal_store(e, (port_v4 *)(d + 12));
	}
}
static int port_same_bytes(void const *a, void const *b, int size)
{
	unsigned long const *x = a, *y = b;
	int n = size / 4;
	for (; n >= 8; n -= 8, x += 8, y += 8)
	{
		__builtin_prefetch(x + 32, 0, 0);
		__builtin_prefetch(y + 32, 0, 0);
		if ((x[0] ^ y[0]) | (x[1] ^ y[1]) | (x[2] ^ y[2]) | (x[3] ^ y[3]) | (x[4] ^ y[4]) | (x[5] ^ y[5]) | (x[6] ^ y[6]) | (x[7] ^ y[7]))
			return 0;
	}
	while (n-- > 0)
		if (*x++ != *y++) return 0;
	return 1;
}
static __inline void port_fetch_pose(struct object_datum const *o)
{
	char const *c = (char const *)o;
	PORT_NEAR(c + 0xc);
	PORT_NEAR(c + 0x24);
	PORT_NEAR(c + 0x3b);
	PORT_NEAR(c + 0x5b);
	PORT_NEAR(c + 0xcc);
}
static __inline void port_fetch_start(void const *p)
{
	char const *c = p;
	PORT_NEAR(c);
	PORT_NEAR(c + 32);
	PORT_NEAR(c + 64);
	PORT_NEAR(c + 96);
}
/* copies the bones a step is about to write over. The memory they lie in has to be fetched for the writing anyway; before the step for all objects
   together it was fetched for the copy alone, and was gone from the caches when the objects moved */
static __attribute__((noinline)) void port_pose_fill(unsigned long slot, struct port_pose_place *place)
{
	struct object_header_datum const *header = (struct object_header_datum const *)object_header_data->data + slot;
	struct object_datum const *o = header->datum;
	place->state = PORT_POSE_STILL;
	if (!o || header->identifier != place->identifier) return;
	port_fetch_start((byte const *)o + o->object.node_matrices.offset);
	port_stream(port_pose_store[place->half] + (place->piece << 6), (byte const *)o + o->object.node_matrices.offset, place->size, 0);
	__asm__ volatile("sfence");
}
static __attribute__((noinline)) void port_pose_moves(unsigned long object_index)
{
	struct port_pose_place *place = PORT_POSE_PLACE(object_index);
	if (place->state == PORT_POSE_LATE) port_pose_fill(object_index & 0xffff, place);
	place->state = 0;
}
int port_pose_skipped;
__attribute__((used)) int port_pose_used;
float port_alpha = 1.f;

#define PORT_HEADERS ((struct object_header_datum *)object_header_data->data)
#ifndef PORT_PLAYER
char port_script[64]; /* tests: a line of script from the debug link */
#endif
void port_before_tick(void)
{
#ifndef PORT_PLAYER
	if (port_script[0])
	{
		extern boolean hs_compile_and_evaluate(char const *);
		char line[64];
		memcpy(line, port_script, 64);
		port_script[0] = 0;
		if (line[0] == '!')
		{
			extern void port_give(char const *);
			port_give(line + 1);
		}
		else
			port_log("script %s: %d", line, hs_compile_and_evaluate(line));
	}
#endif
	struct object_header_datum *header = PORT_HEADERS;
	int i, k, n = 0, used = 0, late = port_opt[O_late_poses];
	short list[MAXIMUM_OBJECTS_PER_MAP];
	port_pose_count = 0;
	port_alpha = 1.f;
	if (port_opt[O_test_benchmark])
	{ /* the benchmark: this step's random numbers are always these */
		unsigned long s = (game_time_get() + 1) * 2654435761ul;
		set_random_seed(s ^ s >> 13);
		*get_global_local_random_seed_address() = s ^ 0x5bd1e995;
	}
	objects_step(0);
	if (!PORT_BETWEEN) return;
	for (i = objects_first(objects_bits.posed, 0); i >= 0 && i < object_header_data->count; i = objects_first(objects_bits.posed, i + 1))
	{
		header = PORT_HEADERS + i;
		PORT_NEAR(header + 11);
		if (!header->identifier || !header->datum || !(header->flags & (FLAG(_object_header_active_bit) | FLAG(_object_header_child_bit))))
			continue;
		if (header->type == _object_type_scenery || header->type == _object_type_sound_scenery || header->type == _object_type_placeholder)
			continue;
		if (n < 3) port_fetch_pose(header->datum);
		list[n++] = i;
	}
	header = PORT_HEADERS;
	if (game_time_get() != port_pose_time + 1)
	{ /* another level, a loaded game */
		port_pose_clear();
		port_pose_top = port_pose_places = 0;
	}
	port_pose_time = game_time_get();
again:
	for (k = 0; k < n; k++)
	{
		struct port_pose_place *place;
		struct object_datum *o;
		int size;
		union {
			struct port_held h;
			port_v4 v[4];
		} u;
		port_v4 *to;
		if (k + 3 < n) port_fetch_pose(header[list[k + 3]].datum);
		if (k + 1 < n && !late && !PORT_POSE_PLACE(list[k + 1])->state)
		{
			o = header[list[k + 1]].datum;
			port_fetch_start((byte *)o + o->object.node_matrices.offset);
		}
		i = list[k];
		o = header[i].datum;
		place = PORT_POSE_PLACE(i);
		if (port_pose_slot[i] && place->identifier == header[i].identifier)
			size = place->size; /* an object keeps the size it was made with */
		else
		{
			size = o->object.node_matrices.size;
			if (o->object.node_matrices.offset <= 0 || size <= 0) continue;
		}
		if (port_pose_count == PORT_POSES || used + size + 63 > PORT_POSE_BYTES)
		{
			port_pose_skipped++;
			continue;
		}
		if (!port_pose_slot[i] || place->identifier != header[i].identifier || place->size != size)
		{
			if (port_pose_top + (size + 63 & ~63) > PORT_POSE_BYTES ||
				port_pose_places == PORT_POSES) /* full of places of objects long gone: begin again. All of them fit, see above */
			{
				port_pose_clear();
				port_pose_top = port_pose_places = 0;
				port_pose_count = 0;
				used = 0;
				goto again;
			}
			place = &port_pose_place[port_pose_slot[i] = ++port_pose_places];
			place->identifier = header[i].identifier;
			place->size = size;
			place->piece = port_pose_top >> 6;
			place->state = 0;
			place->half = 0;
			port_pose_top += size + 63 & ~63;
		}
		if (place->state & PORT_POSE_SAVED)
			place->half ^= 1;
		else if (!place->state && !late)
			port_stream(port_pose_store[place->half] + (place->piece << 6), (byte *)o + o->object.node_matrices.offset, size, 0);
		if (late && !place->state)
			place->state = PORT_POSE_LATE;
		else if (place->state != PORT_POSE_LATE)
			place->state = PORT_POSE_STILL; /* this half holds the present pose until something places the bones again (whoever does sets 0) */
		to = (port_v4 *)&port_held[port_pose_count];
		port_held_applied[port_pose_count++] = 0;
		u.h.index = ((long)header[i].identifier << 16) | i;
		u.h.parent = o->object.parent_object_index;
		u.h.offset = place->piece << 6;
		u.h.size = size;
		u.h.half = place->half;
		u.h.position = o->object.position;
		u.h.center = o->object.bounding_sphere_center;
		u.h.forward = o->object.forward;
		u.h.up = o->object.up;
		__builtin_nontemporal_store(u.v[0], to);
		__builtin_nontemporal_store(u.v[1], to + 1);
		__builtin_nontemporal_store(u.v[2], to + 2);
		__builtin_nontemporal_store(u.v[3], to + 3);
		used += (size + 63) & ~63;
	}
	port_pose_used = used;
	__asm__ volatile("sfence");
}
static __inline struct object_datum *port_pose_object(struct port_held const *p)
{
	struct object_header_datum *header = &PORT_HEADERS[p->index & 0xffff];
	return header->identifier == (short)(p->index >> 16) ? header->datum : 0;
}
static void port_mix(float *out, float const *a, float const *b, int n, float t)
{
	int i;
	for (i = 0; i < n; i++) out[i] = a[i] + (b[i] - a[i]) * t;
}
static void port_mix_direction(float *out, float const *a, float const *b, float t)
{
	float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
	if (d < .3f)
	{ /* turned too far to say which way */
		out[0] = b[0];
		out[1] = b[1];
		out[2] = b[2];
		return;
	}
	port_mix(out, a, b, 3, t);
	if (d < .995f)
	{
		d = 1.f / __builtin_sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
		out[0] *= d;
		out[1] *= d;
		out[2] *= d;
	}
}
/* puts an object's bones between the two poses; the present one is kept in the other half. 0: they are too far apart (or nothing moved),
   nothing is changed */
enum {
	PORT_HELD_PLACED = 1,
	PORT_HELD_BONES = 2
}; /* port_held_applied: position and directions, bones are in between and have to be put back */
/* to: where they go, 0: into the object */
static int port_place_bones(int i, struct object_datum *o, int rests, float alpha, real_matrix4x3 *to)
{
	struct port_held *p = &port_held[i];
	struct port_pose_place *place = PORT_POSE_PLACE(p->index);
	real_matrix4x3 *a, *b, *s;
	float dx, dy, dz;
	port_v4 t = { alpha, alpha, alpha, alpha };
	int k;
	if (place->state == PORT_POSE_LATE) port_pose_fill(p->index & 0xffff, place);
	a = (real_matrix4x3 *)(port_pose_store[p->half] + p->offset);
	s = (real_matrix4x3 *)(port_pose_store[p->half ^ 1] + p->offset);
	b = (real_matrix4x3 *)((byte *)o + o->object.node_matrices.offset);
	if (rests && (place->state == PORT_POSE_STILL || port_same_bytes(a, b, p->size)))
	{ /* did not move */
		place->state = PORT_POSE_STILL;
		return 0;
	}
	dx = b->position.x - a->position.x;
	dy = b->position.y - a->position.y;
	dz = b->position.z - a->position.z;
	if (dx * dx + dy * dy + dz * dz > 25.f) return 0; /* put somewhere else */
	port_stream(s, b, p->size, a);
	place->state = PORT_POSE_SAVED;
	if (!to)
	{
		to = b;
		port_held_applied[i] |= PORT_HELD_BONES;
	}
	for (k = p->size / sizeof(real_matrix4x3); k-- > 0; a++, b++, to++) /* four at a time; b still holds the present pose */
	{
		float const *x = &a->scale;
		float *y = &b->scale;
		port_v4 a0 = *(port_u4 const *)x, a1 = *(port_u4 const *)(x + 4), a2 = *(port_u4 const *)(x + 8), b0 = *(port_u4 *)y,
				b1 = *(port_u4 *)(y + 4), b2 = *(port_u4 *)(y + 8);
		port_v4 q0 = a0 * b0, q1 = a1 * b1, q2 = a2 * b2;
		float d0 = q0[1] + q0[2] + q0[3], d1 = q1[0] + q1[1] + q1[2], d2 = q1[3] + q2[0] + q2[1], last = x[12] + (y[12] - x[12]) * alpha;
		if (d0 >= .995f && d1 >= .995f && d2 >= .995f)
		{
			float *z = &to->scale;
			*(port_u4 *)z = a0 + (b0 - a0) * t;
			*(port_u4 *)(z + 4) = a1 + (b1 - a1) * t;
			*(port_u4 *)(z + 8) = a2 + (b2 - a2) * t;
			z[12] = last;
		}
		else
		{
			real_matrix4x3 n = *b;
			to->scale = a->scale + (n.scale - a->scale) * alpha;
			port_mix_direction(&to->forward.i, &a->forward.i, &n.forward.i, alpha);
			port_mix_direction(&to->left.i, &a->left.i, &n.left.i, alpha);
			port_mix_direction(&to->up.i, &a->up.i, &n.up.i, alpha);
			port_mix(&to->position.x, &a->position.x, &n.position.x, 3, alpha);
		}
	}
	return 1;
}
/* somebody asks for the bones of an object while a picture is made */
static short still_store_at[PORT_POSES];
static __attribute__((noinline)) real_matrix4x3 *still_bones_at(unsigned long slot)
{
	int i = still_held[slot], w = slot >> 5, done;
	unsigned long bit = 1ul << (slot & 31);
	struct object_datum *o = port_pose_object(&port_held[i]);
	if (!o) return 0;
	if (still_waiting[w] & bit)
	{
		real_matrix4x3 *to = still_store_top + port_held[i].size <= STILL_STORE ? (real_matrix4x3 *)(still_store + still_store_top) : 0;
		still_waiting[w] &= ~bit;
		done = port_place_bones(i, o, !(port_held_applied[i] & PORT_HELD_PLACED), port_alpha, to);
		__asm__ volatile("sfence");
		if (!done || !to) return 0;
		still_store_at[i] = still_store_top >> 6;
		still_store_top += port_held[i].size + 63 & ~63;
		still_mixed[w] |= bit;
	}
	return (real_matrix4x3 *)(still_store + (still_store_at[i] << 6));
}
static __attribute__((noinline)) void still_settle(unsigned long slot)
{
	int i = still_held[slot];
	struct object_datum *o = port_pose_object(&port_held[i]);
	still_mixed[slot >> 5] &= ~(1ul << (slot & 31));
	if (!o) return;
	memcpy((byte *)o + o->object.node_matrices.offset, still_store + (still_store_at[i] << 6), port_held[i].size);
	port_held_applied[i] |= PORT_HELD_BONES;
}
/* position, centre and directions as before the step, bit for bit, and no minus zero among them (mixing would make a plus zero of it) */
static __inline int port_held_rests(struct port_held const *p, struct object_datum const *o)
{
	unsigned long const *h = (unsigned long const *)&p->position, *c = (unsigned long const *)&o->object.position,
						*m = (unsigned long const *)&o->object.bounding_sphere_center, *f = (unsigned long const *)&o->object.forward;
	int k;
	if ((h[0] ^ c[0]) | (h[1] ^ c[1]) | (h[2] ^ c[2]) | (h[3] ^ m[0]) | (h[4] ^ m[1]) | (h[5] ^ m[2]) | (h[6] ^ f[0]) | (h[7] ^ f[1]) |
		(h[8] ^ f[2]) | (h[9] ^ f[3]) | (h[10] ^ f[4]) | (h[11] ^ f[5]))
		return 0;
	for (k = 0; k < 12; k++)
		if (h[k] == 0x80000000ul) return 0;
	return 1;
}
void port_between_ticks(float alpha)
{
	static long step = NONE, loaded;
	static float last;
	int i, lazy = STILL_ON(STILL_BONES);
	extern long port_state_loaded;
	if (loaded != port_state_loaded)
	{ /* back to a checkpoint: what was kept before it is of another time */
		loaded = port_state_loaded;
		port_pose_count = 0;
	}
	if (step != game_time_get())
		step = game_time_get();
	else if (alpha < last)
		alpha = 1.f; /* system link: no new step came in time. Things stand still then, and do not go back */
	last = alpha;
	if (!PORT_BETWEEN || alpha > .999f || alpha < 0.f)
	{
		port_alpha = 1.f;
		return;
	}
	port_alpha = alpha;
	port_pose_applied = 1;
	for (i = 0; i < 6 && i < port_pose_count; i++) port_fetch_start(&port_held[i]);
	for (i = 0; i < 3 && i < port_pose_count; i++)
	{
		struct object_header_datum *h = &PORT_HEADERS[port_held[i].index & 0xffff];
		if (h->datum) port_fetch_pose(h->datum);
	}
	for (i = 0; i < port_pose_count; i++)
	{
		struct port_held *p = &port_held[i];
		struct object_datum *o;
		struct port_pose_place *place;
		real_matrix4x3 const *a, *b;
		float dx, dy, dz;
		struct port_held_now *now = &port_held_now[i];
		int same, wait;
		if (i + 6 < port_pose_count)
		{
			PORT_NEAR(p + 6);
			PORT_NEAR((char *)(p + 6) + 32);
		}
		if (i + 5 < port_pose_count) PORT_NEAR(&PORT_HEADERS[p[5].index & 0xffff]);
		if (i + 3 < port_pose_count)
		{
			o = PORT_HEADERS[p[3].index & 0xffff].datum;
			if (o) port_fetch_pose(o);
		}
		if (i + 1 < port_pose_count)
		{
			o = PORT_HEADERS[p[1].index & 0xffff].datum;
			if (!lazy)
			{
				port_fetch_start(port_pose_store[p[1].half] + p[1].offset);
				if (o) port_fetch_start((byte *)o + o->object.node_matrices.offset);
			}
			else if (p[1].parent == NONE)
			{
				a = (real_matrix4x3 const *)(port_pose_store[p[1].half] + p[1].offset);
				PORT_NEAR(&a->position);
				if (o)
				{
					b = (real_matrix4x3 const *)((byte *)o + o->object.node_matrices.offset);
					PORT_NEAR(&b->position);
					PORT_NEAR(&b->position.z);
				}
			}
		}
		port_held_applied[i] = 0;
		o = port_pose_object(p);
		if (!o) continue;
		place = PORT_POSE_PLACE(p->index);
		same = port_same_bytes(&p->position, &o->object.position, sizeof p->position);
		if (same && place->state & (PORT_POSE_STILL | PORT_POSE_LATE)) continue; /* did not move */
		if (place->state == PORT_POSE_LATE) port_pose_fill(p->index & 0xffff, place);
		wait = lazy && (p->parent == o->object.parent_object_index || !same);
		if (same && !(wait && port_held_rests(p, o)))
		{
			if (port_same_bytes(port_pose_store[p->half] + p->offset, (byte *)o + o->object.node_matrices.offset, p->size))
			{
				place->state = PORT_POSE_STILL;
				continue;
			}
			same = 0;
		}
		if (!same)
		{
			a = (real_matrix4x3 const *)(port_pose_store[p->half] + p->offset);
			b = (real_matrix4x3 const *)((byte *)o + o->object.node_matrices.offset);
			dx = b->position.x - a->position.x;
			dy = b->position.y - a->position.y;
			dz = b->position.z - a->position.z;
			if (dx * dx + dy * dy + dz * dz > 25.f) continue; /* put somewhere else */
			PORT_NEAR(now + 2);
			PORT_NEAR(now + 3);
			port_held_applied[i] = PORT_HELD_PLACED;
			now->position = o->object.position;
			now->center = o->object.bounding_sphere_center;
			now->forward = o->object.forward;
			now->up = o->object.up;
			port_mix(&o->object.bounding_sphere_center.x, &p->center.x, &now->center.x, 3, alpha);
			if (p->parent == o->object.parent_object_index)
			{
				port_mix(&o->object.position.x, &p->position.x, &now->position.x, 3, alpha);
				port_mix_direction(&o->object.forward.i, &p->forward.i, &now->forward.i, alpha);
				port_mix_direction(&o->object.up.i, &p->up.i, &now->up.i, alpha);
			}
		}
		if (wait)
		{
			unsigned long slot = (unsigned long)p->index & 0xffff;
			still_held[slot] = i;
			still_waiting[slot >> 5] |= 1ul << (slot & 31);
			still_any = 1;
		}
		else
			port_place_bones(i, o, 0, alpha, 0);
	}
	__asm__ volatile("sfence");
}
void port_after_drawing(void)
{
	int i, k, n = 0;
	short list[PORT_POSES];
	if (!port_pose_applied) return;
	port_pose_applied = 0;
	if (still_any)
	{
		memset(still_waiting, 0, sizeof still_waiting);
		memset(still_mixed, 0, sizeof still_mixed);
		still_any = still_store_top = 0;
	}
	for (i = 0; i < port_pose_count; i++)
		if (port_held_applied[i]) list[n++] = i;
	for (k = 0; k < n && k < 3; k++) port_fetch_start(&port_held[list[k]]);
	for (k = 0; k < n; k++)
	{
		struct port_held *p;
		struct object_datum *o;
		struct port_held_now *now;
		char *d;
		char const *s;
		int size, what;
		if (k + 4 < n)
		{
			p = &port_held[list[k + 4]];
			PORT_NEAR(p);
			PORT_NEAR((char *)p + 32);
		}
		if (k + 3 < n)
		{
			p = &port_held[list[k + 3]];
			now = &port_held_now[list[k + 3]];
			PORT_NEAR(now);
			PORT_NEAR((char *)now + 32);
			PORT_NEAR(&PORT_HEADERS[p->index & 0xffff]);
		}
		if (k + 2 < n)
		{
			o = PORT_HEADERS[port_held[list[k + 2]].index & 0xffff].datum;
			if (o) port_fetch_pose(o);
		}
		if (k + 1 < n && port_held_applied[list[k + 1]] & PORT_HELD_BONES)
		{
			p = &port_held[list[k + 1]];
			o = PORT_HEADERS[p->index & 0xffff].datum;
			port_fetch_start(port_pose_store[p->half ^ 1] + p->offset);
			if (o) port_fetch_start((byte *)o + o->object.node_matrices.offset);
		}
		i = list[k];
		what = port_held_applied[i];
		port_held_applied[i] = 0;
		p = &port_held[i];
		now = &port_held_now[i];
		if (!(o = port_pose_object(p))) continue;
		if (what & PORT_HELD_BONES)
		{
			d = (char *)o + o->object.node_matrices.offset;
			s = (char const *)port_pose_store[p->half ^ 1] + p->offset;
			size = p->size;
			for (; size >= 32; size -= 32, d += 32, s += 32)
			{
				port_v4 x = *(port_v4 const *)s, y = *(port_v4 const *)(s + 16);
				PORT_NEAR(s + 128);
				PORT_NEAR(d + 128);
				*(port_u4 *)d = x;
				*(port_u4 *)(d + 16) = y;
			}
			for (; size > 0; size -= 4, d += 4, s += 4) *(long *)d = *(long const *)s;
		}
		if (!(what & PORT_HELD_PLACED)) continue;
		o->object.bounding_sphere_center = now->center;
		if (p->parent == o->object.parent_object_index)
		{
			o->object.position = now->position;
			o->object.forward = now->forward;
			o->object.up = now->up;
		}
	}
}
/* the last 128 drawn frames: where the camera was, the tick, the moment between ticks (read over the live link) */
struct {
	real_point3d camera;
	real_vector3d forward;
	long tick;
	float alpha;
} port_trace_ring[128];
int port_trace_at;
void port_trace(void const *camera, void const *forward)
{
	int i = port_trace_at++ & 127;
	port_trace_ring[i].camera = *(real_point3d *)camera;
	port_trace_ring[i].forward = *(real_vector3d *)forward;
	port_trace_ring[i].tick = game_time_get();
	port_trace_ring[i].alpha = port_alpha;
}

unsigned long *port_sound_seed(void)
{
	static unsigned long seed = 0x1234567;
	return &seed;
}
/* one number for where everything is and how the characters are: the same in two runs as long as the game is */
unsigned long port_state_sum(void)
{
	struct object_header_datum *header = (struct object_header_datum *)object_header_data->data;
	int i, k;
	unsigned long h = game_time_get();
	for (i = 0; i < object_header_data->count; i++, header++)
	{
		struct object_datum *o = header->datum;
		unsigned long const *w;
		char const *next = (char const *)header[5].datum;
		PORT_NEAR(header + 16);
		PORT_NEAR(next + 0xc);
		PORT_NEAR(next + 0x17);
		PORT_NEAR(next + 0x90);
		PORT_NEAR(next + 0x97);
		if (!header->identifier || !o) continue;
		for (w = (unsigned long const *)&o->object.position, k = 0; k < 3; k++) h = (h ^ w[k]) * 16777619;
		for (w = (unsigned long const *)&o->object.body_vitality, k = 0; k < 2; k++) h = (h ^ w[k]) * 16777619;
	}
	return h;
}
#ifdef BENCH_TRACE
/* which part of a tick differs first between two runs: random state and a sum over all moving things after each part */
enum { TRACE_ROWS = 40, TRACE_FROM = 1300 };
__attribute__((used)) struct {
	unsigned long seed[10], units[10], rest[10];
} port_tick_trace[TRACE_ROWS];
extern int port_bench_rows;
extern struct data_array *actor_data;
__attribute__((used)) struct {
	unsigned short id, actor;
	unsigned char part[2][30];
} port_unit_trace[TRACE_ROWS][40];
__attribute__((used)) int port_trace_sizes[2];
static unsigned long trace_sum(unsigned long h, void const *p, int n)
{
	unsigned long const *w = p;
	while (n-- > 0) h = (h ^ *w++) * 16777619;
	return h;
}
void port_bench_mark(int k)
{
	int row = game_time_get() - TRACE_FROM, i, u = 0;
	struct object_header_datum *header = (struct object_header_datum *)object_header_data->data;
	unsigned long a = 1, b = 1;
	if (!port_opt[O_test_fixed_step] || row < 0 || row >= TRACE_ROWS) return;
	for (i = 0; i < object_header_data->count; i++, header++)
	{
		struct object_datum *o = header->datum;
		unsigned long h;
		if (!header->identifier || !o) continue;
		h = trace_sum(i + 1, &o->object.position, 15);
		h = trace_sum(h, &o->object.body_vitality, 2);
		if (FLAG(header->type) & _object_mask_unit)
		{
			struct unit_datum *w = (struct unit_datum *)o;
			h = trace_sum(h, &w->unit.aiming_vector, 3);
			h = trace_sum(h, &w->unit.throttle, 3);
			h = trace_sum(h, &w->unit.control_flags, 1);
			a = a * 31 + h;
			if (k == 2 && u < 40)
			{
				int c, side;
				port_unit_trace[row][u].id = i;
				port_unit_trace[row][u].actor = w->unit.actor_index;
				for (side = 0; side < 2; side++)
				{
					byte *q = side
						? w->unit.actor_index == NONE ? NULL : (byte *)actor_data->data + (w->unit.actor_index & 65535) * actor_data->size
						: (byte *)w;
					int size = side ? actor_data->size : header->data_size;
					port_trace_sizes[side] = size > port_trace_sizes[side] ? size : port_trace_sizes[side];
					for (c = 0; q && c < 30; c++)
					{
						int from = c * 64, n = size - from;
						unsigned long s;
						if (n <= 0) break;
						if (n > 64) n = 64;
						s = trace_sum(1, q + from, n / 4);
						port_unit_trace[row][u].part[side][c] = s ^ s >> 8 ^ s >> 16 ^ s >> 24;
					}
				}
				u++;
			}
		}
		else
			b = b * 31 + h;
	}
	port_tick_trace[row].seed[k] = get_random_seed();
	port_tick_trace[row].units[k] = a;
	port_tick_trace[row].rest[k] = b;
}
#endif
