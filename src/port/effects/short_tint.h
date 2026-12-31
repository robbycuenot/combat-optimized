/* short_tint: shield sparks and some twenty other effects are added in a colour that turns white where their picture is bright: t * tint + t^4 * (1 - tint), times the fog. The original works that out in
   three stages of the pixel program, the fog is a fourth, and with three or four stages the chip makes half as many dots per cycle as with one or two. Two are enough: the last step (the final
   combiner) can multiply and mix as well:
     stage 1  t^2, and the sum of the three colours of t      stage 2  t^4, t * fog, and that sum * fog      last  tint * (t * fog) + (1 - tint) * (t^4 * fog)
   The sum is what black_dots.h needs: where it is 0 the dot adds nothing. Not the same to the last step, because it is rounded in other places.
   Included by rasterizer_xbox_transparent_geometry.c, after black_dots.h. Returns how many stages */
static __attribute__((noinline)) short short_tint(void)
{
	pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ONE);
	pixel_shader.PSRGBOutputs[0] = BLACK_DOTS_OUT;		/* r0: t^2, alpha of r1: the sum */
	pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY);
	pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
	pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_CD_MULTIPLY);
	pixel_shader.PSAlphaInputs[2] = pixel_shader.PSAlphaOutputs[2] = pixel_shader.PSRGBInputs[2] = pixel_shader.PSRGBOutputs[2] = 0;
	pixel_shader.PSAlphaInputs[3] = pixel_shader.PSAlphaOutputs[3] = pixel_shader.PSRGBInputs[3] = pixel_shader.PSRGBOutputs[3] = 0;
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_R1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	return 2;
}
