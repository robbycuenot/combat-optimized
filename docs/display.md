# Display: modes, flat drawing, setup and film

This part decides how large the picture is, how the flat things (HUD, text, menus) are fitted to it, and how the finished picture reaches the television. It also holds the settings, the setup before the first menu and the enhanced intro film.

Paths beginning with `port/` are our own code, in `src/port/` of this repository. Paths beginning with `source/` are the decompiled game with our changes, see [Our code and the game's](architecture.md#6-how-our-code-is-included). Options are explained in [options.md](options.md).

Words used here:
- **Stellar**: a replacement for the console's system software. It offers video modes the original does not have.
- **HUD**: the displays drawn over the game, such as ammunition, health and the motion sensor.
- **DXT1, DXT5**: packed texture formats of the graphics chip, in blocks of 4x4 dots.
- **Player build**: compiled with `PORT_PLAYER`. It has no debug link and no test player. Things marked *test build* are not in it.

## 1. Settings
The settings are in the main menu under SETTINGS, DISPLAY SETTINGS. ABOUT, next to it, shows the version of the build (`port/system/version.h`). In a level or a match, SETTINGS in the pause menu opens the same page without the film.

| Setting | Choices | Default for players | Takes effect |
|---|---|---|---|
| RESOLUTION | 1080P (experimental), 720P, 540P, 480P | 480P | after a restart |
| SHAPE | 16:9, 4:3 BARS, 4:3 DIRECT | 4:3 DIRECT (up to 0.85.0: 16:9) | after a restart |
| FRAME COUNTER | OFF, ON | OFF | at once |
| TARGET FRAME RATE | 15 FPS, 20 FPS, 30 FPS, 60 FPS | 60 FPS | at once |
| DETAIL | FULL, DYNAMIC, REDUCED | FULL | at once |
| SMOKE | FULL, LIGHT | FULL | at once |
| GRAPHICS CHIP | 233 MHZ, 266 MHZ | 233 MHZ, the original speed | at once |
| FIELD OF VIEW | 50, 60, 70, 80, 90, 100 | 70, the original | at once |
| ENHANCED INTRO | OFF, ON | OFF | at the next start; made first if needed |

- DYNAMIC lowers the shading detail for a moment when the frame rate would be missed. REDUCED does so always for a fixed set of drawing steps. "Coarser" means that 2x2 dots share one shading result, while edges and depth keep every dot.
- At 1080 lines only 15 and 30 can be chosen, because the output takes 30 pictures per second and 20 would not come out even. The choice for the other resolutions is kept.
- The file is `E:\halo-display.cfg`: a mark, a count of 7, then ten whole numbers. The count stays 7 so that older builds can still read the file. A value outside its range is ignored.
- A restart starts the same program file again. Before that the chip's clock is put back, a level copy that is under way is ended, and a checkpoint that is still being written is finished.
- **A restart from inside a level** first stores the last checkpoint in the player's profile, exactly as SAVE AND QUIT does, so CAMPAIGN goes on from there. A level played by two is never stored, in the original either; the question says so.
- **The pause menu's page** cannot use the main menu's pieces, because a level's file has none of them. It is made in memory from the pause menu's own box, bar and letters. In split screen it is laid out for half the height.
- **In a match** (split screen, system link) every player has a pause menu of their own, and the game goes on behind it. The page is laid out for a whole, a half or a quarter of the screen when it is opened. There is one page and one set of choices, so a second player is turned away while it is open. The levels of matches have fewer menu pieces than those of the campaign; the page and the question are made from what is there. A restart first leaves the match as LEAVE GAME does, so the other consoles know. System link was not tried with a second console.
- **FIELD OF VIEW** is counted as the game counts it: 70 is its own number for the Master Chief, and a 16:9 picture shows more to the sides at each of them. It changes the first person view, the view behind a vehicle and the one after a death. Through a scope everything is as large as ever, and cutscenes keep their cameras. The game itself allows 90 at most; the limit is 120 now (`source/camera/observer.h`). At 110 the ends of the arms can be seen, so 100 is the widest.
- **Resetting with the buttons** (`port_settings_rescue`): BACK and the right stick pressed in, held for 5 seconds. Up to 0.84.1 it was both sticks. The game uses each of the two (scores, scope), but nobody holds both for that long. It is looked for whenever the controllers are read, so it also works during the intro film. Everything goes back: 480P, 4:3 DIRECT, 60 FPS, full detail, the original chip speed, the original film. 4:3 rather than 16:9, because 16:9 can be the 854x480 mode, which not every television knows. The first start uses the same shape for that reason. In a level the progress since the last SAVE AND QUIT is lost.

Files: `port/menu/display_settings.c`, `port/menu/settings_screens.h` (menu pages), `port/menu/settings_panel.h` (pause menu), `port/system/port.h` (names of the settings).

The menu pages are copies of the game's own menu elements, made in memory from the player's map. No map file is changed.

## 2. Modes
The original draws and shows 640x480. We draw every dot of the chosen mode directly; nothing is enlarged at the end.

| RESOLUTION, SHAPE | With Stellar | Without Stellar | Screen buffers |
|---|---|---|---|
| 480P, 16:9 | 854x480 | 640x480, squeezed; the television must stretch it to 16:9 | 3 |
| 480P, 4:3 BARS | 640x480 inside 854x480 | 640x480 | 3 |
| 480P, 4:3 DIRECT | 640x480 | 640x480 | 3 |
| 540P, 16:9 | 960x540 | 1280x720 | 3 (720 lines: 2, or 3) |
| 540P, 4:3 BARS | 720x540 inside 960x540 | 960x720 inside 1280x720 | 3 (720 lines: 2, or 3) |
| 540P, 4:3 DIRECT | 720x540 | 960x720 inside 1280x720 | 3 (720 lines: 2, or 3) |
| 720P, 16:9 | 1280x720 | 1280x720 | 2, or 3 |
| 720P, 4:3 BARS | 960x720 inside 1280x720 | the same | 2, or 3 |
| 720P, 4:3 DIRECT | 960x720 | 960x720 inside 1280x720 | 2, or 3 |
| 1080P (experimental) | 1920x1080, sent as whole pictures with Force 1080p30 | not tested | 1 |

All modes but the original one need an HD (component) cable, and the matching mode must be allowed in the dashboard: 480p for up to 540 lines, 720p, or 1080i. If the chosen size cannot be sent, the game uses 640x480 at 60 full pictures per second, as long as 480p is allowed. If that is not allowed either, it uses the original output. In the original output the frame counter is not shown and the HUD, letters and logo are not redrawn.

**How a mode is found.** `port_choose_mode` in `port/display/output.h` asks Direct3D what the cable and dashboard allow. The modes of Stellar are missing from Direct3D's table. `port_mode_wide` in `port/menu/display_settings.c` looks for the mode's number in the system software's own list in memory. If it is there, one unused 720x480 line of Direct3D's table is replaced with it. If it is not, nothing is changed and the next mode is used.

**4:3 DIRECT and its trial.** A television may not know 960x720 or 720x540. The first start after "Restart" is a trial. It counts as passed after three seconds of play (90 game steps). Opening the settings in the main menu counts too, because the player must see the picture for that. If the game is started again before either happens, it goes back to bars.

**4:3 bars.** The picture is drawn in the middle of the wide screen buffers. The distance on the left is rounded, because the chip only accepts certain starting places; it once stopped with another value. The black sides are cleared in the first eight pictures only.

**Telling the adapter the shape.** One bit in the number of a mode (0x10000000) says 16:9. The system software of Stellar passes it to the XboxHD+ adapter with every mode. Its own list has all extra modes without the bit, also the wide ones, so `port_mode_wide` adds it for sizes wider than 4:3. Without it a television (TCL 65S41R, picture size "Direct") squeezed 854x480 to 4:3; with it the picture is right. The size and the timing stay the same. The HDMI shape label that a capture device reads does not show the difference: it is empty for 854x480 either way.

**640x480 and 1280x720** are standard modes. Stellar puts modes of its own in their place, and takes the shape of 640x480 from the console's setting, so on a console set to widescreen a television stretched our 4:3 picture. Adding or removing the bit in the standard number does not help: Stellar would no longer know it. The game sets its mode twice at the start, so `port_mode_shape` asks the second time which mode the first became, and takes that one with the right bit: 4:3 for 640x480, 16:9 for 1280x720. Without Stellar the standard number stays. The adapter's registers were read for 640x480, 854x480, 960x540 and 1280x720.

**Memory.** One screen buffer takes 1680 KB at 854x480, 2176 KB at 960x540 and 3600 KB at 1280x720 (computed from the code). The depth buffer has about the same size. The texture cache gives up the room.

**1080 lines (experimental).** The console has 6.75 times as many dots to draw as at 640x480, so this is slow: often about 15 pictures per second, and about 9 in the heaviest scenes. Below 15 the game itself slows down, because one turn of the main loop never counts for more than 1/15 s, as in the original. 720P or 480P is better for playing.

- The console's own 1080 mode is interlaced. Stellar's setting "Force 1080p30" sends it as 30 whole pictures per second. That is the most there can be, and a picture that is late waits for the next of the 30, so the rate drops from 30 to 15.
- The game draws into a 32-bit picture of its own, which is copied to a screen buffer with 16-bit colour (`O_one_screen_1080`), so nothing tears.
- There are two such screen buffers (`O_second_screen_1080`, `port/display/second_screen.h`). With one, the chip had to wait for a refresh before every copy, and the rate jumped between 30, 15 and 10. With two it goes on with the next picture. The second one takes 4.2 MB from the textures. When textures find no room for 30 pictures in a row, it is given back until the level ends.
- Two more switches are off: `O_early_copy_1080` lets the copy with one buffer begin a few ms before the refresh (`port/display/early_copy.h`), and `O_steps_per_picture` keeps the game's speed below 15 pictures per second (`port/system/slow_turns.h`).
- Stellar's "Force 1080p30" begins reading the next picture one line too late (chip register 0x680808 holds 1083). The television then shows 16 dots of the end again and again as its first line, and the picture sits one line too low, without its last line. Direct3D also believes that the mode is interlaced and shows the buffer from its second line on whenever the encoder says "odd field", which puts the first line of the memory behind it at the bottom. When the game finds exactly these timings it sets 1082 and switches the field shift off (`port_first_line`). With any other timings those 16 dots are painted black.
- Textures have less room than at other resolutions, so large ones are softer in places with many of them. See [when the cache is full](memory-and-disk.md#when-the-cache-is-full-o_softer_textures-default-3).
- Options exist to draw fewer dots and stretch them (`O_narrow_1080`).

## 3. Showing the picture
**Third screen buffer.** With two buffers, a picture that is a little late waits for the next refresh, and the chip stands still meanwhile. With three it can go on. Up to 540 lines Direct3D is asked for three. At 720 lines there is no gap-free run of memory for three. `port/display/third_buffer.h` therefore takes the third one from anywhere else and adds it to Direct3D's list after the start. The option `O_third_buffer` says how many 16 KB pages of texture memory it may cost (225 by default). If that is not enough there are two buffers. One battle at 1280x720, 266 MHz, went from 32.3 to 38.6 pictures per second with the third buffer and the memory savings that make room for it; the buffer alone was not measured.

**Changing the drawing surface.** Direct3D changes from the small shadow surface to the main one without waiting. In rare cases the chip used the line length of the small surface with the address of the large one, wrote past the end of memory and stopped. `port_surface_again` in `port/display/output.h` sends line length and address a second time. Measured on a console with 100 times as many changes as usual: it stopped after 5000 pictures without this, and ran 19000 with it. The picture is the same.

**No tearing.** In play every picture waits for the refresh. Only the benchmark of the *test build* shows late pictures at once.

**Refresh rate.** The code knows 60 and, for 1080 lines, 30. A 50 Hz console is treated as 60, as in the original.

Files: `port/display/output.h`, `port/display/third_buffer.h`, `source/rasterizer/xbox/rasterizer_xbox.c`.

## 4. Flat drawing in widescreen
The original places everything flat in 640x480. On a 16:9 screen that would be a third too wide.

- Every flat element is made narrower by the picture's width factor. It keeps to a side: left, centre or right (`port_anchor`). HUD elements take the side from the corner they belong to, so ammunition stays at the edge.
- Elements that belong together keep one side (`port_anchor_locked`). The scales in the sniper rifle's scope, for example, stay with the scope instead of moving to a corner.
- Full-screen covers such as fades fill the screen. Original films keep their 4:3 shape (`port_keep_shape`).
- At 854 dots the factor is exactly 854/640, not 4/3. With 4/3 letters lay up to half a dot beside their place and showed the edge of the next letter.
- In split screen each part of the screen is treated the same way. The savings that need the whole screen switch themselves off there.

Files: `port/display/widescreen.h`, `source/interface/hud.c`, `source/interface/hud_draw.c`, `source/interface/hud_unit.c`, `source/interface/hud_nav_points.c`, `source/interface/ui_widget.c`, `source/interface/interface.c`, `source/rasterizer/rasterizer_text.c`, `source/rasterizer/xbox/rasterizer_xbox_dynavobgeom.c`.

## 5. Sharp HUD, letters and menu pictures
The HUD's pictures are made for 640x480 and drawn dot by dot, without a filter. At 540 and 720 lines this gives uneven edges. We redraw them on the console, at the size they have on the screen, from the player's own maps. This is an agreed difference from the original. At 480 lines only the logo is replaced.

| What | How | Limit of work | File |
|---|---|---|---|
| HUD shapes | The soft edge of the picture says where the outline runs. It is made steep between the darkest and brightest neighbours, looked at in 4x4 places for each new dot. | 0.7 ms in each picture | `port/hud/sharp_shapes.h`, `port/hud/sharp_shapes_draw.h` |
| Meters (health, ammunition) | As above for the shape. The brightness is the order in which the meter fills and is taken from one dot, never mixed, so the reading stays exact. | the same | the same |
| Letters | New letters are first enlarged with a filter, then redrawn when there is time. The sheet needs no more memory than before. | the same | `port/hud/sharp_shapes_draw.h`, `source/rasterizer/rasterizer_text.c` |
| Coloured menu pictures | Hard edges are made steep; glow and shades are left alone. | 2.7 ms in each picture while one is made | `port/menu/sharp_pictures.h`, `port/menu/sharp_pictures_draw.h` |

Redrawn pictures lie in the texture cache like any other. When their place is needed they go, the original is drawn, and they are made again later. A meter still has a smooth shape in the meantime.

Option `O_sharp_pictures` (default 15): 1 smooth meters, 2 HUD pictures, 4 letters, 8 menu pictures. Limits: 48 HUD pictures of at most 256x256, and 32 menu pictures.

## 6. Savings in flat drawing
- **Motion sensor.** The original draws every mark of the last ten steps on its own, 80 and more in a battle, and sets the texture again each time. `port/hud/motion_sensor_blips.h` can put marks that follow each other with the same texture into one draw, with the same corners in the same order. Option `O_joined_blips`; it is **off** by default. Gain not measured separately.
- **Empty parts of HUD pictures.** The original also blends the empty parts. `port/hud/visible_part.h` lets the chip discard empty dots and draws only the box around what is not empty. The result is the same, because those dots add nothing. A picture is used this way only after every dot of it was looked at. Option `O_unseen_dots`, bits 1 and 2, on by default. Gain not measured separately.
- **Full texture memory.** The original draws a striped stand-in when a texture finds no room. `port/memory/softer_textures.h` loads the texture without its finest one or two levels, which needs a quarter or a sixteenth of the place. The whole texture replaces it once there is room. The softer texture is an agreed difference. Option `O_softer_textures`, on by default.

## 7. Loading screen
Each picture of the loading screen is made from the one before it: moved a little, blurred and mixed with the logo.

**Speed.** The original slept 16 ms in every picture and then waited for the screen as well. That gave 36 to 40 pictures per second. Now it only waits for the screen. With 60 FPS chosen, 1257 of 1258 pictures came on time at 480 lines and 1009 of 1010 at 720. With 30 FPS chosen it waits for two refreshes.

**The animation keeps its pace.** Every picture moves things on. At 60 each step is therefore made smaller (.6 of the original one), and brightness and fading are adjusted to match. Very small fading steps would be rounded away, so every eighth picture takes off one level of grey more. At 30 the steps are the original's. Running at 60 is an agreed difference.

**No standstill at the start.** The original waited .3 s for the old level's sounds to fade before the first picture moved. Measured, the picture stood still for .33 to .38 s. Now the fade goes on while the loading screen already runs, and the standstill is .04 to .13 s.

**Shape and memory.** The picture is read at its real size in every mode, and only the middle part for 4:3 bars. Its working textures come from a buffer that is not needed while loading, so no memory is requested at that moment.

**The frame counter** would be blurred along with everything else and leave a trail. What lies under the counter is kept, and that corner is made from the kept part.

*Test build*: the times of each step are recorded (`port_load_time`).

Files: `source/interface/progress_bar.c`, `source/sound/sound_manager.c` (`port_sound_fading`), `port/display/frame_counter.h`.

## 8. Frame counter
The counter is a slanted blue plate with digits like those of the HUD, in the corner of the screen. It is made once from straight strokes at the size of the screen's dots. After that a picture costs one draw of three rectangles from one texture. Measured on the console, it takes 5.8 µs of processor time in a picture; an earlier version took 13.1. File: `port/display/frame_counter.h`.

## 9. Setup before the first menu
The console redraws some pictures from the player's own game and keeps them on the drive. Nothing of the game is supplied by us.

**When.** Each time the menu's level loads, `port_first_start_level` looks for the logo for the current resolution, and for the film if ENHANCED INTRO is on. If something is missing, setup runs before the menu. In the original output nothing is made. The player chooses for which resolutions the logo is made; the current one is always made. If only the film is missing, work starts without questions.

**Where the memory comes from.** The menu's level leaves about 20 MB unused. While setup is needed this is not lent to textures and sounds. Setup needs at least 18 MB, or it is left out. The film borrows another 9 MB from the texture cache. A thread of low priority does the work, and the menu shows its progress.

**The logo** (`port/menu/logo_shapes.h`). The left 640x256 dots of the menu's logo are unpacked. The outlines of the letters are traced, corners are kept and the rest is smoothed. The logo is drawn again from the outlines at twice the wanted size and then shrunk. Surface and glow are handled apart from the edge. The result is corrected until shrinking it gives the original again. Work goes in tiles of 64x64 dots with a border of 24, to save memory. The menu says about a minute for each resolution.

**Files**, all in `E:\combat-optimized`:

| File | Content |
|---|---|
| `logo-480.img`, `logo-540.img`, `logo-720.img` | size, a mark for the map it came from, then the picture |
| `intro.film` | the enhanced intro film, see below |

The first word of a logo file is written last. A file that was cut off by a power loss does not count and is made again. The same happens when the map is another one.

**If it fails.** A full drive, too little memory or another version of the film gives a message, and the game goes on with its original pictures. A film that failed or was stopped with B before its first half was done sets ENHANCED INTRO to OFF, so that it is not tried at every start.

Files: `port/menu/first_start.c`, `port/menu/settings_screens.h`, `port/menu/sharp_pictures_draw.h` (loads the logo in the menu).

## 10. The enhanced intro film
The original film is 640x480 with 481 pictures at 30 per second. It fills the whole 4:3 picture. If the player wants it, the console makes a 1280x960 version with 60 pictures per second from the player's own `intro.bik`.

One film serves every setting:

| Setting | What is shown |
|---|---|
| 4:3 | the whole picture, scaled to the size of the mode |
| 16:9 | the middle 1280x720, scaled to the size of the mode; dot for dot at 720p |
| 60 pictures per second | the film's own pictures and the ones made in between |
| 30 pictures per second | the film's own pictures only |

It plays at 30 at 1080p, when the drive is too slow, or while the pictures in between are not made yet.

1280x960 is never enlarged in 480p, 540p or 720p. A film of 1920x1440 was compared: at these sizes the two differ by about 1 step of 255 on average, for more than twice the room, time and drive speed.

| | |
|---|---|
| Time to make | about 9½ minutes; the first 3½ give the film of 30 per second |
| Room on the drive | 181 MB; 200,000,000 bytes are reserved while it is made |
| Drive speed for 60 per second all the way, by calculation | about 28 MB per second |
| Drive speed for 30 per second, by calculation | about 13 MB per second |

**Slow drives.** The picture stands still for the first 4.8 seconds. In that time the player reads ahead and measures the drive. Under 20 MB per second it reads only the film's own pictures from then on, so the film plays at 30 without a visible change. From 20 to about 27 the film starts at 60 and goes on at 30 when what was read ahead runs out: the film's own pictures are read first, so only the ones in between run out. Below about 13 the picture stops for a moment in the busiest scene. `tools/film/drive.py` calculates this for a finished film.

Both ways were tried on the console with the reading slowed down on purpose. An original drive has not been tried.

### Making it
1. **Check.** Every byte of `intro.bik` goes into a checksum. Only the version the motion table was made for is accepted (10,727,656 bytes).
2. **Read.** The game's own film library decodes the pictures. The last 11 are kept.
3. **Clean and enlarge** (`port/film/film_enlarge.h`). Where nothing moves, a 4x4 block is averaged with the same block in up to five pictures before and after, which removes the film's block noise. Then it is doubled. Outlines are smoothed along their direction and made crisp, but never beyond the darkest and brightest dots around them.
4. **Pictures in between** (`port/film/film_between.h`). A table says how each 4x4 block moves from one picture to the next. The lines, symbols and time code drawn over the film are taken off first. Both neighbours are moved half the way and mixed. Then the overlay is put back, moved by its own amount.
5. **Pack.** The result is DXT1, stored without further loss in about a third of its size.

The film's own pictures are made first, about a third of the work. From then on it can be played with 30 pictures per second. B stops the work: before that point nothing is kept, after it the film stays one of 30, and the console does not go on by itself. Setting ENHANCED INTRO to OFF and to ON again makes the rest.

Work is saved every 16 pictures. After a power loss it goes on from there. The code and the motion table are separate sections of the program file and are in memory only while the film is made.

### The file
| Place | Content |
|---|---|
| 0 | head: mark, version, bytes of the source film; for both tracks the place, the pictures done and the end; "enough" when the player stopped the second one |
| 4096 on | first track: 481 pieces, the film's own pictures |
| the next full 4096 on | second track: 481 pieces, the picture after each of them |

A piece starts with its size in bytes. 0 means "the same picture again", in the second track the film's own picture. Then follow 4800 words with two bits for each of the 76,800 blocks:

| Bits | Block | Data that follows |
|---|---|---|
| 0 | as in the picture before in this track | none |
| 1 | as the block above | none |
| 2 | colours of the block above, new pattern | 4 bytes |
| 3 | new | 8 bytes |

The head is written after the pictures it counts, so what was cut off by a power loss is made again.

### Playing it
The game's own film runs on underneath, without its picture (`port/film/film_play.c`). Its sound, its clock, the buttons that skip it and what follows stay the game's.

- A thread reads ahead in pieces of 256 KB, always for the track with less in store, into the 20 MB which the menu's level leaves unused. That level is loaded before the film plays. The three textures lie there too. The texture cache would be too small for them at 720p.
- At each refresh the next picture is unpacked and copied to one of three textures.
- If pictures in between come too late three times, the rest plays at 30 pictures per second.
- If the picture is more than two refreshes away from the film's clock, it jumps to the right place.
- If the file or the memory is missing, the original film plays. If reading fails in the middle, the last picture stays and the sound goes on.

A wireless controller connects some seconds after the start, and the original stops a film then. The intro film now goes on. This is an agreed difference.

### The motion table
`port/film/film_motion.tab` contains movements and drawing hints, no picture. `tools/film` makes it on a PC from the 481 decoded pictures; its README has the commands. `rows.txt` gives the rows of the time code and symbols in each picture.

## 11. Known limits
- Setting ENHANCED INTRO to OFF does not delete the film file. To get the room back, delete `E:\combat-optimized\intro.film`.
- The film was made for one version of `intro.bik`. With any other the original film plays.
- The defaults are 16:9 whatever the dashboard says. On a 4:3 television the picture is squeezed until SHAPE is changed.
- 480P in 16:9 without Stellar is 640 dots wide, and the television has to stretch it.
- The message for a full drive and an original hard drive have not been tested.
