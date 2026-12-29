/* How far does a moving light reach? Option light_fade. Included by rasterizer_xbox.c, before the lights are looked at (light_triangles.h).
   The light is multiplied by a picture of 32 x 32 x 32 points, two radii wide, that fades it out with the distance. Its outermost points are black, but the walls were looked for with room for
   any picture (1.08 radii). Here the picture is looked at once for each map: nothing but black further out than .967 radii, and hardly anything just inside. Then no place further out than
   LIGHT_FADE_REACH gets .45 / 255 or more, whether the chip takes the nearest point or something between eight of them: the first pixel stage has 8 bits, so nothing is left.
   Only where the finest mipmap is used; for the others the old room stays (the steps in light_triangles.h). */
static __attribute__((noinline)) boolean light_fade_known(void)
{
	extern int port_tags_changed; static int tags; static boolean known, asked; struct bitmap_data *b; unsigned long *h; unsigned long const *d; unsigned long four = 0; long i; int k; float square[32];

	if (asked && tags == port_tags_changed) return known;
	b = bitmap_group_try_and_get_bitmap(global_rasterizer_data->distance_attenuation.index, 0);
	h = b ? (unsigned long *)_texture_cache_bitmap_get_hardware_format(b, TRUE, TRUE) : 0;
	if (!h) return FALSE;		/* not there yet: ask again */
	asked = TRUE; tags = port_tags_changed; known = FALSE;
	if ((h[3] & 0xfff0ff00) != 0x55500100) return FALSE;		/* 32 x 32 x 32, one byte for a point */
	for (i = 0; i < 32; i++) { float x = (i + .5f) / 16.f - 1.f; square[i] = x * x; }
	for (d = (unsigned long const *)(0x80000000 | h[1]), i = 0; i < 32 * 32 * 32; i++, four >>= 8)
	{	/* the bits of the three places take turns. Four points are read at a time: this memory can be slow */
		int x = 0, y = 0, z = 0; float far;
		if (!(i & 3)) four = d[i >> 2];
		if (!(four & 255)) continue;
		for (k = 0; k < 5; k++) { x |= (i >> (3 * k) & 1) << k; y |= (i >> (3 * k + 1) & 1) << k; z |= (i >> (3 * k + 2) & 1) << k; }
		far = square[x] + square[y] + square[z];
		if (far > .81f && (far > .9352f || (float)(four & 255) > (.978f - square_root(far)) * 250.f)) return FALSE;
	}
	return known = TRUE;
}
