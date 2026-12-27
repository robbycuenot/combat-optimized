/* The widescreen intro film: made once on the console from the player's own intro.bik (film14.c), kept on the hard drive, played by film17.c.
   The file, E:\combat-optimized\intro.film: a block of 4096 bytes that starts with struct film14_head, then one piece per picture: its size in bytes, 0 when it is the picture before again,
   3600 words with two bits for each 4x4 block (from the lowest on), then what the blocks need: 0 nothing, as in the picture before; 1 nothing, as the block above; 2 the four bytes of pattern, colours as
   above; 3 all eight bytes. Lossless, a third of the size */
#pragma once
enum { FILM14_MARK = 0x34314D46, FILM14_PART = 0x54524150, FILM14_VERSION = 1, FILM14_W = 1280, FILM14_H = 720, FILM14_BW = 320, FILM14_BLOCKS = 57600, FILM14_WORDS = 3600, FILM14_DXT = 460800,
	FILM14_LARGEST = 4 + 14400 + FILM14_DXT, FILM14_DATA = 4096, FILM14_FILM = 10727656 /* bytes of the intro.bik this is made for */, FILM14_PICTURES = 481 };
#define FILM14_SUM 0xB8FA1CDDu	/* of that file */
struct film14_head { unsigned mark, version, film, fps, pictures /* in the file */, done /* of the film's 481 */, end /* of the file so far */; };
enum { FILM14_OK, FILM14_STOPPED, FILM14_DRIVE, FILM14_MEMORY, FILM14_OTHER /* not the film this is made for */ };
struct film14_job
{
	unsigned long from[2], to[2];		/* two pieces of memory: 20 MB, 6 MB */
	int fps; int volatile stop, picture;	/* picture: how far it is */
	struct film14_head head;		/* head.done: go on from there */
	int (*put)(unsigned at, void const *from, unsigned n);
	int (*save)(void);			/* writes the head */
};
