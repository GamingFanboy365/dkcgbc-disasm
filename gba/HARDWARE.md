# Real hardware

What a real GBA with a flash cartridge needs, beyond what an emulator does, and
how this port handles it. Nobody has reported a run on real hardware yet; all
of this was tested in emulators, set up to behave like it where that is possible.

| Needed | Here |
|---|---|
| Cartridge header: logo, `0x96`, check digit | `tools/header.py`, the last build step. The logo is not in this repository: run it with a GBA ROM of your own (see `README.md`), or the console does not start the game |
| Nothing left over from the cartridge's menu | `start` in `src/core.s` turns interrupts off and sets all three stacks; `hardware_reset` in `src/reset.c` stops DMA and timers, resets display and sound, and clears video memory. Then all variables are set up |
| Cartridge speed | `cart_speed` in `src/reset.c`, from RAM: reads 1 KB in every 32 of the ROM slowly and then at the usual 3/1 with prefetch, and stays at the slow setting if anything differs. **Hold Select at power-on** to stay slow anyway |
| Save type | One marker, `SRAM_V113`, aligned. All access is by the byte, at the slowest setting |
| IWRAM | `link.ld` stops the build when variables or stacks do not fit. Most seen in use: 196 of 2176 bytes of the main stack, 160 of 800 of the interrupts' |
| Interrupts | `irq` in `src/gb.c` acknowledges each one and sets the BIOS's flags. Waiting is the BIOS's IntrWait |
| Video | Written 16 or 32 bits at a time. Sprites change between frames, or between lines with the bit set that allows it (`put_oam_hblank` and `clear_high` in `src/video.c`). No DMA is used |

The Game Boy Color game also uses its save memory as work memory, all the time.
So the cartridge needs real SRAM (or FRAM). One that keeps saves in flash
memory only, by a patch for "batteryless" saving, will probably not work.

## Tested

| Test | Result |
|---|---|
| Build from a fresh copy | the same file (gcc 13.2.1, the only version tried) |
| Header of the finished file | correct, with the logo of a retail game |
| mGBA 0.10.2, clean start | starts, plays at full speed |
| mGBA, everything random and left on at the start (`test/coldstart.c`, `dirty`) | starts and gets to the map. Before `src/reset.c` it hung on a garbled picture |
| VisualBoyAdvance 1.8.0 and Mednafen 1.29.0 | start, menus and the first level play. Before IntrWait they stayed black |
| A cartridge that gives wrong data at the fast setting (`coldstart`, `slowcart`) | noticed; goes on at the slow one |
| `make DEFS=-DCART_TEST_FAIL` (always slow) | four whole levels played, the same as the original; up to 60 frames longer than at the fast setting, in the 2.5 minutes of Misty Mine |
| Select held at the start | stays slow |
| Save, switch off, load | the save comes back, with a coin just won |
| Random data as the save file | starts a new one, no crash |
| Every memory access watched (`test/strict.h`): 8-bit writes to video memory, save memory by more than a byte, unaligned accesses, sprite memory while a line is drawn | none, in all 41 levels, the six Candy's Challenges, a sample of the maps, the shops, menus and minigames, and the ending. It found sprites being cleared in the middle of the picture when a level begins or ends, which is mended |
| With the real BIOS | not tested |
| On a GBA | not tested |

## If it does not work on yours

Please say which GBA and which flash cartridge (with the version of its firmware
or loader), whether its extras were on (real-time save, cheats, menu in the
game, sleep), what is seen (white screen, frozen logo, or later), and whether
holding Select at power-on changes it.
