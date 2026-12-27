/* The widescreen intro film: made once on the console from the player's own intro.bik (film_make.c), kept on the hard drive, played by film_play.c.
   The file, E:\combat-optimized\intro.film: a block of 4096 bytes that starts with struct film_file_head, then one piece per picture: its size in bytes, 0 when it is the picture before again,
   3600 words with two bits for each 4x4 block (from the lowest on), then what the blocks need: 0 nothing, as in the picture before; 1 nothing, as the block above; 2 the four bytes of pattern, colours as
   above; 3 all eight bytes. Lossless, a third of the size */
#pragma once
enum { FILM_MARK = 0x34314D46, FILM_PART = 0x54524150, FILM_VERSION = 1, FILM_W = 1280, FILM_H = 720, FILM_BW = 320, FILM_BLOCKS = 57600, FILM_WORDS = 3600, FILM_DXT = 460800,
	FILM_LARGEST = 4 + 14400 + FILM_DXT, FILM_DATA = 4096, FILM_FILM = 10727656 /* bytes of the intro.bik this is made for */, FILM_PICTURES = 481 };
#define FILM_SUM 0xB8FA1CDDu	/* of that file */
struct film_file_head { unsigned mark, version, film, fps, pictures /* in the file */, done /* of the film's 481 */, end /* of the file so far */; };
enum { FILM_OK, FILM_STOPPED, FILM_DRIVE, FILM_MEMORY, FILM_OTHER /* not the film this is made for */ };
struct film_job
{
	unsigned long from[2], to[2];		/* two pieces of memory: 20 MB, 6 MB */
	int fps; int volatile stop, picture;	/* picture: how far it is */
	struct film_file_head head;		/* head.done: go on from there */
	int (*put)(unsigned at, void const *from, unsigned n);
	int (*save)(void);			/* writes the head */
};
