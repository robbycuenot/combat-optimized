/* The motion sensor draws a square for every mark of the last ten steps, 80 and more in a battle, each as a draw of its own with its
   texture set again. Here all that follow one another with the same texture are one draw: the same two triangles for each square, corner
   for corner, in the same order. Included by rasterizer_xbox_motion_sensor.c. */
#include "port/system/library.h"
static int port_blip_kind = -1, port_blip_open; /* whose texture is set (-1: none yet); between Begin and End */
static void port_blips_done(void)
{
	if (port_blip_open) IDirect3DDevice8_End(global_d3d_device);
	port_blip_open = FALSE;
	port_blip_kind = -1;
}
static int port_blip(
	real_point2d const *position, real fade, real radius, real_rgb_color const *color, boolean custom, struct bitmap_data *bitmap)
{
	static unsigned char const order[6] = { 0, 1, 2, 0, 2, 3 };
	static unsigned long const texture[4] = { 0, 1, 1 | 1 << 16, 1 << 16 };
	real const pixel_size = 1.f / 64.f;
	real size = 4.f * pixel_size * radius, x, y, corner[4][2];
	unsigned long *d, *p;
	int i;

	if (!rasterizer_debug_options.draw_hud_motion_sensor || !rasterizer_motion_sensor_begin_said_to_draw) return FALSE;
	if (port_blip_kind != !!custom)
	{
		port_blips_done();
		rasterizer_set_texture_bitmap_data(0, bitmap);
		port_blip_kind = !!custom;
		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLELIST);
		port_blip_open = TRUE;
	}
	x = -position->x / 32.f;
	y = -position->y / 32.f;
	corner[0][0] = corner[3][0] = x - size;
	corner[1][0] = corner[2][0] = x + size;
	corner[0][1] = corner[1][1] = y + size;
	corner[2][1] = corner[3][1] = y - size;
	d = D3D_DEVICE;
	p = D3D_START_PUSH_COUNT(d, 35);
	*p++ = CHIP_COMMAND(CHIP_VERTEX_4F + 16 * D3DVSDE_TEXCOORD0, 4);
	((real *)p)[0] = fade * color->red;
	((real *)p)[1] = fade * color->green;
	((real *)p)[2] = fade * color->blue;
	((real *)p)[3] = 1.f;
	p += 4;
	for (i = 0; i < 6; i++, p += 5)
	{
		p[0] = CHIP_COMMAND(CHIP_VERTEX_2S + 4 * D3DVSDE_SPECULAR, 1);
		p[1] = texture[order[i]];
		p[2] = CHIP_COMMAND(CHIP_VERTEX_2F + 8 * VSDE_VERTEX, 2);
		((real *)p)[3] = corner[order[i]][0];
		((real *)p)[4] = corner[order[i]][1];
	}
	*d = (unsigned long)p;
	return TRUE;
}
