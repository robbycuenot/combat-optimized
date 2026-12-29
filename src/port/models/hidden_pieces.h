/* Option hidden_pieces: hidden_models.h asks for one flat disc in the solid part of the level that hides a whole model. Behind the crest of a hill or beside the corner of a wall there is
   none, but the model is often hidden all the same: one half by the hill, the other by the wall behind it. Here the model is a rectangle across the way and not a circle, and where no single
   flat piece hides it, it is cut in two, and each half may be hidden at another distance, and so on. The proof for each piece is that of hidden_models.h: the eye is in the open, so every line
   from it to the model goes through a drawn wall before it comes to the flat piece in solid. The same walls are not counted on, and the same models are not asked about.
   A line to a corner or through the middle of a piece that meets nothing solid ends the search at once: that is the case for nearly all models in plain view.
   A proof is good as long as the eye stays in a small ball and the model in its box. */
#pragma once
#ifndef HIDDEN_PIECES
#define HIDDEN_PIECES port_opt[O_hidden_pieces]
#endif
enum { PIECE_KEPT = 96, PIECE_WORK = 1000, PIECE_ONE = 600, PIECE_DEEP = 4, PIECE_BONES = 32, PIECE_BOXES = 512, PIECE_CORNERS = 300 };
#define PIECE_NEAR .08f		/* the smaller ball around the eye: more is hidden from it, but the proof is soon over when the player walks */
struct piece_kept { long object; unsigned long at_rest; float ball, eye[3], way[3], low[3], high[3]; unsigned long asked; };	/* at_rest: a sum over the bones of scenery, 0 for other models; the box: along two directions across the way and along it, from the eye */
static struct piece_kept piece_kept[PIECE_KEPT];
/* with the numbers of hidden_proofs. place: 1 + where in piece_kept; near: the smaller ball is to be tried, if the player stands; again: not to be tried before this time on the clock piece_clock[late] */
static unsigned char piece_place[HIDDEN_TABLE], piece_wait[HIDDEN_TABLE], piece_near[HIDDEN_TABLE], piece_late[HIDDEN_TABLE]; static unsigned long piece_again[HIDDEN_TABLE];
static struct collision_bsp const *piece_bsp; static int piece_tags;
static struct { unsigned long frame; int work, corners, still; float eye[3]; } piece_view;
static unsigned long piece_clock[2];	/* pictures; pictures in which the eye moved: what stands is not asked again while the player stands too */
/* around what follows each bone, in the bone's space; 512 and 16 to a unit. piece_lists (models.c): which of them belong to a list of parts */
#define PIECE_MIDDLE (1.f / 512.f)
#define PIECE_HALF (1.f / 16.f)
static struct piece_box { short middle[3]; unsigned char half[3], bone; } piece_box[PIECE_BOXES]; static int piece_boxes_used, piece_boxes_full;
static struct { int list, part, corner; float low[PIECE_BONES][3], high[PIECE_BONES][3]; } piece_job = { NONE };
__attribute__((used)) unsigned long piece_stats[8];	/* asked for, left out, tried, found, nodes, boxes found, no work left */

struct piece_way { float e[3], d[3], a[3], b[3], ball, near_, far_, end; int most, clear; };	/* from the eye along d, a and b across; near_, far_: the model's box along the way */

static void piece_across(float const *d, float *a, float *b)
{
	float h;

	if (d[2]<.9f && d[2]>-.9f) { h = 1.f / square_root(d[0]*d[0] + d[1]*d[1]); a[0] = -d[1]*h; a[1] = d[0]*h; a[2] = 0.f; }
	else { h = 1.f / square_root(d[1]*d[1] + d[2]*d[2]); a[0] = 0.f; a[1] = -d[2]*h; a[2] = d[1]*h; }
	b[0] = d[1]*a[2] - d[2]*a[1]; b[1] = d[2]*a[0] - d[0]*a[2]; b[2] = d[0]*a[1] - d[1]*a[0];
}

static void piece_list_new(int list) { piece_lists[list].count = 0; if (piece_job.list==list) piece_job.list = NONE; }

/* the boxes of a model's bones, some corners at a time */
static __attribute__((noinline)) void piece_box_some(int list, struct model const *model)
{
	struct port_parts const *parts = &port_part_lists[list]; int count = parts->count[0] + parts->count[1] + parts->count[2], x, b, first;

	if (piece_job.list==NONE) { piece_job.list = list; piece_job.part = piece_job.corner = 0; for (b = 0; b<PIECE_BONES; b++) for (x = 0; x<3; x++) { piece_job.low[b][x] = 1e9f; piece_job.high[b][x] = -1e9f; } }
	if (piece_job.list!=list) return;
	while (piece_job.part<count)
	{
		struct model_geometry_part const *part = parts->first[piece_job.part].part; unsigned short const *index; char const *corners; int step = SLIM_SIZE(&part->vertex_buffer); long all = part->triangle_buffer.count + 2;

		if (part->triangle_buffer.type!=_triangle_buffer_type_precompiled_strip || part->vertex_buffer.type!=_rasterizer_vertex_type_model_compressed || !part->triangle_buffer.hardware_format || !part->vertex_buffer.hardware_format) goto never;
		index = (unsigned short const *)(((unsigned long const *)part->triangle_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		corners = (char const *)(((unsigned long const *)part->vertex_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		for (; piece_job.corner<all; piece_job.corner++)
		{
			char const *v = corners + step*index[piece_job.corner]; short weight = *(short const *)(v + step - 2); int k;

			if (piece_view.corners--<=0) return;
			if (weight<0) goto never;
			for (k = weight ? 0 : 1; k<=(weight!=32767); k++)	/* one that follows two bones is between its two places: it counts for both */
			{
				real_point3d at;

				b = ((unsigned char const *)v)[step - 4 + k];
				if (b % 3 || (b /= 3)>=PIECE_BONES || b>=model->nodes.count) goto never;
				matrix4x3_transform_point(&TAG_BLOCK_GET_ELEMENT(&model->nodes, b, struct model_node)->runtime_default_inverse_matrix, (real_point3d const *)v, &at);
				for (x = 0; x<3; x++) { float t = (&at.x)[x]; if (!(t>-60.f && t<60.f)) goto never; if (t<piece_job.low[b][x]) piece_job.low[b][x] = t; if (t>piece_job.high[b][x]) piece_job.high[b][x] = t; }
			}
		}
		piece_job.part++; piece_job.corner = 0;
	}
	first = piece_boxes_used;
	for (b = 0; b<PIECE_BONES; b++)
	{
		struct piece_box *box = &piece_box[piece_boxes_used];

		if (piece_job.low[b][0]>piece_job.high[b][0]) continue;
		if (piece_boxes_used==PIECE_BOXES) { piece_boxes_used = first; piece_boxes_full = TRUE; goto never; }
		for (x = 0; x<3; x++)
		{
			float low = piece_job.low[b][x], high = piece_job.high[b][x], half; int size;

			box->middle[x] = (short)((low + high)*(.5f / PIECE_MIDDLE));
			half = MAX(high - box->middle[x]*PIECE_MIDDLE, box->middle[x]*PIECE_MIDDLE - low); size = (int)(half*(1.001f / PIECE_HALF) + 1.02f);
			if (size>255) { piece_boxes_used = first; goto never; }
			box->half[x] = size;
		}
		box->bone = b; piece_boxes_used++;
	}
	if (first==piece_boxes_used) goto never;
	piece_lists[list].first = first; piece_lists[list].count = piece_boxes_used - first; piece_job.list = NONE; piece_stats[5]++;
	return;
never:
	piece_lists[list].count = -1; piece_job.list = NONE;
}

/* how far the model reaches along three directions, from the eye */
static void piece_reach(int list, real_matrix4x3 const *nodes, float const *e, float const *a, float const *b, float const *d, float *low, float *high)
{
	struct piece_box const *box = &piece_box[piece_lists[list].first]; int i, x, count = piece_lists[list].count; float const *way[3];

	way[0] = a; way[1] = b; way[2] = d;
	for (x = 0; x<3; x++) { low[x] = 1e30f; high[x] = -1e30f; }
	for (i = 0; i<count; i++, box++)
	{
		real_matrix4x3 const *m = &nodes[box->bone]; float half[3], c[3], at[3], scale = __builtin_fabsf(m->scale);

		for (x = 0; x<3; x++) { c[x] = box->middle[x]*(PIECE_MIDDLE*m->scale); half[x] = box->half[x]*(PIECE_HALF*scale); }
		for (x = 0; x<3; x++) at[x] = (&m->position.x)[x] - e[x] + (&m->forward.i)[x]*c[0] + (&m->left.i)[x]*c[1] + (&m->up.i)[x]*c[2];
		for (x = 0; x<3; x++)
		{
			float const *v = way[x]; float middle = at[0]*v[0] + at[1]*v[1] + at[2]*v[2], r;

			r = __builtin_fabsf(m->forward.i*v[0] + m->forward.j*v[1] + m->forward.k*v[2])*half[0] + __builtin_fabsf(m->left.i*v[0] + m->left.j*v[1] + m->left.k*v[2])*half[1] + __builtin_fabsf(m->up.i*v[0] + m->up.j*v[1] + m->up.k*v[2])*half[2];
			if (!(middle - r>=low[x])) low[x] = middle - r;
			if (!(middle + r<=high[x])) high[x] = middle + r;
		}
	}
}

/* bones that did not move give the same sum */
static unsigned long piece_sum(real_matrix4x3 const *nodes, int n)
{
	unsigned long const *word = (unsigned long const *)nodes; unsigned long sum = 1; int i;

	for (i = n*(int)(sizeof *nodes / 4); --i>=0; ) sum = (sum << 5 | sum >> 27) + *word++;
	return sum | 1;
}

/* the line through the point u, o of the model's rectangle: how much of it is in solid (hidden_stretch); returns the number of stretches */
static int piece_line(struct piece_way const *w, float u, float o, float *v)
{
	float one = 2.f / (w->near_ + w->far_); int k, before = hidden_visited;

	for (k = 0; k<3; k++) v[k] = w->d[k] + (w->a[k]*u + w->b[k]*o)*one;
	hidden_stretches = 0; hidden_visited = 0; hidden_line(0, w->e, v, w->ball, w->end, 0); k = hidden_visited; hidden_visited += before;
	return k>HIDDEN_ONE ? 0 : hidden_stretches;
}

/* is the flat piece at t in solid that everything between the ball around the eye and the piece r of the model's rectangle goes through? */
static int piece_solid(struct piece_way const *w, float const *r, float t)
{
	float least = (t - w->ball) / (w->far_ - w->ball), most = (t + w->ball) / (w->near_ + w->ball), room = (1.f - least)*w->ball + 1e-4f*t, s[4], q[16][3], c[3], x, y; int i, k;

	s[0] = r[0]*(r[0]<0.f ? most : least) - room; s[1] = r[1]*(r[1]>0.f ? most : least) + room;
	s[2] = r[2]*(r[2]<0.f ? most : least) - room; s[3] = r[3]*(r[3]>0.f ? most : least) + room;
	for (i = 0; i<4; i++) for (k = 0; k<3; k++) q[i][k] = w->e[k] + w->d[k]*t + w->a[k]*s[i==1 || i==2] + w->b[k]*s[2 + (i>1)];
	x = (s[1] - s[0])*.5f; y = (s[3] - s[2])*.5f;
	for (k = 0; k<3; k++) c[k] = (q[0][k] + q[2][k])*.5f;
	return hidden_solid(0, q, 4, c, square_root(x*x + y*y)*1.001f + 1e-4f, w->most, 0);
}

static int piece_prove(struct piece_way const *w, float const *r, int deep, int whole)	/* whole: 0 for the whole model */
{
	float v[3], u = (r[0] + r[1])*.5f, o = (r[2] + r[3])*.5f, half[4]; int k, pass, x;

	if (!piece_line(w, u, o, v)) return FALSE;		/* the middle is in plain view: no smaller piece could help */
	for (pass = 0; pass<2; pass++)
	{
		int i, best = NONE; float longest = .05f, from;

		for (i = 0; i<hidden_stretches; i++) if (hidden_stretch[i][1] - hidden_stretch[i][0]>longest) { best = i; longest = hidden_stretch[i][1] - hidden_stretch[i][0]; }
		if (best==NONE) break;
		from = hidden_stretch[best][0]; hidden_stretch[best][1] = from;
		for (k = 0; k<3; k++)
		{
			static float const at[3] = { .5f, .2f, .8f };

			if (k && longest<.5f) break;
			if (piece_solid(w, r, from + longest*at[k])) goto found;
			if (hidden_visited>w->most) return FALSE;
		}
	}
	if (!deep) return FALSE;
	if (!whole && !(piece_line(w, r[0], r[3], half) && piece_line(w, r[1], r[3], half) && piece_line(w, r[0], r[2], half) && piece_line(w, r[1], r[2], half))) return FALSE;	/* the upper corners first: they are seen most often */
	x = r[1] - r[0]>r[3] - r[2] ? 0 : 2;
	for (k = 0; k<4; k++) half[k] = r[k];
	half[x + 1] = x ? o : u;
	if (!piece_prove(w, half, deep - 1, 1)) return FALSE;
	half[x] = half[x + 1]; half[x + 1] = r[x + 1];
	return piece_prove(w, half, deep - 1, 1);
found:
	if (w->clear) return TRUE;
	{	/* the walls that are not counted on: not near this piece's way */
		float c[3], wide = (r[1] - r[0])*(r[1] - r[0]) + (r[3] - r[2])*(r[3] - r[2]);

		for (k = 0; k<3; k++) c[k] = w->e[k] + v[k]*(w->near_ + w->far_)*.5f;
		return hidden_clear(w->e, c, square_root(wide)*.5f + w->ball + square_root(u*u + o*o)*(w->far_ - w->near_ + 2.f*w->ball)/(w->near_ - w->ball));
	}
}

static __attribute__((noinline)) int hidden_by_pieces(long object_index, struct port_parts const *parts, struct model const *model, real_matrix4x3 const *nodes, struct render_model_effect const *effect, unsigned long flags)
{
	int list = parts - port_part_lists, count = parts->count[0] + parts->count[1], i, k, x, n = model->nodes.count, entry, good = FALSE; unsigned long at_rest = 0; struct piece_kept *p = NULL; struct piece_way w; float low[3], high[3], l;

	if (object_index==NONE || !hidden_view.open || !(HIDDEN_SEARCH & 1)) return FALSE;		/* hidden_hidden was asked just now, so the view is known */
	if (piece_view.frame!=render.frame_index)
	{
		piece_view.frame = render.frame_index; piece_view.work = HIDDEN_PIECES>1 ? HIDDEN_PIECES*100 : PIECE_WORK; piece_view.corners = PIECE_CORNERS;
		piece_view.still = hidden_far(piece_view.eye, hidden_view.eye)<1e-6f; piece_clock[0]++; if (!piece_view.still) piece_clock[1]++;
		for (x = 0; x<3; x++) piece_view.eye[x] = hidden_view.eye[x];
	}
	entry = hidden_entry[object_index & (MAXIMUM_OBJECTS_PER_MAP - 1)];
	if (hidden_proofs[entry].object!=object_index) return FALSE;
	if (!piece_place[entry] && (long)(piece_clock[piece_late[entry]] - piece_again[entry])<0 && piece_bsp==hidden_bsp) return FALSE;		/* most of them */
	if (flags & (FLAG(_render_model_shadow_bit) | FLAG(_render_model_first_person_bit) | FLAG(_render_model_immediate_bit)) || !nodes || n<=0 || count<=0 || port_fog_screen_drawn() || effect->type!=_render_model_effect_type_none ||
		effect->modifier_shader || rasterizer_model_cortana_hack || render.camera.mirrored || global_window_parameters.camera.mirrored || global_window_parameters.rasterizer_target!=_rasterizer_target_render_primary) return FALSE;
	piece_stats[0]++;
	if (piece_boxes_full) { piece_boxes_full = piece_boxes_used = 0; piece_job.list = NONE; memset(piece_lists, 0, sizeof piece_lists); }
	if (piece_bsp!=hidden_bsp || piece_tags!=hidden_tags)
	{
		piece_bsp = hidden_bsp; piece_tags = hidden_tags;
		for (i = 0; i<PIECE_KEPT; i++) piece_kept[i].object = NONE;
		memset(piece_place, 0, sizeof piece_place); memset(piece_again, 0, sizeof piece_again); memset(piece_wait, 0, sizeof piece_wait); memset(piece_late, 0, sizeof piece_late);
	}
	if (piece_lists[list].count<=0)
	{
		if (!piece_lists[list].count) piece_box_some(list, model);
		if (piece_lists[list].count<0) { piece_late[entry] = 0; piece_again[entry] = piece_clock[0] + 100; }		/* no boxes for this one */
		if (piece_lists[list].count<=0) return FALSE;
	}

	if (piece_place[entry] && piece_kept[piece_place[entry] - 1].object==object_index) p = &piece_kept[piece_place[entry] - 1];
	if (n<=4) at_rest = (piece_sum(nodes, n) ^ (unsigned long)parts->first[0].part ^ list << 2) | 1;		/* another level of detail has other boxes */
	if (p)
	{
		float far_ = hidden_far(p->eye, hidden_view.eye);

		p->asked = render.frame_index;
		if (far_<p->ball*p->ball*.99f)
		{
			if (at_rest && at_rest==p->at_rest) good = TRUE;
			else
			{
				piece_across(p->way, w.a, w.b);
				piece_reach(list, nodes, p->eye, w.a, w.b, p->way, low, high);
				good = low[0]>=p->low[0] && high[0]<=p->high[0] && low[1]>=p->low[1] && high[1]<=p->high[1] && low[2]>=p->low[2] && high[2]<=p->high[2];
			}
			if (good && far_<p->ball*p->ball*.36f) goto hidden;
		}
	}
	if ((long)(piece_clock[piece_late[entry]] - piece_again[entry])<0 || piece_view.work<=0) { if (piece_view.work<=0) piece_stats[6]++; if (good) goto hidden; return FALSE; }

	/* a new proof */
	{
		struct piece_box const *box = &piece_box[piece_lists[list].first]; float way[3] = { 0.f, 0.f, 0.f }, spare = n<=4 ? .02f : .1f;		/* scenery, and what moves */

		k = piece_lists[list].count;
		for (i = 0; i<k; i++, box++)		/* towards the middle of its boxes, or near it */
		{
			real_point3d at, middle = { box->middle[0]*PIECE_MIDDLE, box->middle[1]*PIECE_MIDDLE, box->middle[2]*PIECE_MIDDLE };

			matrix4x3_transform_point(&nodes[box->bone], &middle, &at);
			for (x = 0; x<3; x++) way[x] += (&at.x)[x];
		}
		for (x = 0; x<3; x++) way[x] = way[x] / k - hidden_view.eye[x];
		l = square_root(way[0]*way[0] + way[1]*way[1] + way[2]*way[2]);
		if (!(l>1.f) || !(l<2000.f)) return FALSE;
		for (x = 0; x<3; x++) { w.e[x] = hidden_view.eye[x]; w.d[x] = way[x] / l; }
		piece_across(w.d, w.a, w.b);
		piece_reach(list, nodes, w.e, w.a, w.b, w.d, low, high);
		for (x = 0; x<3; x++) { low[x] -= spare; high[x] += spare; }
	}
	w.ball = piece_near[entry] && piece_view.still ? PIECE_NEAR : HIDDEN_BALL;
	w.near_ = low[2]; w.far_ = high[2]; w.end = w.near_ - .1f - 4e-6f*w.far_*w.far_;	/* the last: what the chip's depth cannot tell apart */
	if (!(w.end>1.f) || !(w.far_<2000.f)) return FALSE;
	{
		float r[4] = { low[0], high[0], low[1], high[1] }, u = MAX(-low[0], high[0]), o = MAX(-low[1], high[1]), c[3];

		for (x = 0; x<3; x++) c[x] = w.e[x] + w.d[x]*l;
		w.clear = hidden_clear(w.e, c, square_root(u*u + o*o) + w.ball);
		hidden_visited = 0; w.most = PIECE_ONE; piece_stats[2]++;
		k = piece_prove(&w, r, PIECE_DEEP, 0);
		piece_view.work -= hidden_visited + 20; piece_stats[4] += hidden_visited;
	}
	if (!k)
	{
		piece_near[entry] = !piece_near[entry];		/* the other ball next time */
		if (piece_wait[entry]<12) piece_wait[entry] = 12;
		piece_late[entry] = at_rest && !piece_near[entry];
		piece_again[entry] = piece_clock[piece_late[entry]] + piece_wait[entry] + (object_index & 7);
		if (piece_wait[entry]<96) piece_wait[entry] *= 2;
		if (good) goto hidden;		/* the old one is still good */
		if (p) p->object = NONE;
		piece_place[entry] = 0;
		return FALSE;
	}
	piece_stats[3]++; piece_wait[entry] = 12;
	if (!p)
	{	/* a free place, or the one not asked for the longest */
		unsigned long oldest = 0; int best = 0;

		for (i = 0; i<PIECE_KEPT; i++) { unsigned long age = piece_kept[i].object==NONE ? ~0ul : render.frame_index - piece_kept[i].asked; if (age>=oldest) { oldest = age; best = i; } }
		p = &piece_kept[best]; piece_place[entry] = best + 1;
	}
	p->object = object_index; p->at_rest = at_rest; p->ball = w.ball; p->asked = render.frame_index;
	for (x = 0; x<3; x++) { p->eye[x] = w.e[x]; p->way[x] = w.d[x]; p->low[x] = low[x]; p->high[x] = high[x]; }
hidden:
	/* its pictures stay in memory, or come in, as if it had been drawn */
	for (i = 0; i<count; i++) for (k = 0; k<4; k++) if (parts->first[i].map[k]) _texture_cache_bitmap_get_hardware_format(parts->first[i].map[k], FALSE, TRUE);
	piece_stats[1]++;
	return TRUE;
}

static __attribute__((noinline)) int hidden_any(long object_index, struct port_parts const *parts, struct model const *model, real_matrix4x3 const *nodes, struct render_model_effect const *effect, unsigned long flags)
{
	if (hidden_hidden(object_index, parts, model, nodes, effect, flags)) return TRUE;
	return HIDDEN_PIECES ? hidden_by_pieces(object_index, parts, model, nodes, effect, flags) : FALSE;
}
