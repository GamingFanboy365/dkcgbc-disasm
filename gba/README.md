# Donkey Kong Country (GBC) for the Game Boy Advance

This folder turns the Game Boy Color game into a native Game Boy Advance
program. It is separate from the disassembly around it: nothing here changes
how the original ROM is rebuilt.

It is not an emulator. `tools/recomp.py` translates each of the game's 63,289
instructions to ARM code ahead of time, using what the disassembly knows about
where the code is. A small program in `src/` does the work of the Game Boy's
hardware with the GBA's own: tiles and sprites are drawn by the GBA's layers,
and the four sound channels are the GBA's copies of the Game Boy's.

## Building

You need an ARM compiler (`gcc-arm-none-eabi` and `binutils-arm-none-eabi` on
Debian and Ubuntu), Python 3 and your own copy of the original ROM as
`baserom.gbc` in the folder above.

    make -C gba

That makes `gba/dkcgbc.gba`. It runs in emulators as it is. A real GBA also
wants the boot logo in the header, which is not included here: copy it from a
GBA ROM of your own with `python3 gba/tools/header.py gba/dkcgbc.gba OTHER.gba`.

## Files

| File | What it does |
|---|---|
| `tools/recomp.py` | Translates the Game Boy code. Its `HOOKS` table names routines replaced by native ones |
| `src/core.s` | Start-up, and jumps, returns and interrupts between pieces of translated code |
| `src/gb.c` | Memory banks, buttons, sound, interrupts, and the effects that change on the way down the screen |
| `src/video.c` | Tiles, maps, sprites and colours |
| `src/wide.c` | The levels on the whole 240x160 screen |
| `src/hooks.c` | The native routines |
| `src/interp.c` | Runs the code in RAM that was not translated: what the game changes while it is there |
| `tools/gbcstyle.py` | Redraws a picture in the style of the Game Boy Color game: for 240x160 screens made from DKC on the GBA. With `--game baserom.gbc` it uses only colours the game itself uses |
| `test/` | Runs both versions with the same buttons and compares them |

## State

The levels fill the GBA's 240x160 screen: 40 pixels more of the level at each
side, 8 more above and below, with the same play. Everything else (menus, maps)
is the original 160x144 picture, centred. `make -C gba WIDE=0` builds a version
that shows the levels like that too.
See `STATUS.md` for what has been tested.
