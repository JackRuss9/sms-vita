# Super Mario Sunshine for the PS Vita

A PS Vita build of the [Super Mario Sunshine PC port](https://github.com/chasem-dev/sms-pc-port)
(a native port of the decompiled game). No game data is included: it reads your
own disc image (GMSE01, North America, Rev 0; `.iso`, `.gcm` or Dolphin `.ciso`).

**Status: playable from start to Delfino and beyond, but slow.** The game
draws through vitaGL (OpenGL on the Vita's GPU) with shaders generated in Cg,
with sound (sceAudioOut, 32 kHz), movies, save states and the original
controls (FLUDD standing and running).

| Where (16:9) | Frame rate |
| --- | --- |
| menus, file select | 30 fps |
| the airport (opening) | ~10-16 fps |
| Delfino Plaza, busy view | ~6 fps |

Why, and what was tried: see [Performance](#performance).

**Needed on the Vita:** `ur0:data/libshacccg.suprx`, the system's shader
compiler, which homebrew may not ship: install it once with
[ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D). Compiled shaders
are kept in `ux0:data/sms/shader_cache/`, so the first visit to a place is the
slow one.

## Controls

| Vita | GameCube |
| --- | --- |
| left stick / right stick | control stick / C stick |
| Cross / Circle | A / B |
| Square / Triangle | X / Y |
| R / L | R / L (full press: FLUDD stands and aims) |
| touch held on the rear pad | R light press (FLUDD sprays while Mario runs) |
| Up + R / Down + L | save a state (in the pause menu: the state menu) / load the newest state |
| Start / Select | Start / Z |
| D-pad Left + Circle | the cheat menu |
| D-pad Right + Square | the testing menu (speed settings) |
| D-pad | D-pad |

**Cheat menu: D-pad Left + Circle**: infinite health, water and lives, moon
jump (hold Cross in the air) and jump height.
**Testing menu: D-pad Right + Square**: the FPS counter, the internal
resolution (100% to 50%, changed at once), the screen (16:9 or 4:3), fast
shading (ON, OFF, or HALF: the same in half precision), the heat-wave
shimmer, dual core and the GL thread (these at the next start), frame
overlap (on: the next frame is computed while this one is drawn), the share of a late frame given to background threads (0%,
10%, 25%) and "sound in draw waits" (the game's sound code runs while the
game waits for the drawing; these three changed at once). In both: Up/Down choose, Cross changes, Circle
closes; the game gets no input while one is open; values that differ from
the default are green. The choices are kept in
`ux0:data/sms/cheats.txt` (they win over env.txt). The same cheats
can be set in env.txt: `SMS_CHEAT_HEALTH=1` (health never goes
down), `SMS_CHEAT_WATER=1` (FLUDD's tank stays full), `SMS_CHEAT_LIVES=1`,
`SMS_CHEAT_MOON_JUMP=1` (hold Cross in the air to keep rising) and
`SMS_CHEAT_JUMP_HEIGHT=2` (or 4, 6).

The frames per second show in the top-left corner (`SMS_VITA_SHOW_FPS=0`
in env.txt hides them).

Save states are kept in `ux0:data/sms/savestates/`; saving one pauses the
game for a moment while it is compressed and written.

Settings go in `ux0:data/sms/env.txt`; `vita/data/env.txt` lists them all.
The defaults are the most playable ones: 16:9 (`SMS_WIDESCREEN=0` for 4:3,
about 15% faster; `SMS_ASPECT=stretch` stretches 4:3 over the screen), movies
on, and the heat-wave shimmer off (`SMS_HEAT_HAZE=1` brings it back).
SMS_GX_SCALE=0.75 (0.5 to 1) draws fewer pixels: faster where the GPU is the
limit (the airport), softer picture.

SMS_VITA_SOFT_R=1 makes R the light press (L + R full), SMS_VITA_SOFT_R=2
picks by the left stick as R goes down (held: light, centred: full), and
SMS_VITA_SOFT_R=0 leaves the rear pad unused.

With SMS_VITA_DEBUG_TOUCH=1, a tap on the rear touch pad cycles the renderer's
debug views (their number shows as small squares in the top-left corner) and a
tap on the front screen traces the next frame's draws to
`ux0:data/sms/gx_trace.txt` (see `vita/src/vita_pad.cpp`).

## Home screen pictures

`vita/livearea/` holds the bubble and LiveArea pictures (the Shine Sprite icon, the
Mario and Yoshi background and the logo, from Nintendo's artwork).
To use your own: `python3 vita/livearea/make.py icon.png background.png`
(any picture format; it crops and converts them into `livearea/`), then
`./build.sh`.

## Layout

| Path | What it is |
| --- | --- |
| `sms-port/` | the PC port, downloaded by `build.sh` at a pinned version (not in this repository) |
| `patches/sms-port/` | our changes to it, applied by `build.sh` |
| `vita/src/` | the Vita runtime: start-up and paths, POSIX shims, vitaGL set-up and stand-ins, the controls, the null OpenGL, the performance report |
| `vita/deps.sh` | builds vitaGL, vitaShaRK, SceShaccCgExt and math-neon at pinned versions into `deps/` (run by `build.sh`) |
| `vita/vitagl-patches/` | our changes to vitaGL |
| `vita/include/` | headers newlib lacks (dlfcn.h, execinfo.h, sys/mman.h) |
| `vita/data/` | files for `ux0:data/sms/`: `env.txt` (all settings), a test script |
| `LICENSE` | this project's licence, with the notices of the projects it builds on |
| `vita/livearea/` | the home screen pictures (Nintendo artwork), and `make.py` for others |

The structure and parts of `vita/` follow [sms-switch](https://github.com/chasem-dev/sms-switch)
(MIT licence), and the MEM1 relocation patches come from the PC port's Android branch.

## Build

With VitaSDK installed and `VITASDK` set: `./build.sh` makes `build/sms.vpk`
(the first run also downloads and builds the graphics libraries).

## On the Vita

Everything lives in `ux0:data/sms/`: the disc image, `env.txt` (the PC port's
`SMS_...` switches, one `NAME=value` per line), saves in `save/`, and the log of
the last run, `sms.log`.

## Performance

Measured in sms.log (a perf line every 5 s; `SMS_GX_ZONES=1` adds the
graphics layer's parts). A busy Delfino Plaza frame takes ~160 ms on one
core at the Vita's top clocks (444 MHz):

- ~70 ms is the GameCube's graphics translated as it runs: the commands read
  back from an emulated command pipe, display lists replayed, then ~800 draws
  through vitaGL, whose per-draw cost (state, uniforms, textures, the draw)
  is the largest single part;
- ~60 ms is the game's own code (logic, animation, building the scene; at
  ~6 fps it runs ~4 logic ticks per drawn frame);
- the rest is screen copies and waiting.

The GPU is not the limit in Delfino (it is at the airport). Done: XF data
streamed by section, vitaGL's vertex layout cache, mipmaps, uncached-memory
and GL-thread experiments (no gain).

**Dual core (new, not yet measured on the Vita):** the game's thread now
only records its graphics commands; a render thread on a second core
translates and draws them while the game computes the next frame (as
Dolphin's dual-core mode does), at most one frame behind. `SMS_VITA_DUALCORE=0`
in env.txt goes back to one core. Expected: Delfino from ~6 to ~10-12 fps.
Next: the shaders compiled ahead of time (no stutter on a first visit, no
`libshacccg.suprx` needed), then drawing through the GPU's API directly where
the new profile shows vitaGL's cost. NOTES.md has the measurements.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by
Nintendo. It contains no game data, art or audio from Super Mario Sunshine:
the game's code is the community decompilation, which `build.sh` downloads
with the open-source PC port (the patches here change parts of both), and
you need your own copy of the game (a disc image you made from a disc you
own). Please do not share
disc images or built `.vpk` files (a build contains the compiled game code).

This repository is under the MIT licence (`LICENSE`), with the notices of the
projects it builds on. `build.sh` downloads its dependencies, each under its
own licence: the PC port (MIT) and its decompilation (CC0), vitaGL (LGPL 2.1),
vitaShaRK, SceShaccCgExt and math-neon. The system shader compiler
(`libshacccg.suprx`) is Sony's: it is not included and is taken from your own
console with ShaRKBR33D.
