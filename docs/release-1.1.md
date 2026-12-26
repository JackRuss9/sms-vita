*Super Mario Sunshine* on the PS Vita, a native port built on the [PC port](https://github.com/chasem-dev/sms-pc-port) of the community decompilation. Playable from start to finish, at 18-30 fps almost everywhere.

**From this version there is a VPK to download.** It has none of the game's files: you need your own disc image.

## Install

1. The console needs `ur0:data/libshacccg.suprx`. If you do not have it, get it with [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D).
2. Install `sms-vita-v1.1.vpk` with VitaShell.
3. Copy your disc image (North America, GMSE01, Rev 0; `.iso`, `.gcm` or `.ciso`) to `ux0:data/sms/`. Any file name works.
4. Start the game. The first visit to each place is slower, while its shaders are compiled.

Coming from v1.0: install it over the old one. Saves, save states and settings are kept (a state saved with v1.0 loads the level and Mario's position).

## What's new

- The settings menu has only what most players change. The rest is in ADVANCED SETTINGS, in alphabetical order.
- COASTER LAPS now matches the game: 3 laps is its own number, and 4 and 8 are really 4 and 8.
- The first start writes the settings file with everything at its default.

## Buttons

| | |
| --- | --- |
| Settings | D-pad Right + Square |
| Cheats | D-pad Left + Circle |
| Save a state | D-pad Up + R |
| Load the last one | D-pad Down + L |
| Choose a state | D-pad Up + R in the pause menu |

Everything else is in the [README](https://github.com/JackRuss9/sms-vita#readme). If something goes wrong, open an [issue](https://github.com/JackRuss9/sms-vita/issues) with `ux0:data/sms/sms.log`.
