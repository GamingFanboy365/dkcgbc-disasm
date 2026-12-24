# Bugs in the original game

Mistakes found while reading the code, each then tested in an emulator. The build keeps all of them, because it reproduces the retail ROM byte for byte. The Japanese version and the kiosk demo contain the same five mistakes, and the same tests gave the same results in all three. The measurements below are from the retail ROM; the [last section](#the-other-two-versions) says how the other two were tested.

Three more are described where they belong: the fishing timer in [`versions.md`](versions.md), and the dropped points and the letter ring that never turns back in [`unused.md`](unused.md#code).

| Bug | Where | What a player sees |
|---|---|---|
| Barrel cannons halve a speed wrongly | `BarrelCannon_Fire` | four cannons shoot a little too steeply or too flat |
| Klaptraps speed up unevenly | `StompBonus_Klaptrap_Stomped` | in the stomping bonus game, a Klaptrap sent left gains twice as much speed |
| A printer error goes unreported | `FE_MakeFlag_PrintNextStrip` | no message if the last strip of a flag without a border fails |
| Opened walls are noted under the wrong number | `BreakableWall`, `Entrance` and their touch handlers | nothing |
| A line break crashes a text routine | `FE_DrawTextOnMap` | nothing, because the game never calls it |

## Barrel cannons halve a speed wrongly

A cannon can point in 16 directions. For the eight that lie between the straight and the diagonal ones, `BarrelCannon_Fire` gives one axis the full launch speed and the other half of it. The speed is a 16-bit number, and halving it takes `sra d` and then `rr e`. The code has `rl e`, which shifts the low byte the wrong way and so doubles it. A speed with a low byte of zero and an even high byte still comes out right; others don't.

Few cannons are affected. When the player fires a turning or swinging cannon, `BarrelCannon_SnapAngle` rounds its direction to one of eight, and those never need the halving. That leaves the cannons that fire in a fixed direction. Seven of them point in between, and for three of those the speed is `$0600`, which halves correctly. The other four, fired in the emulator:

| Cannon | Launch speed | Vertical speed in the game | Correct half |
|---|---|---|---|
| Tree Top Town, object `$73` | 7.25 | 3.504 down | 3.625 down |
| Barrel Cannon Canyon, object `$B9` | 4.5 | 2.996 up | 2.25 up |
| Tanked Up Trouble, object `$9D` | 4.3125 | 2.621 up | 2.156 up |
| Snow Barrel Blast, object `$90` | 7 | 3.996 up | 3.5 up |

Speeds are in pixels per frame. The largest error is at the last cannon of Barrel Cannon Canyon. With no buttons held, the Kong lands on top of a palm tree. In a test copy with `rr e`, the same shot carries on past the tree and comes down beside the EXIT sign. The levels were presumably tuned by playing them, so the shots as they are may well be what the designers settled on.

## Klaptraps speed up unevenly

In the stomping bonus game each stomp makes the Klaptrap faster. Its speed is a signed number, negative to the left. After a stomp that sends it right the code adds `$20`; after one that sends it left it subtracts `$40`. Nine stomps on one Klaptrap in the bonus room of Vulture Culture, with the Kong placed above it by hand each time, gave these speeds in 1/256 pixel per frame, with negative meaning left:

−192, −256, +288, −352, +384, −448, +480, −544, +576

Every turn to the left gains 64 and every turn to the right 32. The room in Temple Tempest behaves the same way.

## A printer error goes unreported

Make Flag prints a banner strip by strip. `FE_PrintWRAMImage` answers in register `b`, 1 for a failure, and every caller tests it with `ld a, b` and `or a`, except one. After the final strip of a banner without a border, `FE_MakeFlag_PrintNextStrip.end_without_border` tests the carry flag instead, which nothing has set to mean anything.

With a virtual printer that reports "too hot or cold" after a chosen strip, the message appeared for a failure after the first or second strip of a flag without a border, and for a failure on the last strip of a flag with one. When the last of the 12 strips failed without a border, the game went back to the keyboard as if all was well, although it had recorded the error (`wFE_PrinterError` was 4). Little is lost on paper: that strip is blank and only feeds the paper out.

## Opened walls are noted under the wrong number

Every object in a level has a number, and a byte in `sLevelObjState` for what has happened to it. An opened wall or doorway should set bit 2 of its own byte, so that the opening isn't drawn into the map twice. Four places compute the address of the object's number, but then have `ld l, a` where `ld l, [hl]` belongs, and use whatever `a` holds. In `BreakableWall` and `Entrance` that is the bit mask of the wall's level flag. In the two touch handlers it was 9, the ROM bank that the call just before had switched back in.

So the note goes to some other object, usually a string of bananas. The only other object that reads bit 2 is the animal crate, and no crate in any level has one of those numbers. All 31 walls and doorways that change the map were loaded with their level flags set, in the original and in a copy with the four instructions corrected. The maps came out identical. The opening is drawn twice in the original, which costs a moment and shows nothing.

## A line break crashes a text routine

`FE_DrawTextOnMap` keeps the start of the line on the stack. For a line break (`$86`) it takes that value off, moves it down a row and goes on without putting it back. When the text ends, the routine takes one value too many, which is its own return address, and jumps to a wrong place.

Nothing in the ROM calls it, so this can't happen in the game. In a test copy that used it for the "Printing..." message, whose text contains a line break, the game ran off into RAM and hung. With the line break replaced by a space, it returned and the printing went on. The routines the game does use are `FE_DrawText` and `FE_DrawTextInBox`.

## The other two versions

**Barrel cannons.** The same four cannons are affected in the Japanese version and the demo, with the same speeds to the last digit, and the shots land in the same places. The demo numbers the one in Tanked Up Trouble `$9E`. Its unused level also has a cannon that needs the halving, but with a speed of `$0600`, which comes out right.

**Klaptraps.** Both gain 64 for a turn to the left and 32 for one to the right. The Japanese version gave the same nine speeds as retail in both rooms. In the demo's Vulture Culture room the stomps fell at other moments, so the turns came in another order.

**The printer error.** The message is missing in both when the last of the 12 strips of a flag without a border fails, and it appears in the other cases. The demo's Print menu does nothing, so there the test needed a copy with one byte changed (`$F1:64D0` from `$FF` to `$04`), which opens it.

**Opened walls.** Both have 31 walls and doorways that change the map, and none of the maps changed when the four instructions were corrected. No animal crate has one of the wrong numbers there either.

**The line break.** Nothing calls the routine in either. Used for the "Printing..." message in a test copy, it stopped both before a byte went to the printer, and with the line break taken out the printing went on. In the Japanese version the line break is `$FE`.
