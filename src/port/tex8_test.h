#ifdef TEX8_TEST
#ifdef DISK9_LOANTEST	/* younger than the frozen game */
int bsp8_n, port_depth_lent, port_narrow, port_color16; unsigned bsp8_room_start, bsp8_room_end; void port_wait_note(int a, unsigned b, unsigned c, unsigned d) { }
#endif
/* everything that must hold, looked at once a picture; and every way in and out, in turn */
static void tex8_must(int ok, int line) { if (!ok) { *(volatile int *)(0xdead0000 + line) = 0; } }
#define MUST(x) tex8_must(!!(x), __LINE__)
static void tex8_check(void)
{
	struct data_iterator it; struct texture_datum *t; static unsigned long lo[1408], hi[1408]; int n = 0, i, k;

	data_iterator_new(&it, xbox_texture_cache_globals.textures);
	while (t = (struct texture_datum *)data_iterator_next(&it))
	{
		struct bitmap_data *b = t->bitmap; unsigned long at, end; int home = 0;

		MUST(b->cache_block_index == it.index);
		if (!b->base_address) { for (i = 0; i < tex8_listed && b != &tex8_runs[i].wall; i++) ; MUST(i < tex8_listed || (b >= port_loan && b < port_loan + PORT_LOANS)); continue; }
		at = (unsigned long)b->base_address; end = at + MAX(rasterizer_xbox_bitmap_get_pixel_data_size(b), b->pixels_size);
		MUST((t->texture.Data & 0x3ffffff) == (at & 0x3ffffff)); MUST(tex8_address(lruv_block_get_address(xbox_texture_cache_globals.cache, it.index)) == (char *)at);
		home = at >= (unsigned long)xbox_texture_cache_globals.base_address && end <= (unsigned long)xbox_texture_cache_globals.base_address + TEX8_MAIN * 0x4000;
		for (i = 0; i < tex8_listed; i++) home += at >= (unsigned long)tex8_runs[i].at && end <= (unsigned long)tex8_runs[i].at + tex8_runs[i].pages * TEX8_PAGE;
		MUST(home == 1);
		for (k = n++; k && lo[k - 1] > at; k--) { lo[k] = lo[k - 1]; hi[k] = hi[k - 1]; }
		lo[k] = at; hi[k] = end;
	}
	for (i = 1; i < n; i++) MUST(lo[i] >= hi[i - 1]);
}
void port_tex8_test(void)
{	/* the frozen game's cache cut to TEX8_MAIN pages of 16 KB; behind it, 256 KB apart, the pieces */
	static int pictures; static byte *loan[2]; char *behind = (char *)xbox_texture_cache_globals.base_address + (TEX8_MAIN + 16) * 0x4000;

#ifdef DISK9_LOANTEST
	behind = (char *)0x81000000;	/* only their numbers count: the runner reads no textures */
#endif
	if (!pictures) { port_texture_pages = TEX8_MAIN; lruv_resize(xbox_texture_cache_globals.cache, TEX8_MAIN * 4); port_slim8_at = (unsigned long)behind; port_slim8_size = TEX8_SLIM * 1024; port_tex8_level(); if (TEX8_GAP) port_texture_run_add(behind + (TEX8_SLIM + 256) * 1024, TEX8_GAP * 1024); }
	pictures++; tex8_check();
#ifdef DISK9_LOANTEST	/* agents/disk9.loan.sh: a checkpoint every 90 pictures, its copies held for 12: how often is there room, and from textures how old? */
	{
		static byte *l9[8]; static int on9; extern int port_loan9(byte **, int, unsigned long); char b[64]; int n = 0, i, k = pictures % 90;
		if (on9 && k == 12) { port_texture_loan_end(); on9 = 0; }
		if (k == 0)
		{
			on9 = DISK9_LOANTEST == 2 ? port_loan9(l9, 4, 288 * 1024) : port_texture_loan(l9, 4, 288 * 1024);
			b[n++] = 'L'; b[n++] = 'O'; b[n++] = 'A'; b[n++] = 'N'; b[n++] = ' '; b[n++] = on9 ? 'y' : 'n'; b[n++] = ' ';
			for (i = 0; i < 4; i++) { b[n++] = '0' + port_loan_ages[i] / 10 % 10; b[n++] = '0' + port_loan_ages[i] % 10; b[n++] = ' '; } b[n++] = 10;
			{ long r; __asm__ volatile("int $0x80" : "=a"(r) : "0"(4), "b"(1), "c"(b), "d"(n) : "memory"); }
		}
	}
#endif

#ifdef TEX8_STRESS
	port_tex8_wait();	/* before each of these; afterwards the runner's own mark again, or Direct3D would reuse commands not yet read */
	switch (pictures % 40)
	{
	case 8: port_texture_run_back(behind); MUST(tex8_count == (TEX8_GAP ? 1 : 0)); break;
	case 12: port_tex8_level(); MUST(tex8_count == (TEX8_GAP ? 2 : 1)); break;
	case 16: texture_cache_flush(); break;
	case 20: MUST(texture_cache_steal_memory(0x200000) != NULL); MUST(tex8_listed == 0); texture_cache_return_memory(); MUST(tex8_listed == tex8_count); break;
	case 24: if (port_texture_loan(loan, 2, 0x20000)) { MUST((char *)loan[0] < behind && (char *)loan[1] < behind); } break;
	case 28: port_texture_loan_end(); break;
	case 32: tex8_close(); MUST(port_tex8_pages == 0); break;
	case 36: port_tex8_level(); if (TEX8_GAP) port_texture_run_add(behind + (TEX8_SLIM + 256) * 1024, TEX8_GAP * 1024); break;
	}
#endif
	**(unsigned long **)(*(char **)0x192390 + 0x3f0) = *(unsigned long *)(*(char **)0x192390 + 0x1c) - 2;
	tex8_check();
}
#endif
