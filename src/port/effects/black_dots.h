/* black_dots: a picture that is added to what is behind it (flashes, sparks, fire, shields) is black around its middle and thinned by the fog; a quarter of the dots of a fight's
   nearest effects add exactly nothing, yet each of them is read, added to and written back. The last stage of the pixel program, which multiplies the colour by the fog, has its second
   half free: there it also makes the sum of the three colours. Where that is 0 every one of them is 0, and the test of the alpha drops the dot.
   The alpha is not written to the screen, so nothing else sees the sum. Included by rasterizer_xbox_transparent_geometry.c. */
extern int cloud_drawing;
#define BLACK_DOTS_NOT_NOW (cloud_drawing == 1)		/* drawn into the small picture (cloud_layers.h) they need their own alpha */
static __inline boolean black_dots(short blend, boolean fog)
{
	return port_opt[O_black_dots] && fog && (blend == _shader_framebuffer_blend_function_add || blend == _shader_framebuffer_blend_function_reverse_subtract ||
		blend == _shader_framebuffer_blend_function_max) && !(BLACK_DOTS_NOT_NOW);
}
/* color in and out of the last stage, and where the alpha comes from */
#define BLACK_DOTS_IN PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA)
#define BLACK_DOTS_OUT PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_CD_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_BLUE_TO_ALPHA)
#define BLACK_DOTS_ALPHA PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO)
#define BLACK_DOTS_PLAIN PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO)
