/* places: every level of the campaign keeps its unpacked copy in the game's own folder, D:\cache\<level>.map, when that is on a hard drive
   with room to spare (option O_level_cache). The six places on Z: are full and hold two levels of the campaign. Included by
   cache_files_windows.c; tested on the PC with places_test/places_test.py. A file has exactly the level's size and is written by the same
   thread as the places on Z:. Its header counts, and must be the same, byte for byte, as that of the packed map in D:\maps (name, build,
   size, checksum): it is zero from before the file gets its size until everything behind it is on the disk. A file without it is written
   over, never read. Only two of the files are ever open: the level that is played and one that is copied or was played before. In memory
   they follow the six: numbers 6 and 7. Names of files come from the list below and from nowhere else. D:\maps is only read. */
enum { PLACES = 2, PLACES_FIRST = NUMBER_OF_CACHED_MAP_FILES, PLACES_LEVELS = 10, PLACES_SECTOR = 512, PLACES_HEADER = 2048 };
#define PLACES_KEEP_FREE 0x80000000ui64 /* so much stays free for others */
static char const places_level[PLACES_LEVELS][4] = { "a10", "a30", "a50", "b30", "b40", "c10", "c20", "c40", "d20", "d40" };
static struct cached_map_file places_map[PLACES]; /* handle: open; header: zero while the file is not good */
static boolean places_absent[PLACES_LEVELS]; /* looked for already, nothing of use there: not looked for again */
static boolean places_broken; /* an error while writing: nothing more is written there until the next start */
static boolean places_blocking, places_stopped, places_checked;
static real places_reached; /* how far the bar is: it does not go back when the copy has to begin again on Z: */
static unsigned long places_start;
static OVERLAPPED places_overlapped;
static volatile long places_answer;
static boolean places_silent; /* the drive did not answer in 10 s: no more questions about D:, the answer may still come */
struct places_string {
	unsigned short length, maximum;
	char *buffer;
};
struct places_object {
	void *root;
	struct places_string *name;
	unsigned long attributes;
};
__declspec(dllimport) long __stdcall NtOpenSymbolicLinkObject(void **, struct places_object *);
__declspec(dllimport) long __stdcall NtQuerySymbolicLinkObject(void *, struct places_string *, unsigned long *);
__declspec(dllimport) long __stdcall NtFlushBuffersFile(void *, void *);
__declspec(dllimport) long __stdcall NtClose(void *);

#pragma clang attribute push( \
	__attribute__((minsize, noinline)), apply_to = function) /* memory is short, and none of this runs during play */
static int places_level_of(char const *name)
{
	int i;

	for (i = 0; i < PLACES_LEVELS; i++)
		if (!_stricmp(name, places_level[i])) return i;
	return NONE;
}
static void places_path(int level, char *path) { sprintf(path, "d:\\cache\\%s.map", places_level[level]); }
static boolean places_copying(int k)
{
	return cache_file_globals.copy_in_progress && cache_file_globals.copying_to_map_file_index == PLACES_FIRST + k;
}

/* is D: a folder of the hard drive? Asked once. A disc, also one that Stellar makes of a file, is \Device\CdRom0; partitions 2 to 5 are the
   system's and Z: */
static boolean places_drive(void)
{
	static char const disk[] = "\\device\\harddisk0\\partition";
	static int answer;
	char target[272];
	struct places_string s;
	struct places_object o;
	void *h;
	long bad;
	int n = sizeof(disk) - 1, part;

	if (answer) return answer == 1;
	answer = 2;
	s.buffer = "\\??\\D:";
	s.length = 6;
	s.maximum = 7;
	o.root = NULL;
	o.name = &s;
	o.attributes = 0x40;
	target[0] = 0;
	if (NtOpenSymbolicLinkObject(&h, &o) >= 0)
	{
		s.buffer = target;
		s.length = 0;
		s.maximum = sizeof(target) - 1;
		bad = NtQuerySymbolicLinkObject(h, &s, NULL) < 0;
		NtClose(h);
		target[bad || s.length >= sizeof(target) ? 0 : s.length] = 0;
	}
	if (!_strnicmp(target, disk, n))
	{
		for (part = 0; target[n] >= '0' && target[n] <= '9' && part < 100; n++) part = part * 10 + target[n] - '0';
		if (part == 1 || part >= 6) answer = 1;
	}
	port_log(
		answer == 1 ? "map places: levels are kept in D:\\cache, %s" : "map places: not on D:, no folder of the hard drive: '%s'", target);
	return answer == 1;
}
/* 64 bits: a partition of 2 TB */
static boolean places_free(ULONGLONG *bytes)
{
	ULARGE_INTEGER mine, all, whole;

	if (!GetDiskFreeSpaceEx("d:\\", &mine, &all, &whole)) return FALSE;
	*bytes = mine.QuadPart;
	return TRUE;
}
static void places_end(int k)
{
	struct cached_map_file *map_file = &places_map[k];

	if (map_file->handle && map_file->handle != INVALID_HANDLE_VALUE) CloseHandle(map_file->handle);
	map_file->handle = INVALID_HANDLE_VALUE;
	memset(&map_file->header, 0, sizeof(map_file->header));
}
/* one that is neither played nor written to; an empty one first */
static int places_unused(void)
{
	int k, best = NONE;

	for (k = 0; k < PLACES; k++)
	{
		if (cache_file_globals.open_map_file_index == PLACES_FIRST + k || places_copying(k)) continue;
		if (best == NONE || !places_map[k].header.name[0]) best = k;
	}
	return best;
}
static void __stdcall places_answered(unsigned long error_code, unsigned long bytes, OVERLAPPED *overlapped)
{
	places_answer = error_code == ERROR_SUCCESS && bytes == PLACES_HEADER ? 1 : 2;
}
/* reads or writes a header. Never "again until it works", as cached_map_issue_async_request does: a full or broken disk stays so */
static boolean places_header(HANDLE handle, struct cache_file_header *header, boolean writing)
{
	int tries;

	if (places_silent) return FALSE;
	memset(&places_overlapped, 0, sizeof(places_overlapped));
	places_answer = 0;
	for (tries = 0; !(writing ? WriteFileEx(handle, header, PLACES_HEADER, &places_overlapped, places_answered)
							  : ReadFileEx(handle, header, PLACES_HEADER, &places_overlapped, places_answered));
		tries++)
	{
		unsigned long error_code = GetLastError();

		if (tries >= 100 || (error_code != ERROR_NOT_ENOUGH_MEMORY && error_code != ERROR_NO_SYSTEM_RESOURCES)) return FALSE;
		SleepEx(1, TRUE);
	}
	for (tries = 0; !places_answer && tries < 1000; tries++) SleepEx(10, TRUE);
	if (!places_answer) places_silent = places_broken = TRUE;
	return places_answer == 1;
}
/* what is on the disk now, compared with the packed map's header */
static boolean places_look(int k, struct cache_file_header const *original)
{
	struct cached_map_file *map_file = &places_map[k];

	memset(&map_file->header, 0, sizeof(map_file->header));
	if (GetFileSize(map_file->handle, NULL) == (unsigned long)original->size && places_header(map_file->handle, &map_file->header, FALSE) &&
		!memcmp(&map_file->header, original, sizeof(*original)))
		return TRUE;
	memset(&map_file->header, 0, sizeof(map_file->header));
	return FALSE;
}
static boolean places_original(char const *name, struct cache_file_header *header)
{
	return cache_file_read_header_from_dvd(name, header) && header->scenario_type == _scenario_type_solo && !_stricmp(header->name, name) &&
		header->size > PLACES_HEADER && header->size < LARGE_CACHED_MAP_FILE_SIZE && !(header->size & PLACES_SECTOR - 1);
}
/* cached_map_files_find_map asks here for a level that is not on Z:. The disk is touched once per level at most, and only for names in the
   list */
static short places_find(char const *name)
{
	struct cache_file_header original;
	char path[32];
	HANDLE handle;
	int level = places_level_of(name), k;

	if (level == NONE || !port_opt[O_level_cache]) return NONE;
	for (k = 0; k < PLACES; k++)
	{
		if (places_copying(k))
		{
			if (!_stricmp(cache_file_globals.copying_to_map_file_name, name)) return NONE;
		}
		else if (!_stricmp(places_map[k].header.name, name))
			return PLACES_FIRST + k;
	}
	if (places_absent[level] || !places_drive() || places_silent || (k = places_unused()) == NONE) return NONE;
	places_path(level, path);
	handle = CreateFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_OVERLAPPED, NULL);
	if (handle != INVALID_HANDLE_VALUE)
	{
		places_end(k);
		places_map[k].handle = handle;
		if (places_original(name, &original) && places_look(k, &original))
		{
			port_log("map place: '%s' is ready, %s", name, path);
			return PLACES_FIRST + k;
		}
		port_log("!map place: %s is unfinished or of another game", path);
		places_end(k);
	}
	places_absent[level] = TRUE;
	return NONE;
}
/* a place for a level that has to be copied; NONE: on Z:, as ever */
static short places_prepare(char const *name, struct cache_file_header const *header)
{
	char path[32], why[64];
	ULONGLONG free_bytes, old = 0;
	HANDLE handle;
	int level = places_level_of(name), k;
	struct cache_file_header original;
	unsigned long since = GetTickCount();

	if (level == NONE || !port_opt[O_level_cache] || !places_drive()) return NONE;
	if (places_broken)
	{
		port_log("map place: '%s' not on D:, there was an error before", name);
		return NONE;
	}
	if (!places_original(name, &original) || memcmp(&original, header, sizeof(original)))
	{
		port_log("map place: '%s' not on D:, an unusual map", name);
		return NONE;
	}
	if ((k = places_unused()) == NONE) return NONE;
	places_end(k);
	places_path(level, path);
	handle = CreateFile(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_OVERLAPPED, NULL);
	if (handle != INVALID_HANDLE_VALUE && (old = GetFileSize(handle, NULL)) == 0xffffffff)
		old = 0; /* of no use, else places_find had taken it: its room counts as free */
	if (!places_free(&free_bytes))
	{
		sprintf(why, "free space unknown");
		goto no;
	}
	if (free_bytes + old < PLACES_KEEP_FREE + (unsigned long)header->size)
	{
		sprintf(why, "only %lu MB free", (unsigned long)(free_bytes >> 20));
		goto no;
	}
	if (handle == INVALID_HANDLE_VALUE)
	{
		CreateDirectory("d:\\cache", NULL);
		handle = CreateFile(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_NO_BUFFERING | FILE_FLAG_OVERLAPPED, NULL);
		if (handle == INVALID_HANDLE_VALUE)
		{
			port_log("map place: '%s' not on D:, no file can be made there, code %lu", name, GetLastError());
			return NONE;
		}
	}
	/* first the zero header, then the size: a new file may lie where an old copy was, and that one's header is a good one */
	if (!places_header(handle, &places_map[k].header, TRUE) || NtFlushBuffersFile(handle, &places_overlapped) < 0)
	{
		sprintf(why, "it cannot be written to");
		places_broken = TRUE;
		goto no;
	}
	if (SetFilePointer(handle, header->size, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER || !SetEndOfFile(handle) ||
		GetFileSize(handle, NULL) != (unsigned long)header->size || NtFlushBuffersFile(handle, &places_overlapped) < 0)
	{
		sprintf(why, "no room for the file, code %lu", GetLastError());
		goto no;
	}
	if (!places_free(&free_bytes) || free_bytes < PLACES_KEEP_FREE)
	{ /* counted in whole clusters now */
		sprintf(why, "less than 2 GB would stay free");
		goto no;
	}
	places_map[k].handle = handle;
	places_absent[level] = TRUE; /* until it is finished */
	port_log(
		"map place: '%s' to %s, %lu MB stay free, made in %lu ms", name, path, (unsigned long)(free_bytes >> 20), GetTickCount() - since);
	return PLACES_FIRST + k;
no:
	port_log("map place: '%s' not on D:, %s", name, why);
	if (handle != INVALID_HANDLE_VALUE)
	{ /* one of the ten names in D:\cache, and of no use */
		CloseHandle(handle);
		DeleteFile(path);
	}
	places_absent[level] = TRUE;
	return NONE;
}
/* the thread has ended: is the file good? */
static boolean places_check(int k)
{
	struct cache_file_header original;

	if (places_checked) return places_map[k].header.name[0] != 0;
	places_checked = TRUE;
	memset(&places_map[k].header, 0, sizeof(places_map[k].header));
	if (places_map[k].handle != INVALID_HANDLE_VALUE && NtFlushBuffersFile(places_map[k].handle, &places_overlapped) >= 0 &&
		places_original(cache_file_globals.copying_to_map_file_name, &original))
		return places_look(k, &original);
	return FALSE;
}
/* the copy to D: went wrong: the same level again, to Z:, behind the same loading screen. Or it was stopped, and now somebody waits for it:
   again, to D: */
static short places_again(real *progress)
{
	char name[sizeof(cache_file_globals.copying_to_map_file_name)], path[32];
	int k = cache_file_globals.copying_to_map_file_index - PLACES_FIRST;
	real reached = MAX(places_reached, *progress);

	strcpy(name, cache_file_globals.copying_to_map_file_name);
	port_log(places_stopped ? "map place: the copy of '%s' was stopped, once more" : "map place: the copy of '%s' to D: failed, now to Z:",
		name);
	if (!places_stopped) places_broken = TRUE;
	cache_copy_end();
	texture_cache_return_memory();
	places_end(k);
	places_path(places_level_of(name), path);
	DeleteFile(path);
	cache_file_globals.copy_in_progress = FALSE;
	cache_file_globals.copying_to_map_file_index = NONE;
	if (!cache_files_precache_map_begin(name, places_blocking) || !cache_file_globals.copy_in_progress) return _cached_map_file_failed;
	*progress = places_reached = PIN(reached, 0.f, 1.f);
	return _cached_map_file_in_progress;
}
/* cache_files_precache_map_end, for a place on D:. A copy that was stopped leaves its file, without a header, for the next time */
static void places_finish(int k)
{
	if (places_check(k))
		places_absent[places_level_of(cache_file_globals.copying_to_map_file_name)] = FALSE;
	else
		places_end(k);
}
#pragma clang attribute pop
