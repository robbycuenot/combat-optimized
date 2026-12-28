# The intro film's motion table

`src/port/film/film_motion.tab` says how things move between the pictures of the game's intro film, and which pictures need work at all. With it the console can draw the pictures in between by itself, from the player's own `intro.bik`. The table contains no picture and no part of the film.

To make it again (Linux, clang; needs the film's 481 pictures as raw 640x480 RGB, from your own copy):

    ffmpeg -i intro.bik -f rawvideo -pix_fmt rgb24 film.rgb
    clang -O3 -march=native -ffast-math -w -include clk.h -c motion.c && clang -O3 -march=native -ffast-math -w -include clk.h gen.c motion.o -lm -o gen
    ./gen film.rgb rows.txt film.tab

`rows.txt`: for every picture, the rows of the time code and of the small symbol drawn over the film, or -1 where there are none. The code that uses the table on the console is in `src/port/film/film_make.c`, the player in `src/port/film/film_play.c`.

`drive.py` plays a finished `intro.film` from drives of different speeds and shows where one is too slow.
