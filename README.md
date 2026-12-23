# Crash Bandicoot: native port for Symbian S60v3

Crash Bandicoot (PlayStation, 1996) running **natively on Symbian S60 3rd Edition phones**. This is not an emulator: the game's code, from the [c1](https://github.com/wurlyfox/c1) decompilation, is compiled for the phone's ARM11 processor, and the PlayStation's graphics, sound and memory card are replaced by code written for the phone.

The main target is the Nokia E72 (320x240). There is a separate build for the Nokia E6 (Symbian^3, 640x480, touch launcher).

**No game data is included.** You need your own disc image (SCUS-94900, NTSC-U).

## Features
- Software renderer in whole-number and ARM assembler code, no graphics chip or float unit needed
- Music and sound effects
- The game's own saves, written to the memory card
- Save / load state window with 3 slots, opened with one key anywhere in the game
- Launcher: picture size (320x240 to 192x144), volume, FPS display, key settings, cheats
- Nokia E6: the graphics chip enlarges the picture to the full screen

## State
Version 1.0. Early builds ran smoothly on a Nokia E72. The current build, with save states and the latest fixes, has been tested on a PC build and an ARM11 emulator, not yet on a phone; neither has the E6 build.

Known gaps: no reverb, and a rare pause of about 0.4 s that is not explained yet.

## Install
1. Copy `dist/card/Data` to the root of the memory card (result: `E:\Data\crash\s0000019.nsf` and the other level files)
2. Install the .sisx on the phone

## Keys (all can be changed in the launcher)
| Key | Action |
|---|---|
| D-pad | move, menus |
| S or OK | jump, accept (X) |
| A, D or 0 | spin (Square) |
| E or Enter | Circle |
| Q or right soft key | status, back (Triangle) |
| Left soft key or P | pause (Start) |
| T | back to the map (Select) |
| W / R | L1 / R1 |
| Space or # | save / load state |
| Call or H | FPS display |
| Volume keys | volume |

On the E6: P is pause, and Backspace twice leaves the game.

## Build
Put c1 next to this folder as `../c1`. It stays untouched: `tools/patch.py` writes a changed copy to `build/gsrc`. Made with c1 at commit 52a9988.

1. `tools/extract.py <disc.bin> build/data`, then `tools/card.sh` makes `dist/card/Data/crash`
2. `tools/art.py` makes the icon and the launcher pictures from screenshots of your own copy (see the first lines of the file and `ART` in `pc/main.c`)
3. Put `SIGNKEY=<path of your .cer/.key without extension>` in `local.env`
4. `./build_symbian.sh` makes `dist/Crash_S60v3.sisx`, `./build_symbian.sh e6` makes `dist/Crash_E6_640x480.sisx`

Tools: GnuPoc with GCCE and the S60 3.2 SDK (`~/symbian/env.sh` sets the paths), clang of the Android NDK, Python 3 with Pillow, and the Unicorn library for the emulator in `pc/run.c`. The paths of the NDK and Unicorn are at the top of `tools/armcc.sh`, `pc/mk.sh` and `pc/arm.sh`.

## How it fits together
| Path | Contents |
|---|---|
| `tools/patch.py` | every change to the decompiled game |
| `src/u_gfx.c`, `src/u_rast.c` | renderer |
| `src/u_snd.c` | sound |
| `src/u_card.c` | the game's saves |
| `src/u_state.c`, `src/u_popup.c` | save states and their window |
| `symbian/src/main.cpp` | launcher, screen, keys, files |
| `symbian/src/e6gl.h` | screen output through the E6's graphics chip |
| `pc/` | PC build, ARM11 emulator and tests |

Save states hold the engine's memory (about 0.85 MB each), so they are refused after the engine was changed and built again. The game's own saves stay valid.

## When something goes wrong
`Data\crash\log.txt` and `Data\crash\crash.txt` on the memory card say what happened.

## Credits
- [c1](https://github.com/wurlyfox/c1) by wurlyfox: the decompilation this port is built from
- Letters of the save state window: made from Liberation Sans Bold (SIL Open Font License)

Unofficial fan project. Crash Bandicoot belongs to its owners.
