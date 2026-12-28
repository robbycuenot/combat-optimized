#ifdef TEXMEM_TEST
#ifdef WAIT_LOG_LOANTEST /* younger than the frozen game */
int packed_bsp_n, port_depth_lent, port_narrow, port_color16;
unsigned packed_bsp_room_start, packed_bsp_room_end;
void port_wait_note(int a, unsigned b, unsigned c, unsigned d) {}
#endif
/* everything that must hold, looked at once a picture; and every way in and out, in turn */
static void texmem_must(int ok, int line)
{
	if (!ok) { *(volatile int *)(0xdead0000 + line) = 0; }
}
#define MUST(x) texmem_must(!!(x), __LINE__)
static void texmem_check(void)
{
	struct data_iterator it;
	struct texture_datum *t;
	static unsigned long lo[1408], hi[1408];
	int n = 0, i, k;

	data_iterator_new(&it, xbox_texture_cache_globals.textures);
	while (t = (struct texture_datum *)data_iterator_next(&it))
	{
		struct bitmap_data *b = t->bitmap;
		unsigned long at, end;
		int home = 0;

		MUST(b->cache_block_index == it.index);
		if (!b->base_address)
		{
			for (i = 0; i < texmem_listed && b != &texmem_runs[i].wall; i++);
			MUST(i < texmem_listed || (b >= port_loan && b < port_loan + PORT_LOANS));
			continue;
		}
		at = (unsigned long)b->base_address;
		end = at + MAX(rasterizer_xbox_bitmap_get_pixel_data_size(b), b->pixels_size);
		MUST((t->texture.Data & 0x3ffffff) == (at & 0x3ffffff));
		MUST(texmem_address(lruv_block_get_address(xbox_texture_cache_globals.cache, it.index)) == (char *)at);
		home = at >= (unsigned long)xbox_texture_cache_globals.base_address &&
			end <= (unsigned long)xbox_texture_cache_globals.base_address + TEXMEM_MAIN * 0x4000;
		for (i = 0; i < texmem_listed; i++)
			home += at >= (unsigned long)texmem_runs[i].at && end <= (unsigned long)texmem_runs[i].at + texmem_runs[i].pages * TEXMEM_PAGE;
		MUST(home == 1);
		for (k = n++; k && lo[k - 1] > at; k--)
		{
			lo[k] = lo[k - 1];
			hi[k] = hi[k - 1];
		}
		lo[k] = at;
		hi[k] = end;
	}
	for (i = 1; i < n; i++) MUST(lo[i] >= hi[i - 1]);
}
void port_texmem_test(void)
{ /* the frozen game's cache cut to TEXMEM_MAIN pages of 16 KB; behind it, 256 KB apart, the pieces */
	static int pictures;
	static byte *loan[2];
	char *behind = (char *)xbox_texture_cache_globals.base_address + (TEXMEM_MAIN + 16) * 0x4000;

#ifdef WAIT_LOG_LOANTEST
	behind = (char *)0x81000000; /* only their numbers count: the runner reads no textures */
#endif
	if (!pictures)
	{
		port_texture_pages = TEXMEM_MAIN;
		lruv_resize(xbox_texture_cache_globals.cache, TEXMEM_MAIN * 4);
		port_slim_at = (unsigned long)behind;
		port_slim_size = TEXMEM_SLIM * 1024;
		port_texmem_level();
		if (TEXMEM_GAP) port_texture_run_add(behind + (TEXMEM_SLIM + 256) * 1024, TEXMEM_GAP * 1024);
	}
	pictures++;
	texmem_check();
/* for an offline check that is not in the repository: a checkpoint every 90 pictures, its copies held for 12: how often is there room, and
   from textures how old? */
#ifdef WAIT_LOG_LOANTEST
	{
		static byte *l9[8];
		static int on9;
		extern int port_loan_softly(byte **, int, unsigned long);
		char b[64];
		int n = 0, i, k = pictures % 90;
		if (on9 && k == 12)
		{
			port_texture_loan_end();
			on9 = 0;
		}
		if (k == 0)
		{
			on9 = WAIT_LOG_LOANTEST == 2 ? port_loan_softly(l9, 4, 288 * 1024) : port_texture_loan(l9, 4, 288 * 1024);
			b[n++] = 'L';
			b[n++] = 'O';
			b[n++] = 'A';
			b[n++] = 'N';
			b[n++] = ' ';
			b[n++] = on9 ? 'y' : 'n';
			b[n++] = ' ';
			for (i = 0; i < 4; i++)
			{
				b[n++] = '0' + port_loan_ages[i] / 10 % 10;
				b[n++] = '0' + port_loan_ages[i] % 10;
				b[n++] = ' ';
			}
			b[n++] = 10;
			{
				long r;
				__asm__ volatile("int $0x80" : "=a"(r) : "0"(4), "b"(1), "c"(b), "d"(n) : "memory");
			}
		}
	}
#endif

#ifdef TEXMEM_STRESS
	port_texmem_wait(); /* before each of these; afterwards the runner's own mark again, or Direct3D would reuse commands not yet read */
	switch (pictures % 40)
	{
	case 8:
		port_texture_run_back(behind);
		MUST(texmem_count == (TEXMEM_GAP ? 1 : 0));
		break;
	case 12:
		port_texmem_level();
		MUST(texmem_count == (TEXMEM_GAP ? 2 : 1));
		break;
	case 16: texture_cache_flush(); break;
	case 20:
		MUST(texture_cache_steal_memory(0x200000) != NULL);
		MUST(texmem_listed == 0);
		texture_cache_return_memory();
		MUST(texmem_listed == texmem_count);
		break;
	case 24:
		if (port_texture_loan(loan, 2, 0x20000)) { MUST((char *)loan[0] < behind && (char *)loan[1] < behind); }
		break;
	case 28: port_texture_loan_end(); break;
	case 32:
		texmem_close();
		MUST(port_texmem_pages == 0);
		break;
	case 36:
		port_texmem_level();
		if (TEXMEM_GAP) port_texture_run_add(behind + (TEXMEM_SLIM + 256) * 1024, TEXMEM_GAP * 1024);
		break;
	}
#endif
	**(unsigned long **)(*(char **)0x192390 + 0x3f0) = *(unsigned long *)(*(char **)0x192390 + 0x1c) - 2;
	texmem_check();
}
#endif
