/* hidden_hidden: models that stand wholly behind the level are not drawn at all. Included by models.c.
   Four of ten models of a picture on b30 are behind a hill or a wall: all their corners are worked out, and then the ground is drawn over them.

   The proof, for a ball e around the eye and a ball o around the model: a flat disc across the way between them, as wide as everything between the two balls is there, that lies wholly in the
   solid part of the level's collision tree. The eye is in the open, so every line from it to the model goes through a wall of the level before it comes to the disc. Those walls are what is drawn,
   but for the ones in hidden_bad: sky, invisible, breakable, not of an opaque shader, or with holes in it. The way may touch none of these. Nothing solid may be so near to the eye that the chip
   cuts it away. A proof holds as long as the eye stays in e and the model in o, so it is found once in several pictures.
   What cannot be proven, or not in this picture's share of work (HIDDEN_WORK), is drawn as ever.

   Not asked at all: shadows, the player's own weapon, the sky, mirrored views, other targets than the picture, camouflage and other effects, fog screens (they draw the models again).
   See-through parts that are queued stay in the queue: its sort lets equals change places when its length changes. */
#include "structures.h"
#include "structure_bsp_definitions.h"
#include "collision_bsp.h"
#include "collision_bsp_definitions.h"
#include "scenario.h"
#include "cache/texture_cache.h"
#include "port/system/port.h"
#ifndef HIDDEN_CHECK
#define HIDDEN_CHECK 0	/* 1: for the offline check, which has only a few pictures: no share of work */
#endif
enum { HIDDEN_TABLE = 256, HIDDEN_BAD = 64, HIDDEN_SIDES = 8, HIDDEN_WORK = HIDDEN_CHECK == 1 ? 100000 : 1200, HIDDEN_ONE = 400, HIDDEN_CORNERS = HIDDEN_CHECK ? 1000000 : 300 /* 2: only this without a limit */, HIDDEN_DEEP = 14, HIDDEN_STRETCHES = 16 };
#define HIDDEN_BALL 0.25f	/* around the eye */
struct hidden_proof { long object; float eye[3], centre[3], radius, share, spare; long again, wait; };	/* radius 0: not hidden, or not known; share: how far along the way the disc was; again: not to be tried before this picture */
static struct hidden_proof hidden_proofs[HIDDEN_TABLE];
/* O_hidden_search, bit 1. Without it an object's entry is its number modulo 256. A map has up to 2048 objects, and two that share an entry throw each other out in every picture: both are searched
   anew each time, which takes most of a picture's share of work. With it the entries are given out one by one, the one that was not asked for the longest first */
#ifndef HIDDEN_SEARCH
#define HIDDEN_SEARCH port_opt[O_hidden_search]
#endif
static unsigned char hidden_entry[MAXIMUM_OBJECTS_PER_MAP]; static unsigned short hidden_asked[HIDDEN_TABLE]; static int hidden_given;	/* object -> entry; when it was last asked for (picture); are they in use? */
static __attribute__((noinline)) void hidden_give(void)
{
	int k;

	for (k = 0; k<HIDDEN_TABLE; k++) { long object = hidden_proofs[k].object; hidden_asked[k] = (unsigned short)render.frame_index; if (object!=NONE) hidden_entry[object & (MAXIMUM_OBJECTS_PER_MAP - 1)] = k; }
	hidden_given = TRUE;
}
static __attribute__((noinline)) struct hidden_proof *hidden_new_entry(long object_index)
{
	int k, best = 0, oldest = -1;

	for (k = 0; k<HIDDEN_TABLE; k++)
	{
		int age = hidden_proofs[k].object==NONE ? 0x10000 : (unsigned short)(render.frame_index - hidden_asked[k]);

		if (age>oldest) { oldest = age; best = k; }
	}
	hidden_entry[object_index & (MAXIMUM_OBJECTS_PER_MAP - 1)] = best;
	return &hidden_proofs[best];
}
static struct hidden_bad { float plane[4], centre[3], radius; } hidden_bad[HIDDEN_BAD];
static struct collision_bsp const *hidden_bsp; static int hidden_tags, hidden_bads, hidden_usable;
static struct { long frame; float eye[3]; int open, work, corners; } hidden_view;
static float hidden_reach[PORT_LISTS];	/* how far a list's corners are from the bones they follow; 0 not known yet, -1 never */
static struct { int list, part, corner; float most; } hidden_job = { NONE };
static struct bsp3d_node const *hidden_nodes; static real_plane3d const *hidden_planes; static int hidden_visited;
static float hidden_stretch[HIDDEN_STRETCHES][2]; static int hidden_stretches;
__attribute__((used)) unsigned long hidden_stats[8];	/* models asked for, left out, proofs tried, found, nodes, no work left, reaches found, views not usable */

static inline float hidden_over(real_plane3d const *p, float const *a) { return p->n.i*a[0] + p->n.j*a[1] + p->n.k*a[2] - p->d; }
static inline float hidden_far(float const *a, float const *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x*x + y*y + z*z; }

/* what of the line from a in direction d, between t0 and t1, is in solid */
static void hidden_line(long node, float const *a, float const *d, float t0, float t1, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *n = COL_NODE_AT(hidden_nodes, node); real_plane3d const *p = &hidden_planes[COL_NODE_PLANE(n)];
		float over = hidden_over(p, a), along = d[0]*p->n.i + d[1]*p->n.j + d[2]*p->n.k, s0 = over + along*t0, s1 = over + along*t1;

		hidden_visited++;
		if (s0>=0.f && s1>=0.f) node = COL_NODE_CHILD(n, 1);
		else if (s0<0.f && s1<0.f) node = COL_NODE_CHILD(n, 0);
		else
		{
			float t = -over / along;

			if (!(t>=t0)) t = t0;
			if (!(t<=t1)) t = t1;
			if (deep>40 || hidden_visited>HIDDEN_ONE) return;
			hidden_line(COL_NODE_CHILD(n, s0>=0.f), a, d, t0, t, deep + 1);
			node = COL_NODE_CHILD(n, s1>=0.f); t0 = t;
		}
	}
	if (node==NONE)
	{
		if (hidden_stretches && hidden_stretch[hidden_stretches - 1][1]>=t0) hidden_stretch[hidden_stretches - 1][1] = t1;
		else if (hidden_stretches<HIDDEN_STRETCHES) { hidden_stretch[hidden_stretches][0] = t0; hidden_stretch[hidden_stretches++][1] = t1; }
	}
}

/* is this flat piece wholly in solid? c and r: a ball around it */
static int hidden_solid(long node, float (*q)[3], int n, float const *c, float r, int most, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *k = COL_NODE_AT(hidden_nodes, node); real_plane3d const *p = &hidden_planes[COL_NODE_PLANE(k)]; float s[16], over = hidden_over(p, c), front[16][3]; int i, j, x, f = 0, b = 0, nf = 0, nb = 0; float back[16][3];

		if (++hidden_visited>most) return FALSE;
		if (over>r) { node = COL_NODE_CHILD(k, 1); continue; }
		if (over<-r) { node = COL_NODE_CHILD(k, 0); continue; }
		for (i = 0; i<n; i++) { s[i] = hidden_over(p, q[i]); if (s[i]>1e-4f) f = 1; else if (s[i]<-1e-4f) b = 1; }
		if (!b) { if (!f) return FALSE; node = COL_NODE_CHILD(k, 1); continue; }
		if (!f) { node = COL_NODE_CHILD(k, 0); continue; }
		if (deep>=HIDDEN_DEEP || n>12) return FALSE;
		for (i = 0; i<n; i++)
		{
			j = i + 1==n ? 0 : i + 1;
			if (s[i]>=0.f) { for (x = 0; x<3; x++) front[nf][x] = q[i][x]; nf++; }
			if (s[i]<=0.f) { for (x = 0; x<3; x++) back[nb][x] = q[i][x]; nb++; }
			if ((s[i]>0.f && s[j]<0.f) || (s[i]<0.f && s[j]>0.f))
			{
				float t = s[i] / (s[i] - s[j]);

				for (x = 0; x<3; x++) front[nf][x] = back[nb][x] = q[i][x] + t*(q[j][x] - q[i][x]);
				nf++; nb++;
			}
			if (nf>14 || nb>14) return FALSE;
		}
		if (!hidden_solid(COL_NODE_CHILD(k, 1), front, nf, c, r, most, deep + 1)) return FALSE;
		for (i = 0; i<nb; i++) for (x = 0; x<3; x++) q[i][x] = back[i][x];
		n = nb; node = COL_NODE_CHILD(k, 0);
	}
	return node==NONE;
}

/* is nothing solid in this ball? */
static int hidden_open(long node, float const *c, float r, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *k = COL_NODE_AT(hidden_nodes, node); float over = hidden_over(&hidden_planes[COL_NODE_PLANE(k)], c);

		if (over>r) node = COL_NODE_CHILD(k, 1);
		else if (over<-r) node = COL_NODE_CHILD(k, 0);
		else { if (deep>40 || !hidden_open(COL_NODE_CHILD(k, 1), c, r, deep + 1)) return FALSE; node = COL_NODE_CHILD(k, 0); }
	}
	return node!=NONE;
}

/* the walls of a new level that are not to be counted on */
static __attribute__((noinline)) void hidden_level(void)
{
	struct collision_bsp const *bsp = global_collision_bsp_get(); struct structure_bsp const *structure = global_structure_bsp_get(); long i, known = NONE; int bad = FALSE;
	struct collision_surface const *surfaces; struct collision_edge const *edges; struct collision_vertex const *corners;

	hidden_bsp = bsp; hidden_tags = port_tags_changed; hidden_bads = 0; hidden_usable = FALSE;
	memset(hidden_proofs, 0, sizeof(hidden_proofs)); for (i = 0; i<HIDDEN_TABLE; i++) hidden_proofs[i].object = NONE;
	if (!bsp || !structure || bsp->bsp3d.nodes.count<=0) return;
	hidden_nodes = (struct bsp3d_node const *)bsp->bsp3d.nodes.address; hidden_planes = (real_plane3d const *)bsp->bsp3d.planes.address;
	surfaces = (struct collision_surface const *)bsp->surfaces.address; edges = (struct collision_edge const *)bsp->edges.address; corners = (struct collision_vertex const *)bsp->vertices.address;
	for (i = 0; i<bsp->surfaces.count; i++)
	{
		struct collision_surface const *s = COL_SURF(&bsp->surfaces, i); struct hidden_bad *b; float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f }, most = 0.f; long edge; int n, k;

		if (TEST_FLAG(COL_SURF_FLAGS(s), _collision_surface_two_sided_bit)) continue;	/* stands in the open: no solid behind it */
		if (COL_SURF_MATERIAL(s)!=known)
		{
			known = COL_SURF_MATERIAL(s); bad = TRUE;
			if (known>=0 && known<structure->collision_materials.count)
			{
				long index = TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, known, struct structure_collision_material)->shader.index;

				if (index!=NONE)
				{
					struct shader const *shader = shader_definition_get(index);

					bad = shader->base.type!=_shader_type_environment || TEST_FLAG(shader_environment_get(shader)->environment.flags, _shader_environment_alpha_tested_bit);
				}
			}
		}
		if (!bad && COL_SURF_MATERIAL(s)>=0 && !TEST_FLAG(COL_SURF_FLAGS(s), _collision_surface_invisible_bit) && !TEST_FLAG(COL_SURF_FLAGS(s), _collision_surface_breakable_bit)) continue;
		if (hidden_bads==HIDDEN_BAD) return;		/* too many: nothing is left out on this level */
		b = &hidden_bad[hidden_bads++];
		{
			real_plane3d const *p = &hidden_planes[COL_SURF_PLANE(s) & LONG_MAX]; float sign = COL_SURF_PLANE(s) & LONG_MIN ? -1.f : 1.f;

			b->plane[0] = p->n.i*sign; b->plane[1] = p->n.j*sign; b->plane[2] = p->n.k*sign; b->plane[3] = p->d*sign;
		}
		for (k = 0; k<2; k++) for (n = 0, edge = COL_SURF_EDGE(s); n<64; n++)
		{
			struct collision_edge const *e = COL_EDGE(&bsp->edges, edge); int side = COL_EDGE_SURFACE(e, 1)==i, x; float const *v = &corners[COL_EDGE_VERTEX(e, side)].point.x;

			if (!k) for (x = 0; x<3; x++) { if (v[x]<low[x]) low[x] = v[x]; if (v[x]>high[x]) high[x] = v[x]; }
			else { float far_ = hidden_far(v, b->centre); if (far_>most) most = far_; }
			edge = COL_EDGE_EDGE(e, side);
			if (edge==COL_SURF_EDGE(s)) { if (!k) for (x = 0; x<3; x++) b->centre[x] = (low[x] + high[x])*.5f; break; }
		}
		if (n==64) return;
		b->radius = square_root(most)*1.001f + .01f;
	}
	hidden_usable = TRUE;
}

/* does the way from e to o, r wide at most, stay clear of these walls? */
static int hidden_clear(float const *e, float const *o, float r)
{
	float d[3] = { o[0] - e[0], o[1] - e[1], o[2] - e[2] }, l = d[0]*d[0] + d[1]*d[1] + d[2]*d[2]; int i;

	for (i = 0; i<hidden_bads; i++)
	{
		struct hidden_bad const *b = &hidden_bad[i]; float const *p = b->plane, *c = b->centre; float t, m[3], w = b->radius + r;

		if (p[0]*e[0] + p[1]*e[1] + p[2]*e[2] - p[3]>r && p[0]*o[0] + p[1]*o[1] + p[2]*o[2] - p[3]>r) continue;
		t = ((c[0] - e[0])*d[0] + (c[1] - e[1])*d[1] + (c[2] - e[2])*d[2]) / l; t = t>0.f ? t<1.f ? t : 1.f : 0.f;
		m[0] = e[0] + d[0]*t; m[1] = e[1] + d[1]*t; m[2] = e[2] + d[2]*t;
		if (!(hidden_far(m, c)>w*w)) return FALSE;
	}
	return TRUE;
}

static int hidden_disc(float const *e, float const *d, float const *a, float const *b, float t, float r, int most)
{
	static float const around[HIDDEN_SIDES][2] = { { .92387953f, .38268343f }, { .38268343f, .92387953f }, { -.38268343f, .92387953f }, { -.92387953f, .38268343f }, { -.92387953f, -.38268343f }, { -.38268343f, -.92387953f }, { .38268343f, -.92387953f }, { .92387953f, -.38268343f } };
	float q[16][3], c[3]; int i, x;

	r *= 1.0823922f;		/* the disc lies in the figure of eight corners */
	for (x = 0; x<3; x++) c[x] = e[x] + d[x]*t;
	for (i = 0; i<HIDDEN_SIDES; i++) for (x = 0; x<3; x++) q[i][x] = c[x] + r*(a[x]*around[i][0] + b[x]*around[i][1]);
	return hidden_solid(0, q, HIDDEN_SIDES, c, r*1.001f + 1e-4f, hidden_visited + most, 0);
}

static __attribute__((noinline)) int hidden_prove(float const *e, float const *o, float radius, float *share)
{
	float d[3], a[3], b[3], l = square_root(hidden_far(e, o)), slope, wide, end; int x, pass, k;

	if (!(l>HIDDEN_BALL + radius + 1.f) || !(l<2000.f)) return FALSE;
	for (x = 0; x<3; x++) d[x] = (o[x] - e[x]) / l;
	{	/* two directions across */
		float h;

		if (d[2]<.9f && d[2]>-.9f) { h = 1.f / square_root(d[0]*d[0] + d[1]*d[1]); a[0] = -d[1]*h; a[1] = d[0]*h; a[2] = 0.f; }
		else { h = 1.f / square_root(d[1]*d[1] + d[2]*d[2]); a[0] = 0.f; a[1] = -d[2]*h; a[2] = d[1]*h; }
		b[0] = d[1]*a[2] - d[2]*a[1]; b[1] = d[2]*a[0] - d[0]*a[2]; b[2] = d[0]*a[1] - d[1]*a[0];
	}
	slope = (radius - HIDDEN_BALL) / l; wide = 1.f / square_root(1.f - slope*slope);
	end = l - radius - .1f - 4e-6f*l*l;		/* the last: what the chip's depth cannot tell apart */
	if (*share>0.f && *share*l<end && hidden_disc(e, d, a, b, *share*l, (HIDDEN_BALL + slope**share*l)*wide, HIDDEN_ONE)) goto found;	/* where it was last time */
	hidden_stretches = 0; { int before = hidden_visited; hidden_visited = 0; hidden_line(0, e, d, HIDDEN_BALL, end, 0); k = hidden_visited; hidden_visited += before; if (k>HIDDEN_ONE) return FALSE; }
	for (pass = 0; pass<4; pass++)
	{
		int i, best = NONE; float longest = .1f, from;

		for (i = 0; i<hidden_stretches; i++) if (hidden_stretch[i][1] - hidden_stretch[i][0]>longest) { best = i; longest = hidden_stretch[i][1] - hidden_stretch[i][0]; }
		if (best==NONE) return FALSE;
		from = hidden_stretch[best][0]; hidden_stretch[best][1] = from;
		for (k = 0; k<3; k++)
		{
			static float const at[3] = { .5f, .2f, .8f }; float t = from + longest*at[k];

			if (k && longest<.5f) break;
			if (hidden_disc(e, d, a, b, t, (HIDDEN_BALL + slope*t)*wide, HIDDEN_ONE)) { *share = t / l; goto found; }
		}
	}
	return FALSE;
found:
	return hidden_clear(e, o, (radius>HIDDEN_BALL ? radius : HIDDEN_BALL)*wide);
}

/* some more corners of one list, to know how far they are from their bones */
static __attribute__((noinline)) void hidden_reach_some(int list, struct model const *model)
{
	struct port_parts const *parts = &port_part_lists[list]; int count = parts->count[0] + parts->count[1] + parts->count[2];

	if (hidden_job.list==NONE) { hidden_job.list = list; hidden_job.part = hidden_job.corner = 0; hidden_job.most = 1e-3f; }
	if (hidden_job.list!=list) return;
	while (hidden_job.part<count)
	{
		struct model_geometry_part const *part = parts->first[hidden_job.part].part; unsigned short const *index; char const *corners; int step = SLIM_SIZE(&part->vertex_buffer); long all = part->triangle_buffer.count + 2;

		if (part->triangle_buffer.type!=_triangle_buffer_type_precompiled_strip || part->vertex_buffer.type!=_rasterizer_vertex_type_model_compressed || !part->triangle_buffer.hardware_format || !part->vertex_buffer.hardware_format) goto never;
		index = (unsigned short const *)(((unsigned long const *)part->triangle_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		corners = (char const *)(((unsigned long const *)part->vertex_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		for (; hidden_job.corner<all; hidden_job.corner++)
		{
			char const *v = corners + step*index[hidden_job.corner]; int two = *(short const *)(v + step - 2)!=32767, k;

			if (hidden_view.corners--<=0) return;
			for (k = 0; k<=two; k++)
			{
				int bone = ((unsigned char const *)v)[step - 4 + k]; real_point3d at; float far_;

				if (bone % 3 || bone/3>=model->nodes.count) goto never;
				matrix4x3_transform_point(&TAG_BLOCK_GET_ELEMENT(&model->nodes, bone/3, struct model_node)->runtime_default_inverse_matrix, (real_point3d const *)v, &at);
				far_ = square_root(at.x*at.x + at.y*at.y + at.z*at.z);
				if (!(far_<1000.f)) goto never;
				if (far_>hidden_job.most) hidden_job.most = far_;
			}
		}
		hidden_job.part++; hidden_job.corner = 0;
	}
	hidden_reach[list] = hidden_job.most*1.001f + .002f; hidden_job.list = NONE; hidden_stats[6]++;
	return;
never:
	hidden_reach[list] = -1.f; hidden_job.list = NONE;
}

static void hidden_new_list(int list) { hidden_reach[list] = 0.f; if (hidden_job.list==list) hidden_job.list = NONE; }

static void hidden_look(void)
{
	float const *eye = &global_window_parameters.camera.position.x; int x;

	if (hidden_bsp!=global_collision_bsp_get() || hidden_tags!=port_tags_changed) hidden_level();
	if (hidden_view.frame!=render.frame_index) { hidden_view.frame = render.frame_index; hidden_view.work = HIDDEN_ON>1 ? HIDDEN_ON*100 : HIDDEN_WORK;	/* 2 and more: hundreds of nodes a picture, to try */ hidden_view.corners = HIDDEN_CORNERS; }
	for (x = 0; x<3; x++) hidden_view.eye[x] = eye[x];
	hidden_view.open = hidden_usable && render.cluster_index!=NONE && hidden_open(0, eye, 2.f*global_window_parameters.camera.z_near, 0);
	if (!hidden_view.open) hidden_stats[7]++;
}

extern boolean port_fog_screen_drawn(void);	/* rasterizer_xbox_environment_fog.c; the first model of a picture asks this anyway */

static int hidden_hidden(long object_index, struct port_parts const *parts, struct model const *model, real_matrix4x3 const *nodes, struct render_model_effect const *effect, unsigned long flags)
{
	int list = parts - port_part_lists, count = parts->count[0] + parts->count[1], i, k, x, n = model->nodes.count; struct hidden_proof *p; float reach, far_, radius; struct port_part const *part;

	if (flags & (FLAG(_render_model_shadow_bit) | FLAG(_render_model_first_person_bit) | FLAG(_render_model_immediate_bit)) || object_index==NONE || !nodes || n<=0 || count<=0 || port_fog_screen_drawn() || effect->type!=_render_model_effect_type_none ||
		effect->modifier_shader || rasterizer_model_cortana_hack || render.camera.mirrored || global_window_parameters.camera.mirrored || global_window_parameters.rasterizer_target!=_rasterizer_target_render_primary) return FALSE;
	hidden_stats[0]++;
	if (hidden_view.frame!=render.frame_index || hidden_bsp!=global_collision_bsp_get() || hidden_tags!=port_tags_changed || hidden_far(hidden_view.eye, &global_window_parameters.camera.position.x)!=0.f) hidden_look();
	if (!hidden_view.open) return FALSE;
	if (HIDDEN_SEARCH & 1)
	{
		if (!hidden_given) hidden_give();
		p = &hidden_proofs[hidden_entry[object_index & (MAXIMUM_OBJECTS_PER_MAP - 1)]];
	}
	else { hidden_given = FALSE; p = &hidden_proofs[object_index & (HIDDEN_TABLE - 1)]; }
	if (p->object!=object_index) { if (hidden_view.work<=0) { hidden_stats[5]++; return FALSE; } if (hidden_given) p = hidden_new_entry(object_index); p->object = object_index; p->radius = 0.f; p->share = 0.f; p->spare = .02f; p->again = render.frame_index; p->wait = 12; }
	if (hidden_given) hidden_asked[p - hidden_proofs] = (unsigned short)render.frame_index;
	far_ = p->radius>0.f ? hidden_far(p->eye, hidden_view.eye) : 1e30f;
	if (!(far_<HIDDEN_BALL*HIDDEN_BALL*.99f) && (render.frame_index - p->again<0 || hidden_view.work<=0)) return FALSE;
	reach = hidden_reach[list];
	if (reach<=0.f) { if (reach==0.f) hidden_reach_some(list, model); return FALSE; }
	if (far_<HIDDEN_BALL*HIDDEN_BALL*.99f)
	{
		for (i = 0; i<n; i++) { float room = p->radius - reach*nodes[i].scale; if (!(room>0.f) || !(nodes[i].scale>0.f) || !(hidden_far(&nodes[i].position.x, p->centre)<room*room)) break; }
		if (i==n)
		{
			if (far_<HIDDEN_BALL*HIDDEN_BALL*.36f || hidden_view.work<=0 || render.frame_index - p->again<0) goto hidden;	/* else a new one, before this one is no longer good */
			k = TRUE;
		}
		else { k = FALSE; if (render.frame_index - p->again<0 || hidden_view.work<=0) return FALSE; }
	}
	else k = FALSE;
	{
		float low[3], high[3], centre[3], share = p->share;

		for (x = 0; x<3; x++) low[x] = high[x] = (&nodes[0].position.x)[x];
		for (i = 1; i<n; i++) for (x = 0; x<3; x++) { float v = (&nodes[i].position.x)[x]; if (v<low[x]) low[x] = v; if (v>high[x]) high[x] = v; }
		for (x = 0; x<3; x++) centre[x] = (low[x] + high[x])*.5f;
		for (i = 0, radius = 0.f; i<n; i++) { float r = square_root(hidden_far(&nodes[i].position.x, centre)) + reach*nodes[i].scale; if (!(nodes[i].scale>0.f)) return FALSE; if (!(r<=radius)) radius = r; }
		if (p->radius>0.f && !k && far_<HIDDEN_BALL*HIDDEN_BALL*.99f) p->spare = .3f;	/* it is not where it was: it moves */
		radius += p->spare;
		hidden_visited = 0; hidden_stats[2]++;
		x = hidden_prove(hidden_view.eye, centre, radius, &share);
		hidden_view.work -= hidden_visited + 20; hidden_stats[4] += hidden_visited;
		if (!x)
		{
			p->again = render.frame_index + p->wait + (object_index & 7);
			if (p->wait<48) p->wait *= 2;	/* most of these stand in plain view */
			if (k) goto hidden;		/* the old one is still good */
			p->radius = 0.f;
			return FALSE;
		}
		hidden_stats[3]++;
		for (x = 0; x<3; x++) { p->eye[x] = hidden_view.eye[x]; p->centre[x] = centre[x]; }
		p->radius = radius; p->share = share; p->wait = 12;
	}
hidden:
	/* its pictures stay in memory, or come in, as if it had been drawn */
	for (i = 0, part = parts->first; i<count; i++, part++) for (k = 0; k<4; k++) if (part->map[k]) _texture_cache_bitmap_get_hardware_format(part->map[k], FALSE, TRUE);
	hidden_stats[1]++;
	return TRUE;
}
