/* chip7_hidden: models that stand wholly behind the level are not drawn at all. Included by models.c.
   Four of ten models of a picture on b30 are behind a hill or a wall: all their corners are worked out, and then the ground is drawn over them.

   The proof, for a ball e around the eye and a ball o around the model: a flat disc across the way between them, as wide as everything between the two balls is there, that lies wholly in the
   solid part of the level's collision tree. The eye is in the open, so every line from it to the model goes through a wall of the level before it comes to the disc. Those walls are what is drawn,
   but for the ones in chip7_bad: sky, invisible, breakable, not of an opaque shader, or with holes in it. The way may touch none of these. Nothing solid may be so near to the eye that the chip
   cuts it away. A proof holds as long as the eye stays in e and the model in o, so it is found once in several pictures.
   What cannot be proven, or not in this picture's share of work (CHIP7_WORK), is drawn as ever.

   Not asked at all: shadows, the player's own weapon, the sky, mirrored views, other targets than the picture, camouflage and other effects, fog screens (they draw the models again).
   See-through parts that are queued stay in the queue: its sort lets equals change places when its length changes. */
#include "structures.h"
#include "structure_bsp_definitions.h"
#include "collision_bsp.h"
#include "collision_bsp_definitions.h"
#include "scenario.h"
#include "cache/texture_cache.h"
#include "../../../port/prof.h"
#ifndef CHIP7_CHECK
#define CHIP7_CHECK 0	/* 1: for the offline check, which has only a few pictures: no share of work */
#endif
enum { CHIP7_TABLE = 256, CHIP7_BAD = 64, CHIP7_SIDES = 8, CHIP7_WORK = CHIP7_CHECK == 1 ? 100000 : 1200, CHIP7_ONE = 400, CHIP7_CORNERS = CHIP7_CHECK ? 1000000 : 300 /* 2: only this without a limit */, CHIP7_DEEP = 14, CHIP7_STRETCHES = 16 };
#define CHIP7_BALL 0.25f	/* around the eye */
struct chip7_proof { long object; float eye[3], centre[3], radius, share, spare; long again, wait; };	/* radius 0: not hidden, or not known; share: how far along the way the disc was; again: not to be tried before this picture */
static struct chip7_proof chip7_proofs[CHIP7_TABLE];
static struct chip7_bad { float plane[4], centre[3], radius; } chip7_bad[CHIP7_BAD];
static struct collision_bsp const *chip7_bsp; static int chip7_tags, chip7_bads, chip7_usable;
static struct { long frame; float eye[3]; int open, work, corners; } chip7_view;
static float chip7_reach[PORT_LISTS];	/* how far a list's corners are from the bones they follow; 0 not known yet, -1 never */
static struct { int list, part, corner; float most; } chip7_job = { NONE };
static struct bsp3d_node const *chip7_nodes; static real_plane3d const *chip7_planes; static int chip7_visited;
static float chip7_stretch[CHIP7_STRETCHES][2]; static int chip7_stretches;
__attribute__((used)) unsigned long chip7_stats[8];	/* models asked for, left out, proofs tried, found, nodes, no work left, reaches found, views not usable */

static inline float chip7_over(real_plane3d const *p, float const *a) { return p->n.i*a[0] + p->n.j*a[1] + p->n.k*a[2] - p->d; }
static inline float chip7_far(float const *a, float const *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x*x + y*y + z*z; }

/* what of the line from a in direction d, between t0 and t1, is in solid */
static void chip7_line(long node, float const *a, float const *d, float t0, float t1, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *n = COL_NODE_AT(chip7_nodes, node); real_plane3d const *p = &chip7_planes[COL_NODE_PLANE(n)];
		float over = chip7_over(p, a), along = d[0]*p->n.i + d[1]*p->n.j + d[2]*p->n.k, s0 = over + along*t0, s1 = over + along*t1;

		chip7_visited++;
		if (s0>=0.f && s1>=0.f) node = COL_NODE_CHILD(n, 1);
		else if (s0<0.f && s1<0.f) node = COL_NODE_CHILD(n, 0);
		else
		{
			float t = -over / along;

			if (!(t>=t0)) t = t0;
			if (!(t<=t1)) t = t1;
			if (deep>40 || chip7_visited>CHIP7_ONE) return;
			chip7_line(COL_NODE_CHILD(n, s0>=0.f), a, d, t0, t, deep + 1);
			node = COL_NODE_CHILD(n, s1>=0.f); t0 = t;
		}
	}
	if (node==NONE)
	{
		if (chip7_stretches && chip7_stretch[chip7_stretches - 1][1]>=t0) chip7_stretch[chip7_stretches - 1][1] = t1;
		else if (chip7_stretches<CHIP7_STRETCHES) { chip7_stretch[chip7_stretches][0] = t0; chip7_stretch[chip7_stretches++][1] = t1; }
	}
}

/* is this flat piece wholly in solid? c and r: a ball around it */
static int chip7_solid(long node, float (*q)[3], int n, float const *c, float r, int most, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *k = COL_NODE_AT(chip7_nodes, node); real_plane3d const *p = &chip7_planes[COL_NODE_PLANE(k)]; float s[16], over = chip7_over(p, c), front[16][3]; int i, j, x, f = 0, b = 0, nf = 0, nb = 0; float back[16][3];

		if (++chip7_visited>most) return FALSE;
		if (over>r) { node = COL_NODE_CHILD(k, 1); continue; }
		if (over<-r) { node = COL_NODE_CHILD(k, 0); continue; }
		for (i = 0; i<n; i++) { s[i] = chip7_over(p, q[i]); if (s[i]>1e-4f) f = 1; else if (s[i]<-1e-4f) b = 1; }
		if (!b) { if (!f) return FALSE; node = COL_NODE_CHILD(k, 1); continue; }
		if (!f) { node = COL_NODE_CHILD(k, 0); continue; }
		if (deep>=CHIP7_DEEP || n>12) return FALSE;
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
		if (!chip7_solid(COL_NODE_CHILD(k, 1), front, nf, c, r, most, deep + 1)) return FALSE;
		for (i = 0; i<nb; i++) for (x = 0; x<3; x++) q[i][x] = back[i][x];
		n = nb; node = COL_NODE_CHILD(k, 0);
	}
	return node==NONE;
}

/* is nothing solid in this ball? */
static int chip7_open(long node, float const *c, float r, int deep)
{
	while (!(node & LONG_MIN))
	{
		struct bsp3d_node const *k = COL_NODE_AT(chip7_nodes, node); float over = chip7_over(&chip7_planes[COL_NODE_PLANE(k)], c);

		if (over>r) node = COL_NODE_CHILD(k, 1);
		else if (over<-r) node = COL_NODE_CHILD(k, 0);
		else { if (deep>40 || !chip7_open(COL_NODE_CHILD(k, 1), c, r, deep + 1)) return FALSE; node = COL_NODE_CHILD(k, 0); }
	}
	return node!=NONE;
}

/* the walls of a new level that are not to be counted on */
static __attribute__((noinline)) void chip7_level(void)
{
	struct collision_bsp const *bsp = global_collision_bsp_get(); struct structure_bsp const *structure = global_structure_bsp_get(); long i, known = NONE; int bad = FALSE;
	struct collision_surface const *surfaces; struct collision_edge const *edges; struct collision_vertex const *corners;

	chip7_bsp = bsp; chip7_tags = port_tags_changed; chip7_bads = 0; chip7_usable = FALSE;
	memset(chip7_proofs, 0, sizeof(chip7_proofs)); for (i = 0; i<CHIP7_TABLE; i++) chip7_proofs[i].object = NONE;
	if (!bsp || !structure || bsp->bsp3d.nodes.count<=0) return;
	chip7_nodes = (struct bsp3d_node const *)bsp->bsp3d.nodes.address; chip7_planes = (real_plane3d const *)bsp->bsp3d.planes.address;
	surfaces = (struct collision_surface const *)bsp->surfaces.address; edges = (struct collision_edge const *)bsp->edges.address; corners = (struct collision_vertex const *)bsp->vertices.address;
	for (i = 0; i<bsp->surfaces.count; i++)
	{
		struct collision_surface const *s = COL_SURF(&bsp->surfaces, i); struct chip7_bad *b; float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f }, most = 0.f; long edge; int n, k;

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
		if (chip7_bads==CHIP7_BAD) return;		/* too many: nothing is left out on this level */
		b = &chip7_bad[chip7_bads++];
		{
			real_plane3d const *p = &chip7_planes[COL_SURF_PLANE(s) & LONG_MAX]; float sign = COL_SURF_PLANE(s) & LONG_MIN ? -1.f : 1.f;

			b->plane[0] = p->n.i*sign; b->plane[1] = p->n.j*sign; b->plane[2] = p->n.k*sign; b->plane[3] = p->d*sign;
		}
		for (k = 0; k<2; k++) for (n = 0, edge = COL_SURF_EDGE(s); n<64; n++)
		{
			struct collision_edge const *e = COL_EDGE(&bsp->edges, edge); int side = COL_EDGE_SURFACE(e, 1)==i, x; float const *v = &corners[COL_EDGE_VERTEX(e, side)].point.x;

			if (!k) for (x = 0; x<3; x++) { if (v[x]<low[x]) low[x] = v[x]; if (v[x]>high[x]) high[x] = v[x]; }
			else { float far_ = chip7_far(v, b->centre); if (far_>most) most = far_; }
			edge = COL_EDGE_EDGE(e, side);
			if (edge==COL_SURF_EDGE(s)) { if (!k) for (x = 0; x<3; x++) b->centre[x] = (low[x] + high[x])*.5f; break; }
		}
		if (n==64) return;
		b->radius = square_root(most)*1.001f + .01f;
	}
	chip7_usable = TRUE;
}

/* does the way from e to o, r wide at most, stay clear of these walls? */
static int chip7_clear(float const *e, float const *o, float r)
{
	float d[3] = { o[0] - e[0], o[1] - e[1], o[2] - e[2] }, l = d[0]*d[0] + d[1]*d[1] + d[2]*d[2]; int i;

	for (i = 0; i<chip7_bads; i++)
	{
		struct chip7_bad const *b = &chip7_bad[i]; float const *p = b->plane, *c = b->centre; float t, m[3], w = b->radius + r;

		if (p[0]*e[0] + p[1]*e[1] + p[2]*e[2] - p[3]>r && p[0]*o[0] + p[1]*o[1] + p[2]*o[2] - p[3]>r) continue;
		t = ((c[0] - e[0])*d[0] + (c[1] - e[1])*d[1] + (c[2] - e[2])*d[2]) / l; t = t>0.f ? t<1.f ? t : 1.f : 0.f;
		m[0] = e[0] + d[0]*t; m[1] = e[1] + d[1]*t; m[2] = e[2] + d[2]*t;
		if (!(chip7_far(m, c)>w*w)) return FALSE;
	}
	return TRUE;
}

static int chip7_disc(float const *e, float const *d, float const *a, float const *b, float t, float r, int most)
{
	static float const around[CHIP7_SIDES][2] = { { .92387953f, .38268343f }, { .38268343f, .92387953f }, { -.38268343f, .92387953f }, { -.92387953f, .38268343f }, { -.92387953f, -.38268343f }, { -.38268343f, -.92387953f }, { .38268343f, -.92387953f }, { .92387953f, -.38268343f } };
	float q[16][3], c[3]; int i, x;

	r *= 1.0823922f;		/* the disc lies in the figure of eight corners */
	for (x = 0; x<3; x++) c[x] = e[x] + d[x]*t;
	for (i = 0; i<CHIP7_SIDES; i++) for (x = 0; x<3; x++) q[i][x] = c[x] + r*(a[x]*around[i][0] + b[x]*around[i][1]);
	return chip7_solid(0, q, CHIP7_SIDES, c, r*1.001f + 1e-4f, chip7_visited + most, 0);
}

static __attribute__((noinline)) int chip7_prove(float const *e, float const *o, float radius, float *share)
{
	float d[3], a[3], b[3], l = square_root(chip7_far(e, o)), slope, wide, end; int x, pass, k;

	if (!(l>CHIP7_BALL + radius + 1.f) || !(l<2000.f)) return FALSE;
	for (x = 0; x<3; x++) d[x] = (o[x] - e[x]) / l;
	{	/* two directions across */
		float h;

		if (d[2]<.9f && d[2]>-.9f) { h = 1.f / square_root(d[0]*d[0] + d[1]*d[1]); a[0] = -d[1]*h; a[1] = d[0]*h; a[2] = 0.f; }
		else { h = 1.f / square_root(d[1]*d[1] + d[2]*d[2]); a[0] = 0.f; a[1] = -d[2]*h; a[2] = d[1]*h; }
		b[0] = d[1]*a[2] - d[2]*a[1]; b[1] = d[2]*a[0] - d[0]*a[2]; b[2] = d[0]*a[1] - d[1]*a[0];
	}
	slope = (radius - CHIP7_BALL) / l; wide = 1.f / square_root(1.f - slope*slope);
	end = l - radius - .1f - 4e-6f*l*l;		/* the last: what the chip's depth cannot tell apart */
	if (*share>0.f && *share*l<end && chip7_disc(e, d, a, b, *share*l, (CHIP7_BALL + slope**share*l)*wide, CHIP7_ONE)) goto found;	/* where it was last time */
	chip7_stretches = 0; { int before = chip7_visited; chip7_visited = 0; chip7_line(0, e, d, CHIP7_BALL, end, 0); k = chip7_visited; chip7_visited += before; if (k>CHIP7_ONE) return FALSE; }
	for (pass = 0; pass<4; pass++)
	{
		int i, best = NONE; float longest = .1f, from;

		for (i = 0; i<chip7_stretches; i++) if (chip7_stretch[i][1] - chip7_stretch[i][0]>longest) { best = i; longest = chip7_stretch[i][1] - chip7_stretch[i][0]; }
		if (best==NONE) return FALSE;
		from = chip7_stretch[best][0]; chip7_stretch[best][1] = from;
		for (k = 0; k<3; k++)
		{
			static float const at[3] = { .5f, .2f, .8f }; float t = from + longest*at[k];

			if (k && longest<.5f) break;
			if (chip7_disc(e, d, a, b, t, (CHIP7_BALL + slope*t)*wide, CHIP7_ONE)) { *share = t / l; goto found; }
		}
	}
	return FALSE;
found:
	return chip7_clear(e, o, (radius>CHIP7_BALL ? radius : CHIP7_BALL)*wide);
}

/* some more corners of one list, to know how far they are from their bones */
static __attribute__((noinline)) void chip7_reach_some(int list, struct model const *model)
{
	struct port_parts const *parts = &port_part_lists[list]; int count = parts->count[0] + parts->count[1] + parts->count[2];

	if (chip7_job.list==NONE) { chip7_job.list = list; chip7_job.part = chip7_job.corner = 0; chip7_job.most = 1e-3f; }
	if (chip7_job.list!=list) return;
	while (chip7_job.part<count)
	{
		struct model_geometry_part const *part = parts->first[chip7_job.part].part; unsigned short const *index; char const *corners; int step = SLIM8_SIZE(&part->vertex_buffer); long all = part->triangle_buffer.count + 2;

		if (part->triangle_buffer.type!=_triangle_buffer_type_precompiled_strip || part->vertex_buffer.type!=_rasterizer_vertex_type_model_compressed || !part->triangle_buffer.hardware_format || !part->vertex_buffer.hardware_format) goto never;
		index = (unsigned short const *)(((unsigned long const *)part->triangle_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		corners = (char const *)(((unsigned long const *)part->vertex_buffer.hardware_format)[1] & 0x7ffffff | 0x80000000);
		for (; chip7_job.corner<all; chip7_job.corner++)
		{
			char const *v = corners + step*index[chip7_job.corner]; int two = *(short const *)(v + step - 2)!=32767, k;

			if (chip7_view.corners--<=0) return;
			for (k = 0; k<=two; k++)
			{
				int bone = ((unsigned char const *)v)[step - 4 + k]; real_point3d at; float far_;

				if (bone % 3 || bone/3>=model->nodes.count) goto never;
				matrix4x3_transform_point(&TAG_BLOCK_GET_ELEMENT(&model->nodes, bone/3, struct model_node)->runtime_default_inverse_matrix, (real_point3d const *)v, &at);
				far_ = square_root(at.x*at.x + at.y*at.y + at.z*at.z);
				if (!(far_<1000.f)) goto never;
				if (far_>chip7_job.most) chip7_job.most = far_;
			}
		}
		chip7_job.part++; chip7_job.corner = 0;
	}
	chip7_reach[list] = chip7_job.most*1.001f + .002f; chip7_job.list = NONE; chip7_stats[6]++;
	return;
never:
	chip7_reach[list] = -1.f; chip7_job.list = NONE;
}

static void chip7_new_list(int list) { chip7_reach[list] = 0.f; if (chip7_job.list==list) chip7_job.list = NONE; }

static void chip7_look(void)
{
	float const *eye = &global_window_parameters.camera.position.x; int x;

	if (chip7_bsp!=global_collision_bsp_get() || chip7_tags!=port_tags_changed) chip7_level();
	if (chip7_view.frame!=render.frame_index) { chip7_view.frame = render.frame_index; chip7_view.work = CHIP7_ON>1 ? CHIP7_ON*100 : CHIP7_WORK;	/* 2 and more: hundreds of nodes a picture, to try */ chip7_view.corners = CHIP7_CORNERS; }
	for (x = 0; x<3; x++) chip7_view.eye[x] = eye[x];
	chip7_view.open = chip7_usable && render.cluster_index!=NONE && chip7_open(0, eye, 2.f*global_window_parameters.camera.z_near, 0);
	if (!chip7_view.open) chip7_stats[7]++;
}

extern boolean port_fog_screen_drawn(void);	/* rasterizer_xbox_environment_fog.c; the first model of a picture asks this anyway */

static int chip7_hidden(long object_index, struct port_parts const *parts, struct model const *model, real_matrix4x3 const *nodes, struct render_model_effect const *effect, unsigned long flags)
{
	int list = parts - port_part_lists, count = parts->count[0] + parts->count[1], i, k, x, n = model->nodes.count; struct chip7_proof *p; float reach, far_, radius; struct port_part const *part;

	if (flags & (FLAG(_render_model_shadow_bit) | FLAG(_render_model_first_person_bit) | FLAG(_render_model_immediate_bit)) || object_index==NONE || !nodes || n<=0 || count<=0 || port_fog_screen_drawn() || effect->type!=_render_model_effect_type_none ||
		effect->modifier_shader || rasterizer_model_cortana_hack || render.camera.mirrored || global_window_parameters.camera.mirrored || global_window_parameters.rasterizer_target!=_rasterizer_target_render_primary) return FALSE;
	chip7_stats[0]++;
	if (chip7_view.frame!=render.frame_index || chip7_bsp!=global_collision_bsp_get() || chip7_tags!=port_tags_changed || chip7_far(chip7_view.eye, &global_window_parameters.camera.position.x)!=0.f) chip7_look();
	if (!chip7_view.open) return FALSE;
	p = &chip7_proofs[object_index & (CHIP7_TABLE - 1)];
	if (p->object!=object_index) { if (chip7_view.work<=0) { chip7_stats[5]++; return FALSE; } p->object = object_index; p->radius = 0.f; p->share = 0.f; p->spare = .02f; p->again = render.frame_index; p->wait = 12; }
	far_ = p->radius>0.f ? chip7_far(p->eye, chip7_view.eye) : 1e30f;
	if (!(far_<CHIP7_BALL*CHIP7_BALL*.99f) && (render.frame_index - p->again<0 || chip7_view.work<=0)) return FALSE;
	reach = chip7_reach[list];
	if (reach<=0.f) { if (reach==0.f) chip7_reach_some(list, model); return FALSE; }
	if (far_<CHIP7_BALL*CHIP7_BALL*.99f)
	{
		for (i = 0; i<n; i++) { float room = p->radius - reach*nodes[i].scale; if (!(room>0.f) || !(nodes[i].scale>0.f) || !(chip7_far(&nodes[i].position.x, p->centre)<room*room)) break; }
		if (i==n)
		{
			if (far_<CHIP7_BALL*CHIP7_BALL*.36f || chip7_view.work<=0 || render.frame_index - p->again<0) goto hidden;	/* else a new one, before this one is no longer good */
			k = TRUE;
		}
		else { k = FALSE; if (render.frame_index - p->again<0 || chip7_view.work<=0) return FALSE; }
	}
	else k = FALSE;
	{
		float low[3], high[3], centre[3], share = p->share;

		for (x = 0; x<3; x++) low[x] = high[x] = (&nodes[0].position.x)[x];
		for (i = 1; i<n; i++) for (x = 0; x<3; x++) { float v = (&nodes[i].position.x)[x]; if (v<low[x]) low[x] = v; if (v>high[x]) high[x] = v; }
		for (x = 0; x<3; x++) centre[x] = (low[x] + high[x])*.5f;
		for (i = 0, radius = 0.f; i<n; i++) { float r = square_root(chip7_far(&nodes[i].position.x, centre)) + reach*nodes[i].scale; if (!(nodes[i].scale>0.f)) return FALSE; if (!(r<=radius)) radius = r; }
		if (p->radius>0.f && !k && far_<CHIP7_BALL*CHIP7_BALL*.99f) p->spare = .3f;	/* it is not where it was: it moves */
		radius += p->spare;
		chip7_visited = 0; chip7_stats[2]++;
		x = chip7_prove(chip7_view.eye, centre, radius, &share);
		chip7_view.work -= chip7_visited + 20; chip7_stats[4] += chip7_visited;
		if (!x)
		{
			p->again = render.frame_index + p->wait + (object_index & 7);
			if (p->wait<48) p->wait *= 2;	/* most of these stand in plain view */
			if (k) goto hidden;		/* the old one is still good */
			p->radius = 0.f;
			return FALSE;
		}
		chip7_stats[3]++;
		for (x = 0; x<3; x++) { p->eye[x] = chip7_view.eye[x]; p->centre[x] = centre[x]; }
		p->radius = radius; p->share = share; p->wait = 12;
	}
hidden:
	/* its pictures stay in memory, or come in, as if it had been drawn */
	for (i = 0, part = parts->first; i<count; i++, part++) for (k = 0; k<4; k++) if (part->map[k]) _texture_cache_bitmap_get_hardware_format(part->map[k], FALSE, TRUE);
	chip7_stats[1]++;
	return TRUE;
}
