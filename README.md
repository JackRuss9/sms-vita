# Super Mario Sunshine for the PS Vita

A PS Vita build of the [Super Mario Sunshine PC port](https://github.com/chasem-dev/sms-pc-port)
(a native port of the decompiled game). No game data is included: it reads your
own disc image (GMSE01, North America, Rev 0; `.iso`, `.gcm` or Dolphin `.ciso`).

**Status: test 1.** The game runs with a "null" renderer (nothing is drawn, the
screen stays black) to measure how fast the game logic, the graphics command
processing and the sound mixing run on the Vita's CPU.

## Layout

| Path | What it is |
| --- | --- |
| `sms-port/` | the PC port, downloaded by `build.sh` at a pinned version (not in this repository) |
| `patches/sms-port/` | our changes to it, applied by `build.sh` |
| `vita/src/` | the Vita runtime: start-up and paths, POSIX shims, the null OpenGL, the performance report |
| `vita/include/` | headers newlib lacks (dlfcn.h, execinfo.h, sys/mman.h) |
| `vita/data/` | files for `ux0:data/sms/` (test settings) |

The structure and parts of `vita/` follow [sms-switch](https://github.com/chasem-dev/sms-switch)
(MIT licence), and the MEM1 relocation patches come from the PC port's Android branch.

## Build

With VitaSDK installed and `VITASDK` set: `./build.sh` makes `build/sms.vpk`.

## On the Vita

Everything lives in `ux0:data/sms/`: the disc image, `env.txt` (the PC port's
`SMS_...` switches, one `NAME=value` per line), saves in `save/`, and the log of
the last run, `sms.log`.
