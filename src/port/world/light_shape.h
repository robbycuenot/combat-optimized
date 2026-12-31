/* Moving lights and shadows, what light_triangles.h (in structure_render.c) must know about them. Included by rasterizer_xbox.c after light_rectangle.h */
#include "port/world/light_job.h"
extern int lamp_shade;
static int lamp_usable(void) { return port_opt[O_light_rectangles] && port_full_window() && !global_window_parameters.camera.mirrored; }
static void lamp_view(struct lamp_job *job)		/* world to x, y, w */
{
	static int const row[3] = { 0, 1, 3 }; int i, j, k;
	for (j = 0; j < 3; j++) for (i = 0; i < 4; i++)
	{
		job->m[j][i] = i == 3 ? global_window_parameters.frustum.projection_matrix[3][row[j]] : 0.f;
		for (k = 0; k < 3; k++) job->m[j][i] += global_window_parameters.frustum.projection_matrix[k][row[j]] * global_window_parameters.frustum.world_to_view.n[i][k];
	}
}
/* how many points of the picture a ball covers at most. square: of its way from the eye */
#ifndef LAMP_WORTH
#define LAMP_WORTH 30
#endif
static float lamp_points(struct lamp_job const *job, float square, float radius)
{
	float points = PORT_OUT_W * (float)PORT_OUT_H, left = square - radius * radius, most;

	if (left <= radius * radius * .1f) return points;
	most = 3.1416f * job->lens * job->lens * radius * radius / left;
	return MIN(points, most);
}
/* option light_triangles: 1 on, 2 grazing light on flat walls (INEXACT: a point could lose one step of 255), 4 slices. 0: leave this light alone */
/* the curve of light_curve.h ends at .97 radii and has no smaller mipmaps. lamp_lit_list adds .21 radii for highlights and .08 for the light, for the picture: here a radius that comes to 1.01 with that */
extern boolean light_curve_known(void);
static __attribute__((noinline)) float lamp_curve_reach(int specular) { return !light_curve_known() ? 1.f : specular ? 1.01f / 1.21f : 1.01f / 1.08f; }
int lamp_light_job(long light_index, int specular, long count, struct lamp_job *job)
{
	struct rasterizer_light_submit_parameters const *light = &rasterizer_lights.lights[light_index]; float x, y, z;

	if (!(port_opt[O_light_triangles] & 1) || light_index < 0 || light_index >= rasterizer_lights.light_count || !lamp_usable()) return 0;
	job->radius = light->radius;
	if (specular)
	{
		if (!(light->definition->geometry.runtime_cosine_falloff_angle == -1.f || (light->definition->gel.map.index == NONE && light->definition->gel.secondary_map.index == NONE))) return 0;
		job->radius *= light->definition->geometry.specular_radius_multiplier;
	}
	if (!(job->radius > 0.f)) return 0;
	if (port_opt[O_light_curve] & 1) job->radius *= lamp_curve_reach(specular);
	lamp_view(job);
	job->light[0] = light->position.x; job->light[1] = light->position.y; job->light[2] = light->position.z; job->light[3] = 0.f;
	x = job->eye[0] = global_window_parameters.camera.position.x - light->position.x; y = job->eye[1] = global_window_parameters.camera.position.y - light->position.y; z = job->eye[2] = global_window_parameters.camera.position.z - light->position.z; job->eye[3] = 0.f;
	job->away = square_root(x*x + y*y + z*z) + job->radius;
	job->lens = global_window_parameters.frustum.projection_matrix[1][1]; if (job->lens < 0.f) job->lens = -job->lens; job->lens *= PORT_OUT_H * .5f;		/* pixels for something as wide as it is far away */
	/* is it worth a look? Points that it can cover at most, against the surfaces to look at */
	if (lamp_points(job, x*x + y*y + z*z, job->radius * 1.1f) < count * (float)LAMP_WORTH) return 0;
	job->faint = 0.f; job->specular = specular; job->slices = (port_opt[O_light_triangles] & 4) != 0;
	if (!specular && (port_opt[O_light_triangles] & 2) && port_plain_map(3))
	{	/* a wall without a bump map gets colour * (n + .0055) * 8n, n: how steeply the light falls on it; the sum of the three colours decides about the alpha test. Below this n it is less than .45 / 255 */
		float sum = light->color.red + light->color.green + light->color.blue; if (sum < 1.f) sum = 1.f;
		job->faint = (square_root(.044f*.044f + 32.f * .00176f / sum) - .044f) * (.9f / 16.f);
	}
	return 1;
}
/* points of the picture that the light can cover at most */
float lamp_worth(struct lamp_job const *job) { return lamp_points(job, job->eye[0]*job->eye[0] + job->eye[1]*job->eye[1] + job->eye[2]*job->eye[2], job->radius * 1.1f); }
/* The light of a flashlight in the player's hand: a surface adds nothing if it lies beyond this ball around the light (centre, radius), or on the far side of this plane. Its light fades out with the texture
   that lamp_lit_list knows (nothing beyond the box of 1.125 radii to each side); its highlights with the fog, which ends at one radius along the way it points */
int lamp_hand_reach(long light_index, int specular, float *ball, float *plane)
{
	struct rasterizer_light_submit_parameters const *light = &rasterizer_lights.lights[light_index];

	if (!(port_opt[O_flashlight_walls] & (specular ? 2 : 1)) || light_index < 0 || light_index >= rasterizer_lights.light_count || !(light->radius > 0.f)) return 0;
	ball[0] = light->position.x; ball[1] = light->position.y; ball[2] = light->position.z; ball[3] = light->radius * 1.96f;
	plane[0] = plane[1] = plane[2] = plane[3] = 0.f;
	if (specular)
	{
		float radius = light->radius * light->definition->geometry.specular_radius_multiplier;
		ball[3] = radius * 1.96f;
		if (!(light->definition->geometry.runtime_cosine_falloff_angle == -1.f || (light->definition->gel.map.index == NONE && light->definition->gel.secondary_map.index == NONE)))
		{
			ball[3] = 1e9f; plane[0] = light->forward.i; plane[1] = light->forward.j; plane[2] = light->forward.k;
			plane[3] = plane[0] * ball[0] + plane[1] * ball[1] + plane[2] * ball[2] + radius * 1.01f + .01f;
		}
	}
	return 1;
}
/* option lamp_shade: 1 on, 2 slices, 4 looks before the object is drawn (render_objects.c), 8 only blurs what was drawn */
int lamp_shadow_view(struct lamp_job *job) { if (rasterizer_debug_options.shadow_debug_enabled || !lamp_usable()) return 0; lamp_view(job); job->eye[0] = global_window_parameters.camera.position.x; job->eye[1] = global_window_parameters.camera.position.y; job->eye[2] = global_window_parameters.camera.position.z; return 1; }
int lamp_shadow_job(struct lamp_job *job)
{
	if (!(lamp_shade & 1) || rasterizer_debug_options.shadow_debug_enabled || !lamp_usable()) return 0;
	lamp_view(job); job->slices = (lamp_shade & 2) != 0;
	job->lens = global_window_parameters.frustum.projection_matrix[1][1]; if (job->lens < 0.f) job->lens = -job->lens; job->lens *= PORT_OUT_H * .5f;
	return 1;
}
/* does the shadow's box (4.5 radii long) cover enough of the picture that it is worth finding out how far the object really reaches? */
int lamp_shadow_large(struct lamp_job const *job, real_matrix4x3 const *matrix, float radius)
{
	float x = matrix->position.x + matrix->up.i * 1.75f * radius - global_window_parameters.camera.position.x, y = matrix->position.y + matrix->up.j * 1.75f * radius - global_window_parameters.camera.position.y, z = matrix->position.z + matrix->up.k * 1.75f * radius - global_window_parameters.camera.position.z;
	return lamp_points(job, x*x + y*y + z*z, radius * 2.f) > 60000.f;
}
/* only this part of a 128x128 picture from now on, until the next target is set */
void lamp_small_window(long x0, long y0, long x1, long y1)
{
	unsigned long *d = *(unsigned long **)0x192390, *p = ((unsigned long *(__stdcall *)(void *))0x188660)(d);
	*p++ = 0x402c0; *p++ = x0 | x1 << 16; *p++ = 0x402e0; *p++ = y0 | y1 << 16; *d = (unsigned long)p;
}
