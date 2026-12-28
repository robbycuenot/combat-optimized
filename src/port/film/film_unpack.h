/* one picture of the file over the one before: d is both. Returns 0 if the piece does not add up */
static int film_play_unpack(unsigned *d, unsigned const *m, unsigned n)
{
	unsigned const *o = m + FILM_WORDS, *end = (unsigned const *)((char const *)m + n);
	int i, k;
	if (n < FILM_WORDS * 4) return 0;
	for (i = 0; i < FILM_BLOCKS; i += 16, d += 32)
	{
		unsigned w = *m++;
		unsigned *q = d;
		if (!w) continue;
		if (o > end) return 0;
		for (; w; w >>= 2, q += 2) switch (w & 3)
			{
			case 1:
				q[0] = q[-2 * FILM_BW];
				q[1] = q[1 - 2 * FILM_BW];
				break;
			case 2:
				q[0] = q[-2 * FILM_BW];
				q[1] = *o++;
				break;
			case 3:
				q[0] = o[0];
				q[1] = o[1];
				o += 2;
				break;
			}
	}
	return o == end;
}
