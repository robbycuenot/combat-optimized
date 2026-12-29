/* The enhanced intro film: made once on the console from the player's own intro.bik (film_make.c), kept on the hard drive, played by
   film_play.c. The file, E:\combat-optimized\intro.film: a block of 4096 bytes that starts with struct film_file_head, then two tracks of
   481 pieces: the film's own pictures, and the ones between, each after the film's picture of the same number. The first track alone is a
   film of 30 pictures per second. The second begins at a full 4096. A piece: its size in bytes, 0 when the picture is the one before again
   (second track: the film's own picture again), 4800 words with two bits for each 4x4 block (from the lowest on), then what the blocks
   need: 0 nothing, as in the track's picture before; 1 nothing, as the block above; 2 the four bytes of pattern, colours as above; 3 all
   eight bytes. Lossless, a third of the size */
#pragma once
enum {
	FILM_MARK = 0x34314D46,
	FILM_VERSION = 2,
	FILM_W = 1280,
	FILM_H = 960,
	FILM_BW = 320,
	FILM_BH = 240,
	FILM_BLOCKS = 76800,
	FILM_WORDS = 4800,
	FILM_DXT = 614400,
	FILM_LARGEST = 4 + 19200 + FILM_DXT,
	FILM_DATA = 4096,
	FILM_FILM = 10727656, /* bytes of the intro.bik this is made for */
	FILM_PICTURES = 481
};
#define FILM_SUM 0xB8FA1CDDu /* of that file */
struct film_file_head {
	unsigned mark, version, film, from[2] /* where the tracks begin */, done[2] /* pictures of each */, end[2] /* of each so far */,
		enough /* the player stopped the second track: do not go on by yourself */;
};
enum { FILM_OK, FILM_STOPPED, FILM_DRIVE, FILM_MEMORY, FILM_OTHER /* not the film this is made for */ };
struct film_job {
	unsigned long from[2], to[2]; /* two pieces of memory: 20 MB, 9 MB */
	int track, on;
	int volatile stop, picture; /* picture: how far it is */
	struct film_file_head head; /* head.done: go on from there */
	int (*put)(unsigned at, void const *from, unsigned n);
	int (*save)(void); /* writes the head */
};
