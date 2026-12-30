/* 1920x1080: a second 16-bit screen buffer after all, taken and given back while the game runs. Included by output.h.

   With one screen buffer the chip waits for a refresh before every copy (output.h), on average half a refresh of 33 ms. With two it copies
   into the one that is not shown and goes on with the next picture; it waits only when it is faster than the screen. The picture is the
   same. The price is 4288 KB which the textures have otherwise (texture_pieces_code.h).

   Both lie in the memory Direct3D took for its two buffers, 2 x 1080 lines without a gap. The chip reads 16 dots past the end of the picture
   and shows them again and again as the first line (port_tile1080). With one buffer that place is kept black. With two:
   O_second_screen_1080 = 1: the buffers as Direct3D places them. Behind the first lies the first line of the second, whose last 16 dots are
      made black; behind the second lies memory of somebody else, so the first line can show dots in every other picture.
   O_second_screen_1080 = 2: both are shown from one line earlier on, and the copy goes one line up. The first line, which is not seen, needs
      no memory then, and behind each is a black line. This trusts that the first line in memory is never seen.
   Needs: port_second_screen_set only between two pictures, with the memory out of the texture cache (port_texmem_screen). */
enum { SCREEN_LINE = 4096, SCREEN_SIZE = SCREEN_LINE * 1080 };
/* 0: not possible now, ask again after the next picture */
int port_second_screen_set(int on)
{
	struct port_tile t = { 0, 0, 0, SCREEN_LINE, 0, 0 };
	unsigned long *d, *s, a = (port_spare_screen & 0x3ffffff) - ONE_SCREEN_SIZE, up = on == 2 ? SCREEN_LINE : 0;
	if (on == port_second_screen) return 1;
	if (!port_spare_screen || !(d = third_buffer_quiet())) return 0;
	s = d + D3D_BUFFERS / 4; /* [1] drawn next, [7] on the screen */
	if (port_second_screen && s[7] != a && s[7] != a - SCREEN_LINE) return 0;
	if (on && port_second_screen) return port_second_screen_set(0);
	D3D_BLOCK_UNTIL_VERTICAL_BLANK(); /* the tile changes under the picture that is shown */
	if (port_tiles[3].memory)
	{
		t.memory = (void *)(a | 0x80000000);
		t.size = on ? 2 * SCREEN_SIZE : ONE_SCREEN_SIZE;
		port_SetTile(3, 0);
		port_SetTile(3, &t);
		port_tiles[3] = t;
	}
	if (on)
	{
		memset((char *)(a | 0xF0000000) + SCREEN_SIZE, 0, SCREEN_SIZE);
		if (up) memset((char *)(a | 0xF0000000) + SCREEN_SIZE - SCREEN_LINE, 0, SCREEN_LINE);
		s[1] = a + SCREEN_SIZE - up;
		s[7] = a - up;
		port_log("1080: two screen buffers at %08X %08X", s[7], s[1]);
	}
	else
	{
		memset((char *)(a | 0xF0000000) + SCREEN_SIZE, 0, ONE_SCREEN_SIZE - SCREEN_SIZE);
		s[1] = s[7] = a;
		port_log("1080: one screen buffer again");
	}
	port_second_screen = on;
	port_surface_again();
	return 1;
}
