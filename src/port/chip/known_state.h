/* What the graphics chip has been told, as far as the functions in d3d_fast.c told it: option known_state leaves out commands that would only repeat it.
   Each repeated constant, viewport, program mode or place of corners makes the chip's corner unit finish what it has first; repeated texture state costs its place in the stream.
   Nobody else in this program writes these registers while programs (not the library's own corner processing) are in use; the library does when an antialiased picture is
   shown, so everything is forgotten once per picture, and whenever the library's own corner processing is chosen (loading screen). */
static struct
{
	u32 constant[192][4]; u8 known[192];	/* 58 and 59 are the viewport's: the chip keeps both in one place */
	u32 form[16], place[16], place_known, form_known;
	u32 texture[4][3], texture_known;	/* one bit per stage: address mode, control, filter */
	u32 source[4][2], source_known;		/* one bit per stage: where the texture is, its format */
	u32 lights, lights_known, mode, mode_known, view_known;
	int program;
} chip __attribute__((aligned(16)));
void port_xdk_forget_textures(void) { chip.source_known = 0; }
void port_xdk_forget(void)
{
	u32 i; for (i = 0; i < 192 / 4; i++) ((u32 *)chip.known)[i] = 0;
	chip.place_known = chip.form_known = chip.texture_known = chip.source_known = chip.lights_known = chip.mode_known = chip.view_known = 0;
}
#define SAME(bit) (chip.program && PORT_TIGHT(O_known_state) & (bit))
