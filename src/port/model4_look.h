/* What the drawing of a model's part needs to know of its shader, in 128 bytes (four lines): in the map it lies scattered over ten lines of the shader. What never changes is worked out beforehand:
   the glow that does not blink, the texture that stands still. Made when a shader is first drawn on a map; b30 has 142 of them. Apart from "shader" (the key, and where a blinking glow and a moving
   texture are looked up) there are only numbers in it. Needs shaders.h and draw3_model.h */
#pragma once
struct model4_look
{
	struct shader const *shader;
	short type; word flags;
	real translucency;
	signed char diffuse_change_color_source, self_illumination_color_source; boolean blinks, still;
	/* 16 */
	long base_map, detail_map, multipurpose_map, reflection_map;
	/* 32 */
	real_rgb_color glow;		/* if it does not blink */
	real detail_u, detail_v;	/* detail_map_scale, and times detail_map_v_scale */
	real_vector2d map_scale;
	signed char detail_function, detail_mask, unused[2];
	/* 64 */
	real_argb_color perpendicular, parallel;
	/* 96 */
	real reflection_falloff_distance, reflection_cutoff_distance;
	real cosine, sine, u, v;	/* of the texture, if it is still */
	long unused2[2];
};
typedef char model4_look_size[sizeof(struct model4_look)==128 ? 1 : -1];
enum { MODEL4_LOOKS = 256, MODEL4_LOOK_HEADS = 1024 };
extern struct model4_look *model4_looks;		/* 32 KB, taken when the first model is drawn; [0] is not used */
extern unsigned char model4_look_heads[MODEL4_LOOK_HEADS];
extern int model4_look_tags;
struct model4_look const *model4_look_find(struct shader const *shader);
#define MODEL4_LOOK_HEAD(shader) (((unsigned long)(shader) >> 2 ^ (unsigned long)(shader) >> 9 ^ (unsigned long)(shader) >> 15) & (MODEL4_LOOK_HEADS - 1))

static __inline struct model4_look const *model4_look_get(struct shader const *shader)
{
	if (model4_look_tags==port_tags_changed)
	{
		struct model4_look const *look = &model4_looks[model4_look_heads[MODEL4_LOOK_HEAD(shader)]];

		if (look->shader==shader) return look;
	}
	return model4_look_find(shader);
}
static __inline void model4_look_ahead(struct shader const *shader)
{
	if (model4_looks)
	{
		char const *look = (char const *)&model4_looks[model4_look_heads[MODEL4_LOOK_HEAD(shader)]];

		TOUCH(look); AHEAD(look + 32); AHEAD(look + 64); AHEAD(look + 96);
	}
}
