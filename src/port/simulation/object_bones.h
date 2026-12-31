/* placing the bones of an object: the same sums in the same order as matrix4x3_from_orientation, matrix4x3_multiply and the others (matrix_math.c), without writing the steps in between to memory. (Included in objects.c)
   A vector is held as x, 0, y, z: read and written in the same pieces (4 and 8 bytes) as matrix4x3_multiply does, so that what was just written can be read back at once */
typedef float objects_v __attribute__((vector_size(16))); typedef float objects_u __attribute__((vector_size(16), aligned(4), may_alias)); typedef float objects_h __attribute__((vector_size(8), aligned(4), may_alias));
#define OBJECTS_INLINE static __inline __attribute__((always_inline))
#define OBJECTS_ALL(v, k) __builtin_shufflevector(v, v, k, k, k, k)
OBJECTS_INLINE objects_v objects_read(void const *from) { float const *p = from; objects_v r; __asm__("movss %1, %0\n\tmovhps %2, %0" : "=&x"(r) : "m"(p[0]), "m"(*(objects_h const *)(p + 1))); return r; }
OBJECTS_INLINE void objects_write(float *p, objects_v v) { __asm__("movss %2, %0\n\tmovhps %2, %1" : "=m"(p[0]), "=m"(*(objects_h *)(p + 1)) : "x"(v)); }
OBJECTS_INLINE objects_v objects_one(float const *p) { objects_v r; __asm__("movss %1, %0\n\tshufps $0, %0, %0" : "=x"(r) : "m"(*p)); return r; }
/* the sign of every minus zero in v */
OBJECTS_INLINE objects_v objects_minus(objects_v v) { objects_v r = { 0.f, 0.f, 0.f, 0.f }; __asm__("cmpeqps %1, %0\n\tandps %1, %0" : "+x"(r) : "x"(v)); return r; }
OBJECTS_INLINE int objects_signs(objects_v a, objects_v b, objects_v c) { int r; __asm__("orps %2, %1\n\torps %3, %1\n\tmovmskps %1, %0" : "=r"(r), "+x"(a) : "x"(b), "x"(c)); return r; }
/* x, y, z along the three directions, as the position in matrix4x3_multiply */
#define OBJECTS_ALONG(F, L, U, x, y, z) ((F) * (x) + (L) * (y) + (U) * (z))
/* r = (a matrix that turns by F, L, U, moves by T and scales by *scale) * (the matrix of this orientation) */
OBJECTS_INLINE void objects_bone(real_matrix4x3 *r, objects_v F, objects_v L, objects_v U, objects_v T, float const *scale, real_orientation const *q)
{
	float const *o = &q->rotation.v.i; float *t = &r->scale;
	float n = o[0]*o[0] + o[1]*o[1] + o[2]*o[2] + o[3]*o[3], s = n != 0.f ? 2.f/n : 0.f;
	objects_v Q = *(objects_u const *)o, S = Q * (objects_v){ s, s, s, s }, P = Q * S, one = { 1.f, 1.f, 1.f, 1.f }, D, A, B, W, M;
	D = one - (__builtin_shufflevector(P, P, 1, 2, 0, 3) + __builtin_shufflevector(P, P, 2, 0, 1, 3));      /* forward.i, left.j, up.k */
	W = OBJECTS_ALL(Q, 3) * __builtin_shufflevector(S, S, 2, 0, 1, 3);                                        /* wz wx wy */
	P = __builtin_shufflevector(Q, Q, 0, 1, 0, 3) * __builtin_shufflevector(S, S, 1, 2, 2, 3);             /* xy yz xz */
	A = P + W; B = P - W;                                                                                  /* left.i up.j forward.k; forward.j left.k up.i */
	M = OBJECTS_ALONG(F, L, U, objects_one(o + 4), objects_one(o + 5), objects_one(o + 6)) * objects_one(scale) + T;
	n = *scale * o[7];
	objects_write(t + 1, OBJECTS_ALONG(F, L, U, OBJECTS_ALL(D, 0), OBJECTS_ALL(B, 0), OBJECTS_ALL(A, 2)));
	objects_write(t + 4, OBJECTS_ALONG(F, L, U, OBJECTS_ALL(A, 0), OBJECTS_ALL(D, 1), OBJECTS_ALL(B, 1)));
	objects_write(t + 7, OBJECTS_ALONG(F, L, U, OBJECTS_ALL(B, 2), OBJECTS_ALL(A, 1), OBJECTS_ALL(D, 2)));
	objects_write(t + 10, M); t[0] = n;
}
/* the first bone: where the object stands * how it is turned * its centre of mass * its origin * the first orientation. Multiplying with a matrix that only moves leaves the directions as they are
   (x*1 + y*0 + z*0 is x), except that a minus zero can become a plus zero: then, and in the rare cases (mirrored, a scaled parent), 0: the caller does it the long way */
static __inline int objects_root(real_matrix4x3 *root, struct object_datum const *o, struct object_definition const *d, real_matrix4x3 const *parent, real_orientation const *q)
{
	static float const one = 1.f; objects_v F, L, U, P = { 0.f, 0.f, 0.f, 0.f }, T;
	if (TEST_FLAG(o->object.flags, _object_mirrored_bit)) return 0;
	F = objects_read(&o->object.forward); U = objects_read(&o->object.up);
	L = __builtin_shufflevector(U, U, 2, 1, 3, 0) * __builtin_shufflevector(F, F, 3, 1, 0, 2) - __builtin_shufflevector(U, U, 3, 1, 0, 2) * __builtin_shufflevector(F, F, 2, 1, 3, 0);      /* up x forward */
	if (objects_signs(objects_minus(F), objects_minus(L), objects_minus(U))) return 0;
	if (d->object.physics.index != NONE)
	{
		real_point3d const *c = &physics_definition_get(d->object.physics.index)->center_of_mass; float x = -c->x, y = -c->y, z = -c->z;
		P = OBJECTS_ALONG(F, L, U, ((objects_v){ x, x, x, x }), ((objects_v){ y, y, y, y }), ((objects_v){ z, z, z, z })) + P;
	}
	P = OBJECTS_ALONG(F, L, U, objects_one(&d->object.origin_offset.x), objects_one(&d->object.origin_offset.y), objects_one(&d->object.origin_offset.z)) + P;
	if (parent)
	{
		objects_v G = objects_read(&parent->forward), M = objects_read(&parent->left), V = objects_read(&parent->up);
		if (parent->scale != 1.f || TEST_FLAG(object_get(o->object.parent_object_index)->object.flags, _object_mirrored_bit) || objects_signs(objects_minus(G), objects_minus(M), objects_minus(V))) return 0;
		T = OBJECTS_ALONG(G, M, V, objects_one(&o->object.position.x), objects_one(&o->object.position.y), objects_one(&o->object.position.z)) + objects_read(&parent->position);
		F = OBJECTS_ALONG(G, M, V, OBJECTS_ALL(F, 0), OBJECTS_ALL(F, 2), OBJECTS_ALL(F, 3));
		L = OBJECTS_ALONG(G, M, V, OBJECTS_ALL(L, 0), OBJECTS_ALL(L, 2), OBJECTS_ALL(L, 3));
		U = OBJECTS_ALONG(G, M, V, OBJECTS_ALL(U, 0), OBJECTS_ALL(U, 2), OBJECTS_ALL(U, 3));
		T = OBJECTS_ALONG(G, M, V, OBJECTS_ALL(P, 0), OBJECTS_ALL(P, 2), OBJECTS_ALL(P, 3)) + T;
	}
	else T = P + objects_read(&o->object.position);
	objects_bone(root, F, L, U, T, &one, q);
	return 1;
}
extern int port_tags_changed;                      /* counts maps loaded and left (port/chip/corner_lists.c) */
/* a model's bones in the order object_compute_node_matrices visits them, each with its parent: two bytes instead of a line of the model for each */
enum { OBJECTS_ORDERS = 32 };
struct objects_order { struct model const *model; int tags; int count; struct { byte node, parent; } bone[MAXIMUM_NODES_PER_MODEL]; };
static struct objects_order objects_orders[OBJECTS_ORDERS];
/* where the order of this model is, or where it is to be written: its place by address, and with O_many_bodies the next free one if another model has that place. Which model has which place stands by itself:
   the orders are 140 bytes each */
static __attribute__((noinline)) struct objects_order *objects_order_at(struct model const *model)
{
	static struct model const *placed[OBJECTS_ORDERS]; static int placed_tags;
	unsigned long const k = (unsigned long)model, first = (k >> 2 ^ k >> 7 ^ k >> 12) & (OBJECTS_ORDERS - 1); int i;

	if (!(port_opt[O_many_bodies] & 1)) return &objects_orders[first];
	if (placed_tags != port_tags_changed) { memset(placed, 0, sizeof placed); placed_tags = port_tags_changed; }
	for (i = 0; i < OBJECTS_ORDERS; i++)
	{
		int const at = (first + i) & (OBJECTS_ORDERS - 1);

		if (!placed[at]) placed[at] = model;
		if (placed[at] == model) return &objects_orders[at];
	}
	return &objects_orders[first];
}
static struct objects_order const *objects_order_get(struct model const *model)
{
	struct objects_order *o = objects_order_at(model);
	if (o->model != model || o->tags != port_tags_changed)
	{
		int i = 0, n = 1; struct model_node const *nodes = (struct model_node const *)model->nodes.address;
		o->bone[0].node = 0; o->bone[0].parent = 0;
		for (; i < n; i++)
		{
			struct model_node const *node = &nodes[o->bone[i].node]; int k, next[2] = { node->next_sibling_node_index, node->first_child_node_index };
			for (k = 0; k < 2; k++) if (next[k] != NONE && n < MAXIMUM_NODES_PER_MODEL) { o->bone[n].node = next[k]; o->bone[n++].parent = nodes[next[k]].parent_node_index; }
		}
		o->count = n; o->tags = port_tags_changed; o->model = model;
	}
	return o;
}
static __inline void objects_bones(real_matrix4x3 *nodes, real_orientation const *q, struct model const *model)
{
	struct objects_order const *o = objects_order_get(model); int i, n = o->count;
	for (i = 1; i < n; i++)
	{
		real_matrix4x3 const *a = &nodes[o->bone[i].parent]; int k = o->bone[i].node;
		if (i + 3 < n) { char const *c = (char const *)&nodes[o->bone[i + 3].node]; PORT_FETCH(c); PORT_FETCH(c + 48); }
		objects_bone(&nodes[k], objects_read(&a->forward), objects_read(&a->left), objects_read(&a->up), objects_read(&a->position), &a->scale, &q[k]);
	}
}
