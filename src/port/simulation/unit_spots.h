/* where the head and the middle of a unit are. Every character asks this for everybody it knows, in every step: the game looks the marker up by its name, makes a matrix from the marker's
   rotation and multiplies whole matrices, and only the position is used. The place on the bone is the same for all units of a kind: kept here. The sums are those of matrix4x3_multiply, in the
   same order. Nothing about a single unit is kept. (Included in units.c) */
#define SPOTS_ON port_opt[O_unit_spots]
enum { UNIT_SPOT_HEAD, UNIT_SPOT_MIDDLE, UNIT_SPOT_KINDS, UNIT_SPOT_UNITS = 32, UNIT_SPOT_PLACES = 4, UNIT_SPOT_KNOWN = 1, UNIT_SPOT_OTHER };
static struct unit_spot { long definition_index; byte kind, count, pad[2]; struct { byte region, permutation, node, pad; float at[3]; } places[UNIT_SPOT_PLACES]; } unit_spots[UNIT_SPOT_KINDS][UNIT_SPOT_UNITS];
static int unit_spot_tags; extern int port_tags_changed; extern short model_find_marker(long model_index, char const *name);
static char const *const unit_spot_names[UNIT_SPOT_KINDS] = { "head", "body" };
typedef float unit_spot_v __attribute__((vector_size(16))); typedef float unit_spot_h __attribute__((vector_size(8), aligned(4), may_alias));
/* x, 0, y, z: in the pieces they were written in */
static __forceinline unit_spot_v unit_spot_read(float const *p) { unit_spot_v r; __asm__("movss %1, %0\n\tmovhps %2, %0" : "=&x"(r) : "m"(p[0]), "m"(*(unit_spot_h const *)(p + 1))); return r; }
static __forceinline void unit_spot_write(float *p, unit_spot_v v) { __asm__("movss %2, %0\n\tmovhps %2, %1" : "=m"(p[0]), "=m"(*(unit_spot_h *)(p + 1)) : "x"(v)); }
static __forceinline unit_spot_v unit_spot_one(float const *p) { unit_spot_v r; __asm__("movss %1, %0\n\tshufps $0, %0, %0" : "=x"(r) : "m"(*p)); return r; }

static __attribute__((noinline)) void unit_spot_new(struct unit_spot *s, long definition_index, int kind)
{
	long const model_index = object_definition_get(definition_index)->object.model.index; short const marker_index = model_find_marker(model_index, unit_spot_names[kind]); int i;

	memset(s, 0, sizeof *s); s->definition_index = definition_index; s->kind = UNIT_SPOT_KNOWN;
	if (marker_index != NONE)
	{
		struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model_definition_get(model_index)->markers, marker_index, struct model_marker);

		if (marker->instances.count > UNIT_SPOT_PLACES) { s->kind = UNIT_SPOT_OTHER; return; }
		s->count = marker->instances.count;
		for (i = 0; i < s->count; i++)
		{
			struct model_marker_instance const *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, i, struct model_marker_instance);

			s->places[i].region = instance->region_index; s->places[i].permutation = instance->permutation_index; s->places[i].node = instance->node_index;
			memcpy(s->places[i].at, &instance->translation, 12);
		}
	}
}
/* where this kind of unit is noted, or is to be noted: by its number, and with O_many_bodies the next free place if another kind has that one (before, two kinds of units in one fight could throw each other out again and again) */
static __attribute__((noinline)) struct unit_spot *unit_spot_at(long definition_index, int kind)
{
	int const first = definition_index & UNIT_SPOT_UNITS - 1; int i;

	if (port_opt[O_many_bodies] & 8 && unit_spot_tags == port_tags_changed) for (i = 0; i < UNIT_SPOT_UNITS; i++)
	{
		struct unit_spot *s = &unit_spots[kind][(first + i) & UNIT_SPOT_UNITS - 1];

		if (!s->kind || s->definition_index == definition_index) return s;
	}
	return &unit_spots[kind][first];
}
static __attribute__((noinline)) void unit_spot(long unit_index, int kind, real_point3d *position)
{
	struct object_marker marker;

	if (SPOTS_ON)
	{
		struct object_datum const *object = object_get(unit_index); struct unit_spot *s = unit_spot_at(object->definition_index, kind); int i;

		if (unit_spot_tags != port_tags_changed) { memset(unit_spots, 0, sizeof unit_spots); unit_spot_tags = port_tags_changed; }
		if (!s->kind || s->definition_index != object->definition_index) unit_spot_new(s, object->definition_index, kind);
		if (s->kind == UNIT_SPOT_KNOWN)
		{
			real_matrix4x3 const *m = object_get_node_matrices(unit_index);

			for (i = 0; i < s->count; i++)
			{
				float const *at = s->places[i].at;

				if (object->object.region_permutations[s->places[i].region] != s->places[i].permutation) continue;
				m += s->places[i].node;
				unit_spot_write(&position->x, (unit_spot_read(&m->forward.i) * unit_spot_one(&at[0]) + unit_spot_read(&m->left.i) * unit_spot_one(&at[1]) + unit_spot_read(&m->up.i) * unit_spot_one(&at[2])) *
					unit_spot_one(&m->scale) + unit_spot_read(&m->position.x));
				return;
			}
			*position = m->position;		/* as object_get_marker_by_name when there is none */
			return;
		}
	}
	object_get_marker_by_name(unit_index, unit_spot_names[kind], &marker, 1);
	*position = marker.matrix.position;
}
