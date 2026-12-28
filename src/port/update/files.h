/* files in the folder of the running program, by the kernel's names */
#pragma once
#include "port/system/kernel.h"
int snprintf(char *, unsigned, char const *, ...);
int memcmp(void const *, void const *, unsigned);
typedef struct { char s[200]; } file_name;
/* A new version runs once as NAME-update.xbe before it is NAME.xbe. The player may install another one in that same session: that is
   NAME-update2.xbe, because a running program's file cannot be replaced, and the other way round */
static char const *const file_marks[3] = { "", "-update", "-update2" };
static int file_mark(void) /* which of them the running program has */
{
	int i, k, n = XeImageFileName->length - 4;
	for (i = 2; i > 0; i--)
	{
		for (k = 0; file_marks[i][k]; k++);
		if (n > k && !memcmp(XeImageFileName->text + n - k, file_marks[i], k)) break;
	}
	return i;
}
/* name: a whole name, or 0 for NAME, that of the running program without its mark and .xbe; and with `with` behind it */
static int file_beside(file_name *f, char const *name, char const *with)
{
	int i, at = 0, dot = XeImageFileName->length;
	char const *t = XeImageFileName->text;
	for (i = 0; i < XeImageFileName->length; i++)
	{
		if (t[i] == '\\') at = i + 1;
		if (t[i] == '.') dot = i;
	}
	if (dot < at) dot = XeImageFileName->length;
	for (i = 0; !name && file_marks[file_mark()][i]; i++) dot--;
	i = snprintf(f->s, sizeof f->s, "%.*s%s%s", name ? at : dot, t, name ? name : "", with);
	return i > 0 && i < (int)sizeof f->s;
}
/* where the next version goes until it has started */
static int file_next(file_name *f) { return file_beside(f, 0, file_mark() == 1 ? "-update2.xbe" : "-update.xbe"); }
static void *file_open(file_name const *f, int write)
{
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	unsigned long io[2];
	int n = 0;
	while (f->s[n]) n++;
	kernel_name(&o, &s, (char *)f->s, n);
	return NtCreateFile(&h, write ? KERNEL_WRITE : KERNEL_READ, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, write ? KERNEL_MAKE_NEW : KERNEL_OPEN,
			   KERNEL_WAIT | KERNEL_FILE) < 0
		? 0
		: h;
}
static int file_read(void *h, unsigned long at, void *to, unsigned long n)
{
	unsigned long io[2] = { 0, 0 }, from[2] = { at, 0 };
	return NtReadFile(h, 0, 0, 0, io, to, n, from) >= 0 ? (int)io[1] : 0;
}
static int file_write(void *h, unsigned long at, void const *from, unsigned long n)
{
	unsigned long io[2] = { 0, 0 }, to[2] = { at, 0 };
	return NtWriteFile(h, 0, 0, 0, io, from, n, to) >= 0 && io[1] == n;
}
static int file_flush(void *h)
{
	unsigned long io[2];
	return NtFlushBuffersFile(h, io) >= 0;
}
static void file_delete(file_name const *f)
{
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	unsigned long io[2];
	unsigned char yes = 1;
	int n = 0;
	while (f->s[n]) n++;
	kernel_name(&o, &s, (char *)f->s, n);
	if (NtCreateFile(&h, 0x00110000 /* delete, wait */, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0) return;
	NtSetInformationFile(h, io, &yes, 1, 13);
	NtClose(h);
}
/* takes the place of a file with the new name */
static int file_rename(file_name const *f, file_name const *to)
{
	struct { unsigned long replace; void *root; struct kernel_string name; } r;
	struct kernel_string s;
	struct kernel_object o;
	void *h;
	unsigned long io[2];
	int n = 0, ok;
	while (f->s[n]) n++;
	kernel_name(&o, &s, (char *)f->s, n);
	if (NtCreateFile(&h, 0x00110000, &o, io, 0, KERNEL_NORMAL, KERNEL_SHARE_READ, KERNEL_OPEN, KERNEL_WAIT | KERNEL_FILE) < 0) return 0;
	for (n = 0; to->s[n]; n++);
	r.replace = 1;
	r.root = 0;
	r.name.text = (char *)to->s;
	r.name.length = (unsigned short)n;
	r.name.room = (unsigned short)(n + 1);
	ok = NtSetInformationFile(h, io, &r, sizeof r, 10) >= 0;
	NtClose(h);
	return ok;
}
