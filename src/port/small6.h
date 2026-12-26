/* Small savings in the picture's small parts, one bit of option small6 each (0: everything as before):
   1 HUD pictures: pixels where the picture is empty are thrown away before the blender reads and writes them   2 ... and only the box around what is not empty is drawn
   4 sky layers: pixels with alpha 0 are thrown away   8 a sky layer whose alpha is 1 everywhere is not blended
   16 decals out of view are not drawn   32 reflection masks: pixels multiplied by 1 are thrown away   64 lens flares with alpha 0 are not drawn
   The functions are in rasterizer_xbox_decals.c. */
#pragma once
#define SMALL6(bit) (port_opt[O_small6] & (bit))
struct small6_picture { struct bitmap_data const *bitmap; long pixels; short x0, y0, x1, y1; short known, pure; };		/* box of what is not empty, ends not included; pure: nowhere more colour than alpha */
struct small6_picture const *small6_picture(struct bitmap_data const *bitmap);
void small6_forget(void);						/* another level: its pictures and decals are others */
int small6_solid(int stage);						/* the texture that is set there has alpha 1 everywhere */
int small6_sky(D3DPIXELSHADERDEF const *ps, int tested);		/* for a layer of the sky that is blended by its alpha */
