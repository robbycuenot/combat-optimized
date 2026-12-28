/* The console's kernel as our own files call it: files by their full name, without the drive letters of the C library. Declared here
   because the files that use it do not see the headers of the Xbox system functions. */
#pragma once
struct kernel_string {
	unsigned short length, room; /* bytes; room: with the 0 at the end */
	char *text;
};
struct kernel_object {
	void *root;
	struct kernel_string *name;
	unsigned long attributes; /* 0x40: capitals do not matter */
};
/* NtCreateFile(file, access, object, status, first size, attributes, sharing, what to do, options) */
enum {
	KERNEL_FOLDER_ACCESS = 0x100001,
	KERNEL_WRITE = 0x40100000,
	KERNEL_NORMAL = 0x80, /* attributes */
	KERNEL_SHARE_READ = 1,
	/* what to do */
	KERNEL_OPEN = 1,
	KERNEL_OPEN_OR_MAKE = 3,
	KERNEL_MAKE_NEW = 5,
	/* options */
	KERNEL_FOLDER = 0x01,
	KERNEL_WRITE_THROUGH = 0x02,
	KERNEL_PAST_CACHE = 0x08, /* whole sectors only */
	KERNEL_WAIT = 0x20, /* a call returns when it is done */
	KERNEL_FILE = 0x40,
	/* NtSetInformationFile */
	KERNEL_SET_SIZE = 20
};
#define KERNEL_READ 0x80100000ul /* access; not in an enum: those are signed */
__declspec(dllimport) long __stdcall NtCreateFile(void **file, unsigned long access, struct kernel_object *, void *status, void *size,
	unsigned long attributes, unsigned long sharing, unsigned long what, unsigned long options);
__declspec(dllimport) long __stdcall NtReadFile(void *file, void *, void *, void *, void *status, void *to, unsigned long bytes, void *at);
__declspec(dllimport) long __stdcall NtWriteFile(
	void *file, void *, void *, void *, void *status, void const *from, unsigned long bytes, void *at);
__declspec(dllimport) long __stdcall NtFlushBuffersFile(void *file, void *status);
__declspec(dllimport) long __stdcall NtSetInformationFile(void *file, void *status, void *from, unsigned long bytes, unsigned long what);
__declspec(dllimport) long __stdcall NtClose(void *);
__declspec(dllimport) extern struct kernel_string XeImageFileName[1]; /* the running default.xbe */

static __inline void kernel_name(struct kernel_object *object, struct kernel_string *name, char *text, int length)
{
	name->text = text;
	name->length = length;
	name->room = length + 1;
	object->root = 0;
	object->name = name;
	object->attributes = 0x40;
}
