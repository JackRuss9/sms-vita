# Changelog

## v1.2 test 5 (1 January 2027): the same picture for less work

Aimed at 30 fps with RESOLUTION at 100%. Measured with the port running on a
PC and its ARM code in an emulator, **not yet on a Vita**: the game's thread
and the other two do clearly less work a frame in Delfino Plaza (estimates in
[NOTES](NOTES.md)), and pictures of nine places come out the same but for
small differences in a few pixels (under 0.2% of them).

- SHORT SHADERS: programs with only the work the picture needs, and draws that
  the GPU can hide behind each other (most of the scenery was blended or
  alpha-tested without needing it).
- **Much less for the GPU to fill** (new in test 4). Counted in the simulation,
  Delfino Plaza blended about 12 whole screens a frame over its scenery, 7 of
  them for a light round the Shine Gate that changed nothing, and now 2; Gelato
  Beach 5 and now 1.5. SKIP WATER PASSES, SKY LAST, CLEAN FILLS.
- Fewer passes over the whole frame buffer (new in test 4): DIRECT SCREEN,
  SMALL PASSES, COPIES ON DEMAND.
- SHARED VERTICES: a third less vertices for the GPU to work out in the scenery
  (new in test 4).
- JOIN PIECES: a palm's leaves, the shadows' volumes and the bath's depth map
  were a draw each; now one for many. Delfino Plaza goes from 698 draws to 536
  and the last fight from 482 to about 290 (new in test 5).
- SHORT COMMANDS: what does not change, or stays where the game wrote it, is
  named for the other cores instead of copied (new in test 5).
- TEXTURE ORDER: textures in the GPU's own order, and two bytes a pixel or
  compressed where nothing is lost by it (new in test 5).
- The light round the Shine Gate seen from outside it, and the mirrors' sky,
  fill less of the screen (new in test 5).
- JOIN PARTICLES and TRIM PARTICLES: 30 draws of fire or smoke become one, and
  the empty corners of the large ones are not drawn (new in test 4).
- SMALL TEXTURES: a quarter of the memory for grey textures (new in test 4).
- Fixed: a model the game deforms filled the memory kept for display lists, so
  that every minute or two all the scenery was sent again in one frame (new in
  test 4).
- SKIP UNCHANGED: registers that already hold a value are not written again.
- MOVIE THREAD and FOURTH CORE: the plaza's screen (and the movies) decode on a
  thread of their own; with CapUnlocker they and the sound use the fourth core.
- Shapes, letters, the sea's waves, normal matrices and the checks between
  objects are written again for the Vita (new in test 2).
- SKIP OFF-SCREEN: pieces of the scenery outside the view are not drawn (the
  game draws whole models: a third to a half of the vertices in some views).
- BATCH SHADOWS: round shadows that do not touch on the screen are drawn together.
- MATRIX THREAD: the models' matrices are worked out on another core.
- STUDY TOUR: the game visits its stages by itself, looks round at the busiest
  places of each and writes what they cost to the log
  (`vita/tools/study_report.py` makes tables of it). At slow places it also
  measures what some of the options are worth, one by one (new in test 5).
- Fixed: a screen copy finished late, as a stage ended, could be written over
  the next stage's files in memory.
- BACKGROUND SHADERS: every shader the game is known to use is compiled once by
  a thread of low priority while you play; "SH 45%" under the frame rate shows
  how far it is. A place entered before its shaders are made still compiles
  them while it loads (new in test 2).

## v1.1 (December 2026)

- The release has the VPK, so there is no need to build it.
- The settings menu has only what most players change (SHOW FPS, SHOW RESOLUTION,
  RESOLUTION, SCREEN). The rest is in ADVANCED SETTINGS, in
  alphabetical order; so are the cheats. Your saved choices are kept.
- COASTER LAPS: the game's ride has 3 laps, not 2, so the default is 3; and 4 and 8 are now 4 and 8 (they were 6 and 12).
- The first start writes `cheats.txt` with every setting and cheat at its default.

## v1.0 (3 November 2026): the first release

The first public release: Super Mario Sunshine is playable on the PS Vita
from the opening movie to the end credits, at 18-30 fps almost everywhere
with the default settings. You build the VPK yourself from this repository
and play with your own disc image (see the [README](README.md)). No VPK is
published: a build contains the compiled game code.

### Highlights

- **The whole game, start to finish**, played through on a real Vita:
  every level, boss and movie, including the final fight in Bowser's bath.
- **18-30 fps** with RESOLUTION AUTO and 16:9 (the first playable build ran
  at ~6 fps in Delfino Plaza):

  | Where | First playable build | v1.0 |
  | --- | --- | --- |
  | Delfino Plaza, busy view | ~6 fps | 18-30 fps |
  | the grass area | ~6 fps | ~30 fps |
  | Hotel Delfino, electric goop | 13-16 fps | ~19-21 fps |
  | the final fight with Bowser | 12-16 fps | ~19-22 fps |

- **Save states** that work everywhere: D-pad Up + R saves, Down + L loads
  the latest, and Up + R in the pause menu opens a list of every state (with
  pictures) to load any of them.
- **Cheat menu** (D-pad Left + Circle) with 19 cheats, all working.
- **Settings menu** (D-pad Right + Square) with every option in the game:
  no file has to be edited by hand. Grey shows a default, green a change,
  and RESET TO DEFAULTS puts everything back.

### Speed

- **Three cores.** The game runs on one core, its graphics are translated
  on a second (like Dolphin's dual-core mode) and drawn on a third, with the
  next frame computed while the last one is drawn.
- **RESOLUTION AUTO** (the default): lowers the internal resolution (100%,
  87%, 75%, 62%) only where the GPU is what holds a scene back, and raises it
  again when the GPU has time to spare.
- **FAST GRASS**: the tall grass is built once per level and only its sway
  is updated (the grass area went from ~6 to ~30 fps).
- **Faster graphics translation**: unchanged display lists and model
  materials reused, shader values and repeated graphics states skipped,
  the game's frequent graphics resets recorded once, NEON matrix maths,
  GameCube compressed textures kept compressed (DXT1), empty particle
  emitters skipped, faster command writers, link-time optimisation of the
  whole program.
- **Lighter threads**: the game's own threads run as fibers on one Vita
  thread (switching is almost free), and the sound mixer has a core of its
  own.
- **GPU**: larger command buffers, more passes per frame, no depth buffers
  kept where none is needed, simpler pixel shaders (FAST SHADING).

### Fixes

- **Goop**: the pollution is drawn and remembered correctly at every
  resolution (it used to slide and fade), Mario slides on it, and cleaned
  electric goop no longer throws sparks.
- **Bowser's bath**: the water in the tub is drawn, and the rubber duck and
  Bowser Jr.'s boat float on it at the right height.
- **Smoother sound**: much less music stutter (the sound now gets its turns
  during graphics calls and object updates, as on the GameCube).
- **No more freezes when leaving a level**: the picture could stop during
  the closing transition (with the music still playing), waiting forever
  for a GPU pixel count.
- **No GPU crashes in quiet places** (Gelato, the Casino, Pianta Village):
  colour screen copies no longer read a texture slot left pointing at
  freed memory.
- **The log survives a hard freeze**: it is saved every 5 seconds, so a
  freeze that needs the Vita switched off can still be reported.
- **No GPU crashes** in busy places (the grass area, Noki Bay): larger GPU
  buffers by default.
- Fixed: a crash on getting FLUDD, a crash on saving a state, a hang when
  saving a state with the drawing thread, models picking the wrong bones, a broken sea on the file select screen, dark movies.

### Cheats

GOD MODE, INFINITE HEALTH, INFINITE WATER, INFINITE LIVES, INFINITE AIR,
99 COINS, FREEZE TIMERS, ALL NOZZLES, FLUDD IN AIR, GRAB DURIANS, INFINITE
YOSHI JUICE, INFINITE YOSHI FLUTTER, UNBREAKABLE WATERMELONS, ANY FRUIT
HATCHES YOSHI, KING BOO ALWAYS FRUIT, WATER DISSOLVES SEALS, COASTER LAPS
(2, 4, 8 or no end), MOON JUMP and
JUMP HEIGHT (x1, x2, x4, x6). The [README](README.md#cheat-menu-d-pad-left--circle)
explains each one.

### Controls

The GameCube's controls on the Vita, with R as FLUDD's full press (stand
and aim) and a touch held on the rear pad as the light press (spray while
running). The [README](README.md#controls) has the full table.

### Known issues

- Under one log in the Delfino river a dark, square shadow can be seen.
- The sound can stutter briefly when a Shine is collected.
- The first visit to a place is slower while its shaders are compiled
  (they are cached on the memory card afterwards).
- Save states made with a different build load only the level and Mario's
  position.

The full development log, with every change and measurement, is in
[NOTES.md](NOTES.md).
