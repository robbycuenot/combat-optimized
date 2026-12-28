/* gen64 <film.rgb> <rowsall.txt> <table out>: the motion table for the whole film */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
typedef unsigned char u8;
int i61_init(void);
void i61(u8 *, int, const int *, u8 *);
void clk(int n) {}
extern u8 GC[2][640], GP[];
extern int GN_;
enum { HH = 480, Y0 = 0, VH = 384, FS = 640 * 480 * 3, CS = 640 * HH * 3, P = 12, MX = 120000 };
static u8 *F;
static double worst(int a, int b)
{
	double w = 0;
	for (int y = 0; y < 480; y += 8)
		for (int x = 0; x < 640; x += 8)
		{
			int s = 0;
			for (int j = 0; j < 8; j++)
			{
				u8 *p = F + (size_t)a * FS + ((y + j) * 640 + x) * 3, *q = p + ((long)b - a) * FS;
				for (int i = 0; i < 24; i++) s += abs(p[i] - q[i]);
			}
			if (s > w) w = s;
		}
	return w / 192;
}
static double mean(int a, int b)
{
	double s = 0;
	for (int i = 0; i < 480 * 1920; i++) s += abs(F[(size_t)a * FS + i] - F[(size_t)b * FS + i]);
	return s / (1920 * 480);
}
typedef struct {
	u8 fa, fb;
	short ty, sy, sb;
} ent;
int main(int c, char **v)
{
	FILE *f = fopen(v[1], "rb");
	F = malloc((size_t)FS * 481);
	int n = fread(F, FS, 481, f), i, k, (*R)[3] = malloc(481 * 12);
	f = fopen(v[2], "r");
	for (i = 0; i < n; i++)
		if (fscanf(f, "%d %d %d", R[i], R[i] + 1, R[i] + 2) != 3) return 1;
	ent *E = calloc(n, 8);
	int last = -1, nr = 0, na = 0, nm = 0;
	for (i = 0; i < n; i++)
	{
		if (last < 0 || worst(i, last) >= 1)
		{
			E[i].fa = 1;
			last = i;
			nr++;
		}
		if (i < n - 1)
		{
			if (i == 149)
				E[i].fb = 0;
			else if (mean(i, i + 1) >= .35)
				E[i].fb = 2, last = -1, nm++;
			else if (worst(i + 1, last) >= 1)
				E[i].fb = 1, last = -1, na++;
		}
		for (k = 0; k < 3; k++) (&E[i].ty)[k] = R[i][k] < 0 ? -1 : R[i][k] - Y0 < 0 ? -1 : R[i][k] - Y0;
	}
	u8 *M = mmap(0, (size_t)n * MX, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	for (k = 0; k < P; k++)
		if (!fork())
		{
			u8 *pair = malloc(CS * 2), *o = malloc(CS);
			i61_init();
			int cnt = 0;
			for (i = 0; i < n; i++)
				if ((E[i].fb == 2 || (i && E[i - 1].fb == 2)) && cnt++ % P == k)
				{
					int g = i < n - 1 ? i : i - 1, r[6], q;
					for (q = 0; q < 2; q++)
					{
						memcpy(pair + q * CS, F + (size_t)(g + q) * FS + Y0 * 1920, CS);
						r[q] = E[g + q].ty;
						r[2 + q] = E[g + q].sy;
						r[4 + q] = E[g + q].sb;
					}
					memset(GC, 0, 1280);
					GN_ = 0;
					i61(pair, g, r, o);
					if (GN_ > MX - 700)
					{
						fprintf(stderr, "big\n");
						_exit(1);
					}
					u8 *m = M + (size_t)i * MX;
					memcpy(m, GC[i - g], 640);
					if (E[i].fb == 2)
					{
						*(int *)(m + 640) = GN_;
						memcpy(m + 644, GP, GN_);
					}
				}
			_exit(0);
		}
	while (wait(0) > 0);
	f = fopen(v[3], "wb");
	fwrite("COFILM01", 1, 8, f);
	long tot = 8, mv = 0, cols = 0;
	for (i = 0; i < n; i++)
	{
		u8 *m = M + (size_t)i * MX, b[1000];
		int x, nn = 0;
		fwrite(E + i, 8, 1, f);
		for (x = 0; x < 640; x++)
			if (m[x])
			{
				int a = x;
				while (x < 640 && m[x] && x - a < 250) x++;
				b[1 + nn * 3] = a & 255;
				b[2 + nn * 3] = a >> 8;
				b[3 + nn * 3] = x - a;
				nn++;
				if (nn > 250) return 2;
				cols += b[nn * 3];
			}
		b[0] = nn;
		fwrite(b, 1, 1 + nn * 3, f);
		tot += 9 + nn * 3;
		if (E[i].fb == 2)
		{
			int z = *(int *)(m + 640);
			u8 h[3] = { z, z >> 8, z >> 16 };
			fwrite(h, 1, 3, f);
			fwrite(m + 644, 1, z, f);
			tot += z + 3;
			mv += z;
		}
	}
	fclose(f);
	printf("%ld marked columns\n", cols);
	printf("drawn originals %d of %d, moving in-betweens %d, plain ones %d; table %ld bytes, motion %ld\n", nr, n, nm, na, tot, mv);
	return 0;
}
