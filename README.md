# Super Mario Sunshine for the PS Vita

A PS Vita build of the [Super Mario Sunshine PC port](https://github.com/chasem-dev/sms-pc-port)
(a native port of the community decompilation of the game). **No game data is
included**: it reads your own disc image (GMSE01, North America, Rev 0;
`.iso`, `.gcm` or Dolphin `.ciso`).

**In testing (v1.2):** the same picture for less work, aimed at 30 fps at 100%
resolution; see the [changelog](CHANGELOG.md). The numbers below are v1.1's.

**Status (v1.1): playable from start to finish.** Every level, boss and
movie has been played through on a real Vita, including the final fight in
Bowser's bath. With the default settings (RESOLUTION AUTO, 16:9) the game
runs at **18-30 fps** almost everywhere:

| Where (16:9, default settings) | Frame rate |
| --- | --- |
| menus, file select, quiet areas | 30 fps |
| most levels (Delfino Plaza, Bianco Hills, Gelato, Pinna, Noki...) | 18-30 fps |
| the grass area (once ~6 fps) | ~30 fps |
| Hotel Delfino, cleaning electric goop | ~19-21 fps |
| Corona Mountain | ~26 fps |
| the final fight with Bowser | ~19-22 fps |

The game has sound, movies, the original controls (FLUDD standing and while
running), save states, a cheat menu and a settings menu.

- [Install and play](#install-and-play)
- [Controls](#controls)
- [Save states](#save-states)
- [Cheat menu](#cheat-menu-d-pad-left--circle)
- [Settings menu](#settings-menu-d-pad-right--square)
- [Building](#building)
- [What's new](CHANGELOG.md)
- [Legal](#legal)

## Install and play

1. **Shader compiler.** The Vita needs `ur0:data/libshacccg.suprx`, the
   system's shader compiler, which homebrew does not ship: install it once with
   [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D).
2. **The VPK.** Download `sms-vita-v1.1.vpk` from the [releases](https://github.com/JackRuss9/sms-vita/releases) and install it
   with VitaShell, or [build it](#building) yourself.
3. **Your disc image.** Put your own dump of the game (GMSE01, North America,
   Rev 0) in `ux0:data/sms/` as `.iso`, `.gcm` or `.ciso` (Dolphin's
   compressed format saves space). Any file name works.
4. Start the game from its bubble.

Everything the game writes lives in `ux0:data/sms/`: memory card saves in
`save/`, save states in `savestates/`, compiled shaders in `shader_cache/`,
the menus' choices in `cheats.txt` and the log of the last run, `sms.log`.
The first visit to a place is the slowest, as its shaders are compiled
(after that they come from the cache).

Nothing has to be edited by hand: every option is in the in-game menus.
(`vita/data/env.txt` lists the extra start-up switches for those who want
them, copied to `ux0:data/sms/env.txt`.)

## Controls

| Vita | GameCube |
| --- | --- |
| left stick / right stick | control stick / C stick |
| Cross / Circle | A / B |
| Square / Triangle | X / Y |
| R / L | R / L (full press: FLUDD stands still and aims) |
| a touch held on the rear touch pad | R light press (FLUDD sprays while Mario runs) |
| Start / Select | Start / Z |
| D-pad | D-pad |

Shortcuts:

| Buttons | What it does |
| --- | --- |
| D-pad Up + R | save a state |
| D-pad Down + L | load the most recent state |
| D-pad Up + R in the pause (Start) menu | open the state menu: choose any saved state to load |
| D-pad Left + Circle | open the cheat menu |
| D-pad Right + Square | open the settings menu |

In both menus: Up/Down choose, Cross (or Left/Right) changes the value,
Circle closes. The game is paused while a menu is open. A value shown in
**grey** is the default; **green** means you changed it. Choices are kept in
`ux0:data/sms/cheats.txt` and come back at the next start.

## Save states

- **Save:** D-pad Up + R, anywhere in the game. The game pauses for a
  moment while the state is compressed and written to
  `ux0:data/sms/savestates/` (named with the date, time and level, with a
  picture).
- **Load the latest:** D-pad Down + L.
- **Load any state:** press Start to pause, then D-pad Up + R: the state
  menu lists every saved state with its picture; pick one.

A state saved by a different build of the game (after you rebuild) still
loads, but only Mario's level and position: the game starts that level and
puts him there. Your memory card saves are not affected by states.

## Cheat menu (D-pad Left + Circle)

All cheats are off by default (COASTER LAPS: 3, the game's own) and can be switched on and off at any time.

| Cheat | What it does |
| --- | --- |
| GOD MODE | Nothing hurts Mario or knocks him back: enemies, fire, electricity, goop. (Falling into a pit still counts.) |
| INFINITE HEALTH | Mario can still be hit, but his health never goes down. |
| INFINITE WATER | FLUDD's tank stays full. |
| INFINITE LIVES | The life counter never goes down. |
| INFINITE AIR | Mario's air never runs out under water. |
| 99 COINS | Gold coins are kept at 99 or more: the next coin gives a level's 100-coin Shine. |
| FREEZE TIMERS | Timed missions' countdowns stand still, and coins that would vanish after a while (e.g. from enemies) stay. |
| ALL NOZZLES | FLUDD's nozzle button cycles through every nozzle: Spray, Hover, Rocket and Turbo, without picking up a nozzle box. |
| FLUDD IN AIR | Hover and Rocket can be used again in the air after one use, before Mario lands. |
| GRAB DURIANS | Durians (the spiky fruit) can be picked up and carried like the other fruits, and kicking one does not stun Mario. |
| INFINITE YOSHI JUICE | Yoshi's juice never runs out (and his juice nozzle stays full), so he never disappears. |
| INFINITE YOSHI FLUTTER | Yoshi's flutter jump can be started again in the air, as many times as you like. |
| UNBREAKABLE WATERMELONS | The giant watermelons in Gelato Beach do not burst when they fall or crash into something. |
| ANY FRUIT HATCHES YOSHI | Yoshi's egg accepts any fruit, not just the one in its thought bubble. |
| KING BOO ALWAYS FRUIT | King Boo's slot machine always lands on fruit. |
| WATER DISSOLVES SEALS | FLUDD's plain water melts the juice seals that normally only Yoshi can dissolve. |
| COASTER LAPS (PINNA) | Pinna Park's roller coaster ride (the balloons): 3 laps (the game's), 4, 8 or NO END. Bursting every balloon still wins. |
| MOON JUMP (HOLD CROSS) | Hold Cross in the air to keep rising. |
| JUMP HEIGHT | Jumps x1 (normal), x2, x4 or x6 as high. |

## Settings menu (D-pad Right + Square)

Settings marked *(next start)* take effect when the game is started again; the others change at once.

| Setting | Default | What it does, and why that default |
| --- | --- | --- |
| ADVANCED SETTINGS | | Opens the settings below. Circle goes back. |
| RESET TO DEFAULTS (X) | | Puts every setting in this menu and in the advanced settings back to its default (the cheats are not touched). |
| RESOLUTION | AUTO | How many pixels the game draws: 100%, 87%, 75%, 62%, 50% of the GameCube's resolution, or AUTO. AUTO watches whether the GPU (the graphics chip) is what slows a scene down: if it is, it lowers the resolution a step (down to 62%); when the GPU has been idle for a while, it raises it again. Fewer pixels only help where the GPU is the limit, so AUTO keeps the sharpest picture that does not cost frames. |
| SCREEN *(next start)* | 16:9 | Widescreen (the game is drawn wider, not stretched) or the original 4:3. 4:3 draws less and is ~15% faster, but the Vita's screen is 16:9. |
| SHOW FPS | OFF | The frames per second in the top-left corner. Off to keep the screen clean. |
| SHOW RESOLUTION | OFF | The current internal resolution next to the FPS (useful with AUTO). Off to keep the screen clean. |

### Advanced settings

There should be no need to change these: the defaults are the fastest found in testing on a real Vita. Most are switches added
while making the game faster, kept so they can be compared, or switched off if one ever causes a problem. They are in alphabetical
order, as in the menu.

| Setting | Default | What it does, and why that default |
| --- | --- | --- |
| BACKGROUND SHADERS *(next start)* | ON | Compiles every shader the game is known to use on a low-priority thread while you play, once; with SHOW FPS, "SH 45%" shows how far it is. |
| BATCH SHADOWS | ON | Round shadows that do not touch each other on the screen are drawn together instead of one by one. |
| BILINEAR MIPS *(next start)* | OFF | Textures read from one size level instead of blending two (cheaper filtering). No measurable gain, so the original filtering is kept. |
| CLEAN FILLS | ON | The game fills the whole frame buffer's alpha before every effect that marks pixels in it (water, silhouettes). Fills that change nothing are left out and the others cut to what changed. |
| CMPR AS DXT1 *(next start)* | ON | The GameCube's compressed textures are kept compressed on the Vita (its DXT1 format is the same idea) instead of being expanded. Less memory and faster. |
| COPIES ON DEMAND | ON | The copy of the picture that water and heat look through is only made while something on the screen uses it. |
| DIRECT DRAW | ON | Larger caches in the graphics library (vitaGL) and no scanning of index data on each draw. Faster. |
| DIRECT SCREEN | ON | The finished picture is shown from where it was drawn instead of being copied first. |
| DL REUSE | ON | Display lists (prepared lists of drawing commands) that did not change are sent by address instead of being copied again. Faster. |
| DRAW THREAD *(next start)* | ON | The actual drawing runs on a third core, so the Vita's three cores share the work: game, graphics translation, drawing. Faster. |
| DUAL CORE *(next start)* | ON | The game runs on one CPU core while its graphics are translated on a second core, like Dolphin's dual-core mode. Much faster. |
| FAST GRASS | ON | The tall grass is built into ready-made display lists once when a level loads, and only its sway is updated each frame. The grass area went from ~6 to ~30 fps. |
| FAST SHADING *(next start)* | ON | ON: simpler pixel shaders (colour maths not rounded exactly like the GameCube's; the difference is at most one step in 255 and not visible). OFF: exact. HALF: also in half precision (no faster in tests). ON is much faster than OFF. |
| FAST THREAD SWITCH *(next start)* | ON | Runs the game's own threads as lightweight "fibers" on one Vita thread, as the GameCube switched between them, instead of as Vita threads. Switching becomes almost free: faster and smoother sound. |
| FOURTH CORE *(next start)* | ON | The sound mixer and the movies on the fourth core, when the CapUnlocker plugin opens it; without it, on the second and third. |
| FRAME CAPTURE (FRONT TOUCH) | OFF | When on, a tap on the front touch screen writes everything drawn in the next frame to `ux0:data/sms/gx_trace.txt`, for debugging graphics bugs. |
| FRAME OVERLAP | ON | With DUAL CORE: the game computes the next frame while the current one is still being drawn. Faster. |
| GL THREAD *(next start)* | OFF | The graphics library on a thread of its own. On its own it was slightly slower; DRAW THREAD (below) uses this thread and turns it on by itself. |
| GOOP READBACK | ON | The goop (pollution) is drawn by the graphics chip, but the game also needs to know where it is (for sliding, cleaning, damage and the electric sparks). This copies the goop maps back where the game can read them. Off: goop is still drawn but the game forgets where it is (no sliding, sparks that stay). |
| GPU BUFFERS *(next start)* | x4 | The size of the GPU's command and geometry buffers: x1, x2 or x4. Busy scenes overflowed the smaller ones (x1 crashed in the grass area, x2 crashed in Noki Bay), so x4. |
| GPU SCENES *(next start)* | 8 | How many separate passes per frame the GPU may use for each copy target (8, 4, 1). 8, the most, avoids waits between screen copies. |
| GPU TEST *(next start)* | 0 | A diagnostic for developers: 1 flat pixels, 2 no texture reads, 3 no alpha tests, 4 no screen copies. Shows what costs GPU time; the picture is wrong when it is not 0. |
| GX REINIT CACHE | ON | The game resets the whole graphics state many times a frame, always to the same values: the result is recorded once and reused. Faster. |
| HEAT SHIMMER *(next start)* | OFF | The heat-wave distortion around the sun in some places. It costs a few fps for a subtle effect. |
| JOIN PARTICLES | ON | Particles of the same kind are one draw even if their colours differ. |
| JOIN PIECES | ON | Small pieces of scenery that differ only in where they are (palm leaves, shadows) are one draw instead of one each. |
| LATE FRAME: BACKGROUND | 0% | When a frame is late, the share of a frame given to the game's lower-priority threads before going on (0%, 10%, 25%). The PC port uses 25%; on the Vita every frame was late at first, so it only slowed the game. 0% is faster with no sound problems. |
| LEAN DEPTH *(next start)* | ON | Screen copies, the final screen and the post-processing passes do not keep a depth buffer between passes, since they do not need one. Less GPU memory traffic. |
| LEAN IRQ CHECKS | ON | The sound layer waits for the mixer to say it is ready instead of asking again at every check. Less work, no sound difference. |
| MAT DL REUSE | ON | The same for model materials, which the game rebuilds every frame identically: the last one is kept. Faster (needs DL REUSE). |
| MATRIX THREAD *(next start)* | ON | The matrices of characters and objects are worked out on another core. |
| MOVIE THREAD *(next start)* | ON | Movies (also the screen in Delfino Plaza) are decoded on a thread of their own, not on the game's. |
| NEON MATRICES | ON | The game's matrix maths with the Vita CPU's vector (NEON) instructions. Faster. |
| PACKET REPLAY *(next start)* | OFF | An experiment: model materials drawn again from a recording. It turned out slower in the final build, so it is off. |
| PERF ZONES *(next start)* | OFF | Detailed timers in `sms.log`, for finding what is slow. They slow the game down themselves. |
| SAME-STATE DRAWS | ON | A draw that uses exactly the same settings as the one before skips setting them up again. Faster. |
| SHARED VERTICES | ON | Models' corners that are the same are worked out once, and solid models' triangles are put in the order that suits the GPU. |
| SHORT COMMANDS | ON | The game names what it wants drawn (matrices, blocks of settings, lists that did not change) instead of copying it for the other cores. |
| SHORT SHADERS *(next start)* | ON | GPU programs with only the work the picture needs, and no blending or alpha test where it changes nothing. |
| SKIP EMPTY EMITTERS | ON | Particle emitters that currently have no particles are not drawn. Faster, no visible difference. |
| SKIP OFF-SCREEN | ON | Pieces of the scenery that are wholly outside the view are not drawn. |
| SKIP UNCHANGED | ON | Graphics registers that already hold a value are not written again. |
| SKIP WATER PASSES | ON | Water effects with no water on the screen are not drawn, and the light round the Shine Gate and the glow over Bowser's bath take fewer passes. |
| SKY LAST | ON | The sky is drawn after the solid scenery, only where it shows. |
| SMALL PASSES | ON | Small pictures made in a corner of the frame buffer (goop maps, shadows, signs) no longer make the GPU load and store all of it. If parts of the picture flicker or go missing, turn this off first. |
| SMALL TEXTURES *(next start)* | ON | Grey textures (particles, shadows, letters) take one or two bytes a pixel instead of four. |
| SOUND CHECK GAP (US) | 0 | The shortest time between two of those checks (0 to 2000 microseconds). Larger gaps made no difference to speed and the music stuttered at 2000. |
| SOUND CHECKS IN OBJECTS | ON | The same check also after each object is updated, so long busy frames do not starve the sound. |
| SOUND IN DRAW WAITS | ON | Lets the game's sound code run while the game waits for the graphics, instead of in the middle of the next frame. Smoother music. |
| SOUND PREEMPTION | ON | The graphics calls double as moments where the sound may take its turn, as on the GameCube, where the sound runs on interrupts. Without it the music stuttered a lot. |
| STUDY TOUR (PLAYS ITSELF) | OFF | The game visits every stage (about an hour and a quarter) or those of one world by itself, turns the camera round at the busiest places and writes their frame rate and costs to `sms.log`. Where a stage falls short of 30 fps it also stands still for 20 seconds and switches some of the options above off, one at a time, to note what each is worth (they are all put back). Do not save afterwards: start the game again. Always OFF at the start. |
| TEXTURE ORDER *(next start)* | ON | Textures are kept in the order the graphics chip reads them best, and those with few colours take half the memory. If a texture looks scrambled, turn this off. |
| THREAD LAYOUT *(next start)* | 1 | How the game's threads are spread over the Vita's cores. 1: the sound mixer away from the game's core and above the drawing thread. 0: everything on default cores (more music stutter). 2 and 3: other arrangements that were tested and found slower or with worse sound. |
| TRIM PARTICLES | ON | Large particles are cut to the part of their texture that is not empty. |
| UNIFORM CACHE | ON | Shader values that are the same as last time are not uploaded again. Faster. |

## Building

Only needed to change something: the [releases](https://github.com/JackRuss9/sms-vita/releases) have the VPK built.

You need a Linux shell (Ubuntu, or WSL on Windows) with
[VitaSDK](https://vitasdk.org) installed and `VITASDK` set, plus `git`,
`cmake`, `ninja` and `python3`.

```
git clone https://github.com/JackRuss9/sms-vita.git && cd sms-vita
SMS_VITA_LTO=2 ./build.sh
```

The VPK is `build-lto-all/sms.vpk` (`SMS_VITA_LTO=2` is the fastest build,
used for all testing; a plain `./build.sh` makes `build/sms.vpk`). The first
run downloads the PC port at the version this project was made for, applies
`patches/sms-port/`, and downloads and builds vitaGL and the other
libraries; later runs only rebuild what changed. `./build.sh --clean`
starts again.

### Home screen pictures

`vita/livearea/` holds simple original pictures (a tropical sunset). To use
your own: `python3 vita/livearea/make.py icon.png background.png [start.png]`
(any picture format, needs Pillow: `sudo apt install python3-pil`; it crops
and converts them into `livearea/` at the top of the project, which git
ignores), then build again.

### Layout

| Path | What it is |
| --- | --- |
| `sms-port/` | the PC port, downloaded by `build.sh` at a pinned version (not in this repository) |
| `patches/sms-port/` | all of this project's changes to it (the graphics layer, the game's code, sound, threads), applied by `build.sh` |
| `vita/src/` | the Vita side: start-up and paths, the controls, the menus, vitaGL set-up, the performance report and RESOLUTION AUTO |
| `vita/deps.sh` | builds vitaGL, vitaShaRK, SceShaccCgExt and math-neon at pinned versions into `deps/` (run by `build.sh`) |
| `vita/vitagl-patches/` | this project's changes to vitaGL |
| `vita/include/` | headers VitaSDK's C library lacks |
| `vita/data/` | `env.txt`, the optional start-up switches |
| `vita/livearea/` | the home screen pictures, and `make.py` for your own |
| `NOTES.md` | the development log: every change, measurement and why |
| `PENDING.md` | what is known to be left to do for speed |
| `CHANGELOG.md` | what each release brings |

The structure and parts of `vita/` follow [sms-switch](https://github.com/chasem-dev/sms-switch)
(MIT licence), and the MEM1 relocation patches come from the PC port's
Android branch.

### How it runs

The game's code is native ARM code (compiled from the decompilation); what
had to be translated is the GameCube's graphics. The game issues GameCube
GX commands; a render thread on the second core turns them into OpenGL
calls with shaders generated for each GameCube material, and a drawing
thread on the third core sends those to the GPU through vitaGL. Most of the
work since the first playable build went into making that path cheaper
(caches, display lists kept on the GPU, fewer state changes) and into
keeping the sound smooth while the CPU is busy. `NOTES.md` has the details
and measurements.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by
Nintendo. It contains no game data, art or audio from Super Mario Sunshine:
the game's code is the community decompilation, which `build.sh` downloads
with the open-source PC port (the patches here change parts of both), and
you need your own copy of the game (a disc image you made from a disc you
own). The VPK holds the program built from this repository and none of the
game's files. Please do not share disc images, and do not ask for them.

This repository is under the MIT licence (`LICENSE`), with the notices of
the projects it builds on. `build.sh` downloads its dependencies, each under
its own licence: the PC port (MIT) and its decompilation (CC0), vitaGL (LGPL
2.1), vitaShaRK, SceShaccCgExt and math-neon. The system shader compiler
(`libshacccg.suprx`) is Sony's: it is not included and is taken from your
own console with ShaRKBR33D.
