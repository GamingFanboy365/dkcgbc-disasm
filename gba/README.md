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

### With pictures from DKC on the GBA

Put your own ROM of Donkey Kong Country for the GBA next to `baserom.gbc` as
`dkcgba.gba`, and install `numpy` and `Pillow` for Python. The same `make -C gba`
then takes rooms out of it, redraws them the way the Game Boy Color game is
drawn (four colours to a tile, only colours that game uses), and shows them:

- Cranky's Cabin and Funky's Flights take place inside the GBA game's huts, with
  the Game Boy Color game's characters and text, and Candy's Challenge at the GBA
  game's stall, with the sign from the Game Boy Color. The stall stands somewhere
  else in each of the six worlds, as in the GBA game. The blue A button in the
  corner of all three is left out;
- Game Over is the GBA game's picture, on the whole screen;
- the title, menus, maps, minigames and credits keep their
  own picture, with a room or a map of the GBA game round it. Each world's map has
  its own.

None of that art is in this repository. `make -C gba ART=` leaves it out even if
the ROM is there.

## Files

| File | What it does |
|---|---|
| `tools/recomp.py` | Translates the Game Boy code. Its `HOOKS` table names routines replaced by native ones |
| `src/core.s` | Start-up, and jumps, returns and interrupts between pieces of translated code |
| `src/gb.c` | Memory banks, buttons, sound, interrupts, and the effects that change on the way down the screen |
| `src/video.c` | Tiles, maps, sprites and colours |
| `src/wide.c` | The levels on the whole 240x160 screen |
| `src/art.c` | The pictures from DKC on the GBA: loading, fading, and the text box over them |
| `src/hooks.c` | The native routines |
| `src/interp.c` | Runs the code in RAM that was not translated: what the game changes while it is there |
| `tools/gbcstyle.py` | Redraws a picture in the style of the Game Boy Color game: for 240x160 screens made from DKC on the GBA. With `--game baserom.gbc` it uses only colours the game itself uses |
| `tools/dkcgba.py`, `tools/art.py` | Read rooms from a ROM of DKC on the GBA, and choose and convert the pictures |
| `src/reset.c` | Puts the hardware into a known state, and finds the cartridge's speed |
| `test/` | Runs both versions with the same buttons and compares them |

## State

The levels fill the GBA's 240x160 screen: 40 pixels more of the level at each
side, 8 more above and below, with the same play. Everything else (menus, maps)
is the original 160x144 picture, centred, unless the pictures above are used. `make -C gba WIDE=0` builds a version
that shows the levels like that too.
See `STATUS.md` for what has been tested, and `HARDWARE.md` for real GBAs and
flash cartridges. If one shows a white screen, hold Select while switching on.
