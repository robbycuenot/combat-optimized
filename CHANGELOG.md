# Changelog

Releases are numbered 0.x.0 while this is being tested; x is the number of the build. The game shows this number under SETTINGS, ABOUT; up to 0.83.1 it showed r83 for 0.83.0. A release that only repairs one counts up the last number (r83.1 is 0.83.1). 0.83.0 is described in comparison with the original game. Details and measurements are in [docs/overview.md](docs/overview.md).

## 0.96.0 (test release)

### Faster

- Smoke right in front of the camera: smoke that is too close to be seen is no longer drawn. In moments with smoke at the camera this took 7 to 20 ms per frame off the graphics chip at 720P. In a captured picture dots differ by at most 5 of 255 steps
- Crowds: enemies, bodies on the ground and lines of sight take less work for the processor. The game goes by the same rules
- Lists for lights, shadows and the order of walls are made with less work
- Over 53 staged fights at 720P (graphics chip at 266 MHz) the processor needs 16.1 ms per frame, before 17.5. The graphics chip went from 33.4 to 32.3 ms and the frame rate from 33.2 to 34.0 per second; both are close to what two measurements of the same program differ by

## 0.95.0 (test release)

### Faster

- Fights with many moving lights (plasma, muzzle flashes): finding the walls they reach takes the processor 3 to 10 ms less per frame in heavy fights. The list used for it was too small and was made anew all the time. The picture is the same
- Drawing those lights on walls takes the graphics chip 4 to 8 ms less per frame at 720P in heavy fights: how a light fades is worked out instead of read from a picture. Few dots differ, by at most 5 of 255 steps in the places compared
- Falling snow (Assault on the Control Room, Two Betrayals): the empty part of each square is no longer drawn. 1.4 to 2.4 ms less for the graphics chip at 720P
- Walls are drawn in a better order, so less is painted twice: up to 1.2 ms less for the graphics chip at 720P. The picture is the same

## 0.94.2 (test release)

### Faster

- Looking through a scope: the blur around it takes the graphics chip less than half as long, with night vision about half. At 720P 34 frames per second became 43, at 1080P 15 became about 20 (sniper rifle, graphics chip at 266 MHz). What is sharp in the scope stays as it was, and the blur looks the same: nearly all dots are within one step of colour
- Split screen: the darkening around a scope is drawn in place. The picture is the same

### Fixed

- The pause menu in matches: the three lines sat too low, as if the first one were empty
- DISPLAY SETTINGS in a match: the sticks and buttons no longer move the player while the page is open
- 720P and 1080P: the pause menu darkens the picture up to its right and bottom edge. The last line of dots stayed bright

## 0.94.1 (test release)

### Fixed

- 1080P: the line across the top of the picture is gone. With Stellar's "Force 1080p30" the picture was sent one line too low, with leftover dots above it and its last line missing. Direct3D also moved it by a line at times, because it takes this mode for an interlaced one

## 0.94.0 (test release)

### Faster

- Reflections on bumpy walls are drawn a quicker way where the difference cannot be seen. Indoors this takes up to 4 ms off the graphics chip's work at 720P and 1.7 ms at 480P. In the places compared, a few dots differ, by at most about 10 of 255 steps
- Less is drawn that ends up covered: the picture is not cleared first, near walls and models come first, and the flashlight is only drawn on walls it reaches. The picture is the same. Up to 1.1 ms at 480P and 720P, more with the flashlight on
- 1080P (experimental): two screen buffers, so the frame rate no longer jumps between 30, 15 and 10. The first battle of The Silent Cartographer went from 15 to about 22 frames per second. In places with many textures more of them are softer than before

## 0.93.0 (test release)

### Faster

- Split screen and co-op: the game no longer waits for the graphics chip between two players' windows, and draws less that nobody sees. The picture is the same. With four players on Blood Gulch at 720P, 37 frames per second became 44 (graphics chip at 266 MHz). At 480P most views hold 60

### Fixed

- With four players the time of the graphics chip was only measured for the first two or three windows, so DYNAMIC judged it too low

## 0.92.1 (test release)

### Fixed

- Four players at 480P in 16:9: letters in the menus had a faint mark beside them, and menus were half a dot out of place
- The frame counter covered the title of the settings in the first player's part of a split screen. It is hidden while they are open there

## 0.92.0 (test release)

### New

- DISPLAY SETTINGS in the pause menu of matches: split screen and system link, in the player's own part of the screen. The match goes on meanwhile, and one player at a time can have the page open. A new resolution or shape needs a restart, and then this console leaves the match
- FIELD OF VIEW: 70 as in the original, or 50, 60, 80, 90 or 100. All players of a split screen share it. It counts in first person and in vehicles; scopes and cutscenes stay as they were

### Changed

- The settings in the pause menu have arrows beside the choices, as in the main menu

### Fixed

- 1080P: parts of the HUD and of the pause menu could be missing for a while in places with many textures. One large texture is made softer instead

## 0.91.0 (test release)

### New

- A new profile can start with all levels open, on all four difficulties. The game asks when a profile is made; NO is as in the original game
- RESOLUTION has 1080P. It is experimental and slow: often about 15 frames per second and about 9 in the heaviest scenes, where the game itself slows down. For Stellar with its setting Force 1080p30. In places with many textures, parts of the HUD or the pause menu can be missing for a while
- TARGET FRAME RATE has 15 FPS and 20 FPS, for a steady rate where 30 cannot be held

### Changed

- The frame counter has the colours and the transparency of the ammunition display

### Fixed

- Messages for the game's developers could appear over the motion tracker. They go to the log now

## 0.90.1 (test release)

### Improved

- The release notes in SETTINGS, UPDATE have headings, bold and slanted words, lists, code and tables, use the width of a 16:9 picture, and glide when scrolled

## 0.90.0 (test release)

### New

- SETTINGS, UPDATE shows the release notes of the chosen version. Up and down scroll them.

## 0.89.0 (test release)

### Fixed

- The game could freeze for good when a level was left, most likely in the first minutes after a start. The level files hold leftover numbers where the game looks up when the graphics chip last used a buffer; an unlucky one made it wait for something that never comes. The original game has the same fault

### Changed

- Reflections and moving lights no longer read textures that change nothing. Same picture; about 1 ms less work for the graphics chip in the heavy places of Keyes, up to 0.5 ms on other levels with reflections

## 0.88.0 (test release)

### Changed

- Dense dust, smoke and fire near the player are gathered in a small picture and laid over the scene once. Up to 7 ms less work for the graphics chip in the dust of a grenade. The picture is not exactly the same: differences of up to about 10 of 255, hardly visible
- Soft smoke: up to 4 ms less work for the graphics chip in heavy smoke, same picture
- Fog in the swamp of 343 Guilty Spark: 3 ms less work for the graphics chip, same picture. The original drew part of it twice
- The program is 250 KB smaller, which leaves more memory for textures, and the processor needs a little less time

## 0.87.0 (test release)

### New

- All three North American printings of the disc can be used: 2001, 2002 (Rev 1) and 2003 (Rev 2). Until now only the last one was accepted. The game on them is the same, and so is the patched file. The updater in the game accepts them too, for versions from this one on.

## 0.86.1 (test release)

### Fixed

- Skipping a cutscene could start it again, without its music, for example the jail break on The Truth and Reconciliation. It happened when the level asked for a checkpoint during the scene: that took the place of the one the skip goes back to. Such a checkpoint now waits until the scene is over. From its code, the original game does the same.

## 0.86.0 (test release)

### New

- SETTINGS, REPORT A PROBLEM: sends the logs of the last five starts with one button and shows a code to name when talking about it. Nothing is sent without that. What is sent: [docs/reports.md](docs/reports.md)
- The log has one form for every line, and the last five are kept ([docs/log.md](docs/log.md)). When the picture stands still for 15 seconds, it says where the game waits

## 0.85.2 (test release)

### Fixed

- The game could freeze in the menus at 540 and 720 lines, for example in the settings of a player profile. It happened when more than 32 of the menus' pictures had been redrawn for the resolution and the first were thrown away while the menu was being drawn
- A new player profile had all levels unlocked, as in the test version of the game our source comes from. It starts with none, as in the original. Profiles made before keep what they have

## 0.85.1 (test release)

### Changed

- The first start uses 480p in 4:3, which every television knows. It was 16:9, with Stellar a mode of 854x480 that some televisions refuse. Widescreen is under SETTINGS, DISPLAY SETTINGS, SHAPE. Who updates in the game keeps their settings

### Fixed

- Consoles with a faster processor put in: from about 1000 MHz on the game took a 60 Hz screen for 30 Hz, which would have made it run twice as fast. Not tried on such a console yet. Nothing changes for the original processor
- SETTINGS, UPDATE could say "There is not enough memory" at 720 lines after playing the campaign. The page now gets back 64 KB that saving checkpoints had kept, and needs 48 KB less

## 0.85.0 (test release)

### New

- Split screen can be started by one player alone, in every kind of game, also those with teams. Where lives are limited, the match ends when they are used up. System link still needs two consoles, as before

### Changed

- To reset the display settings when there is no picture, hold BACK and press only the right stick in, for 5 seconds. It was both sticks

## 0.84.1 (test release)

### Fixed

- SETTINGS, UPDATE said "There is not enough memory" when the picture had 720 lines. That is also the case with 540p chosen on a console that cannot send 540 lines. The page now needs 269 KB less of the memory that is short there: its buffers are in what the main menu leaves unused, or exist only while they are needed. To get this version on such a console, choose 480p first, start the game again, and update then

## 0.84.0 (test release)

One heavy battle on "The Silent Cartographer", at 854x480 with full detail and the graphics chip at 266 MHz, measured on one console:

| | 0.83.0 | 0.84.0 |
|---|---|---|
| Frames per second, average | 56.95 | 58.32 |
| Processor time per picture | 15.40 ms | 14.09 ms |
| Chip time per picture | 14.35 ms | 13.93 ms |

### New

- SETTINGS, UPDATE: the game gets a new version by itself, over a secure connection. The newest is chosen already; older ones, from 0.84.0 on, can be chosen too. See [docs/updates.md](docs/updates.md)
- Clearer words in the settings, and the version is shown as 0.84.0

### Faster

- Explosions and fire: dots that add nothing are no longer drawn. 2.6 ms less in the dust of a grenade, with the same picture
- Drawing of models, trails, decals and particles
- Characters' minds, collision with the ground, scenery at rest and new sounds, by the same rules
- The code of the game step is built smaller, and the compiler has a new profile of what runs often

### Fixed

- A damaged or foreign file `E:\halo-display.cfg` is no longer taken over as display settings
- In rare views part of the scenery was missing for one picture, on the levels c10 and d40
- Memory in large pages is now protected wherever the console's system moves a page. 0.83.1 did this for lens flares only
- With two to four players the smoke was thinned, and came back, two to four times too fast

### Memory

- Tables that lie idle give 132 KB back. The program itself is 42 KB larger than 0.83.1, so about 90 KB less is in use (calculated)

## 0.83.1 (test release)

### Fixed

- The console restarted when more than 768 lens flares were in view: in the hangar of the first level's opening film, and in the last stretch of the final drive
- The console could restart in the multiplayer lobby while waiting for players

## 0.83.0 (test release)

### New

- 854x480, 960x540 and 1280x720, in 16:9 or 4:3
- Up to 60 pictures per second; the game still runs 30 steps per second
- Display settings in the main menu and in the pause menu
- ABOUT under SETTINGS: the version, and who made this possible
- A way back when the television shows nothing: BACK and both sticks pressed in, for 5 seconds, resets the display settings
- HUD, letters, menu pictures and logo redrawn at the size of the screen, from the player's own files
- Optional enhanced intro film, 1280x960 at 60 pictures per second, made on the console from the player's own copy
- Optional frame counter
- Optional coarser shading and lighter smoke for a steadier frame rate
- Optional faster clock for the graphics chip. The original speed is the default; the faster one is the player's own risk. The program watches the temperatures and goes back if they are too high or cannot be read
- A log with a crash report on the hard disk
- A web page that patches the player's own `default.xbe`

### Faster

- Drawing of levels, models, lights, shadows, fog, smoke and particles
- Collision, characters' minds, animation, scripts and aiming help, by the same rules
- Checkpoints are written while the game goes on. The original stood still for about 120 ms
- Copying a level to the hard disk's cache: about 12 to 13 s for a large level. Level c10 took about 20.4 s before and takes 11.9 s now
- Every campaign level is unpacked only once when the drive has room for it (about 2.3 GB beside the game, 2 GB stay free)
- The loading screen shows 60 pictures per second instead of 36 to 40, and hardly stands still at its start

### Fixed

- When texture memory is full, a texture is drawn softer for a moment instead of as stripes
- A controller that connects late no longer stops the intro film
- A level copy that cannot begin or meets a damaged file ends with an error and no longer waits for ever
- The game's clock measures how often the screen refreshes and no longer takes 60 for granted

These came with 60 pictures per second and are solved:

- Exchanging a weapon, automatic checkpoints and the levelling of the view take as long as in the original
- Objects are not drawn between two places after going back to a checkpoint

### Changed on purpose

- At 60 pictures, moving things are shown up to one step (33 ms) late. The direction of the view is not
- The hard disk's cache gives up the level that was not played for the longest time, not the one that was copied first

### Known limits

- Tested on one console only
- System link has not been tested yet, neither between two consoles with this version nor with the original game
- Only one version of the game is supported
- 1280x720 does not hold 60 pictures per second in heavy scenes, and in the heaviest battles 854x480 does not either
- The full list is in [docs/overview.md](docs/overview.md#known-limits)
