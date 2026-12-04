# Other versions of the ROM

This repository disassembles the retail ROM (`DK COUNTRY`, game code `BDDE`). Two other builds have been compared with it so far: the Japanese release, *Donkey Kong 2001*, and a USA kiosk demo. Neither ROM is in the repository; like `baserom.gbc`, each person supplies their own. The earlier demo build (`Donkey Kong Country (U) [demo]`) will get its own repository and is not covered here.

Everything below was found by comparing the ROMs byte by byte, by disassembling the parts that differ, by running each version's own sound driver through `tools/sounddriver.py`, and by booting each version in PyBoy. What has not been checked yet is listed at the end.

## Cartridge headers

| | Retail | Japan | Kiosk demo |
|---|---|---|---|
| Title | `DK COUNTRY` | `DKC 2001` | `DKC DISPLAY` |
| Game code | `BDDE` | `BDDJ` | `BDYE` |
| Destination | 1 (outside Japan) | 0 (Japan) | 1 (outside Japan) |
| Header checksum | `$7C` | `$A6` | `$42` |
| Global checksum | `$D439` | `$71E7` | `$387F` |

All three are 4 MB MBC5 cartridges with battery-backed RAM (type `$1B`, ROM size `$07`, RAM size `$02`), Game Boy Color only (`$C0`), licensee `01`, version 0.

## How much differs

Every label of the retail disassembly marks a block of bytes (up to the next label). Looking each block up in the other ROM sorts it into one of four kinds: unchanged at the same address, moved within its bank, moved to another bank, or changed.

| | Japan | Kiosk demo |
|---|---|---|
| Banks with any difference | 71 of 256 | 104 of 256 |
| Blocks unchanged in place | 8,340 | 5,055 |
| Moved within the bank | 1,211 | 3,138 |
| Moved to another bank | 75 | 113 |
| Changed | 3,484 | 4,804 |

A changed block is not necessarily a changed thing. Code and tables that hold addresses change whenever what they point to moves, and much of both builds has moved. The counts say where to look, not how much was redesigned.

## Donkey Kong 2001 (Japan)

The differences are mostly about language. The Japanese release boots without the "Nintendo presents" screen and without the language select: after the Rareware logo and the copyright screen it goes straight to a title screen whose logo reads "2001" over the same picture of Donkey Kong, Diddy and the shark. The menus and level names are in Japanese (the main menu's first item reads アドベンチャー, the first world's levels コンゴジャングル and バナナジャングル).

**Text.** Bank `$10` holds all 274 string slots (259 different strings in retail), in the same group structure as the English bank of the retail ROM. Banks `$11`–`$14`, the German, French, Italian and Spanish text in retail, are entirely empty. The European dialogue font at `$40:4000` is replaced by a 256-character Japanese one: hiragana, katakana, digits, punctuation and about sixty kanji (今, 日, 前, 会, 思, 大 and so on). A text byte is simply the position of its character in that font. The first string of group 12, "Well done, my boy!" in English, starts `$09 $40 $26 $27 $05 $B0`, which is お, め, で, と, う, ! in the font: おめでとう! ("Congratulations!"). Bytes `$FD` and `$FE` appear to be control codes such as line breaks; that has not been confirmed.

**Code and RAM.** Much of the code is the retail code shifted. The sound driver, for example, sits `$53` bytes earlier in bank 0 (`InitSound` at `$2EBB`, `PlaySong` at `$309E`, `UpdateSound` at `$3114`), and the game-state variables around `$C328` are one byte later (`wSong` is `$C329`), so something before them in WRAM grew by a byte. Changed blocks gather in the text, the front end (`$F0`–`$FF`), the front end's pictures (`$5C`–`$76`), the language select, the title screen tables and the flow states, as a language change would explain.

**Music.** Run through each version's own driver, 32 of the 35 songs write exactly the same values to the sound chip as in retail for two minutes or to their end. The other three are:

| Song | What differs | Why |
|---|---|---|
| `$03` (water levels) | the wave channel's waveform, from the first second | see *Two sound quirks* below: the song borrows bytes of the song tables as a waveform, and those tables moved |
| `$05` (logo jingle) | the whole jingle; it lasts 296 frames instead of 569 | a new, shorter jingle, which fits the boot without the "Nintendo presents" screen |
| `$13` (ending) | the noise channel, from 27.4 seconds in | see *Two sound quirks*: one noise note reads a byte of code that moved |

So the music itself was not rearranged; the two in-song differences are side effects of moved data.

## Kiosk demo (`DKC DISPLAY`)

This is a different build of the whole game rather than retail with a few patches. Routines and RAM variables sit at different addresses throughout (the sound variables, for example, are four bytes earlier: `wSong` is `$C324`), and many level structures no longer match byte for byte (237 level entrances, 128 level descriptors, 112 map headers, 102 level object lists, 42 compressed map layers), mostly because the pointers in them moved.

**Boot.** The boot is the same as retail: Rareware logo, "Nintendo presents", copyright, language select, title. The title picture is one of the three variations both builds choose between (Donkey Kong in a miner's helmet is one of them), and the Rareware logo animates the same way in all three versions, from a green wireframe through a white flash to the yellow and blue logo; the kiosk build just boots about 0.4 seconds sooner, so a screenshot at the same frame catches a different moment.

**What makes it a kiosk build.** Its main menu is cut down. The ring shows five items, Adventure, Options, Print, Link-Up and Bonus, but only the first two do anything: in the menu's ring record (`$F1:64C5`), Print, Link-Up and Bonus have the action byte `$FF`, no action, where retail's record (`Ring_00`) opens their rings or starts the link. (Link-Up is on show from the start; retail hides it until it is unlocked.) So a kiosk player gets the adventure and the options, and nothing that needs a printer, a second console or a long sitting. Apart from that, nothing a store display usually adds could be found. Run in PyBoy with no input, it waits at the language select indefinitely (8 minutes tested), and once a language is chosen it waits at the title (5 minutes), on the world map (10 minutes) and in Jungle Hijinxs (10 minutes) without an attract mode, a demo, a time limit or a return to the title. It saves to the cartridge like retail, and a save survives a restart, so the save is not wiped at power-on. Its main loop keeps the same play-time clock as retail (frames, then BCD minutes and hours), and the only extra code reading that clock is the new-game routine that clears it. Two things do stand out in the code. Its version of `NewGame_InitState` works out the starting map location from the save file as retail does (`$2A` plus the world) and then overwrites it with a fixed `$2A`, so every game, new or loaded, would start at the same place; this was read from the code, not tried. And it has no `wGameModeBit`, the variable retail's game keeps the DK Barrels and Star Barrels options in. In the block of game-state variables at `$C309`, the kiosk build's `wSaveFile` is one byte higher than retail's (`$C30A`) and its `wMapFlags` one byte lower (`$C30F`), so it has two variables fewer in between, and retail has exactly two there that the kiosk build shows no sign of: `wLanguage` (the kiosk build's text loader reads the language straight from save RAM, `$B0C0`) and `wGameModeBit`. The options themselves are on show, though: the kiosk build's Options ring offers SFX, DK Barrels, Star Barrels and Sound Test from the start, where a new retail save shows only SFX and Sound Test until the others are unlocked, so the missing "you have unlocked…" messages fit a build with nothing to unlock. It also has a fifth item retail lacks, TITLE, followed by a number that goes from 1 to 5 with each press of A; the label reads TITLE in all five languages. None of these settings does anything yet. The four option variables (`$C976`–`$C979`, the same addresses as retail's `wFE_OptionSFX` to `wFE_OptionTitle`) are cleared when the front end starts, changed by the ring's toggle code (`$F1:49C9`–`$4A09`) and read back only by the routine that draws ON, OFF or the digit beside the label (`$F1:50A3`). A search of the whole ROM for their addresses finds nothing else, and the code that leaves the menu for a save file (`$F1:4D7A`) returns to the game without looking at them, where retail's packs the three options into `sOptions` first. A test in PyBoy agrees: with each variable forced on in turn while the Options ring was open, and the same button presses after that, all of work RAM, save RAM and the sound registers were byte-identical to an untouched run after a short stretch of Jungle Hijinxs; the values sit in memory until the level loads and clears them. So SFX, DK Barrels and Star Barrels were still switches wired to nothing when this build was made, and TITLE is one more of them: a 0–4 counter with a digit on screen and no reader. What it was meant to choose is not known. The game has three title pictures, not five, and the one shown is still picked by the boot counter in save RAM whatever TITLE says. Retail removed the item but kept everything behind it: action `$13` still counts `wFE_OptionTitle` from 0 to 4 in `FE_SelectRingItem`, `FE_DrawRingExtras` still draws its digit for a fifth item of the Options ring at the columns in `OptionColumns_Title`, and retail's ring has only four items, so neither can run. So the cartridge is an earlier build of the whole game with three menu items switched off for display units, rather than retail with a kiosk mode added.

**Two teams.** In every language, entries 1–5 and 9–12 of text group 12 are results for a race between a Red Team and a Yellow Team: "Great job, Red Team!", "Hoorah, Yellow Team!", "You beat the crafty crocodiles and were first past the post!", "What happened to the Red Team? Those guys need more practice!", "The Yellow Team finished ages ago! Not up to scratch?" and so on ("Prima, Rotes Team!", "Bravo, équipe rouge!", "¡Buen trabajo, Equipo Rojo!"). The display build was evidently made for an event with two competing teams. Retail still has those slots: entries 1–7 all point to the "If I was playing, I'd have found everything! There must be some bonus rooms you haven't found!" message and entries 9–12 to "DK, my boy! Where is your pal Diddy?", and its code loads only entries 0, 7 and 8 (`ld de, $1800`, `$1807`, `$1808` in bank `$0F`). In the kiosk build those two sentences are still separate strings (entries 6 and 7); retail joined them. No code in the kiosk build loads text group 12 at all (its only text loads are in the shop code of bank `$0F`), so the team messages, like Cranky's normal end-of-game lines, appear to be written but not connected; a load through a computed address would not show up this way.

**Other text.** The kiosk strings have no blank lines inside long messages, where retail adds them (in "I never liked those sticker packs. They make your bananas turn green!", for instance), which looks like retail reflowing its text into pages. The Crosshair Cranky game names are on one line each ("Kremling Krackdown" rather than "Kremling / Krackdown"), the fourth is spelt "Buddy's Beware" rather than "Buddies Beware", and the strings for "Galleon Gunner" and "Return to island map" are empty. The hint group (group 4: "Gnawty beaver can be rolled or jumped on." and the like) ends with the sticker pack line once; in retail that line fills five slots (entries 32–36 point to the same string), which is why retail has 274 string slots per language and the kiosk build 270.

**Level maps.** The kiosk build has the same 112 maps, with its level descriptors in the same format at `$04:5EB1` (retail `$04:5FC4`), mostly in the same order. Decompressing every map layer of both builds and pairing each retail map with its closest kiosk map, 84 maps are identical in every layer and 28 differ, almost all very little:

| Map | Cells that differ (blocks, attributes, terrain) | What it is |
|---|---|---|
| Tree Top Town | 246, 238, 6 | the bottom row of the map (row 10), all 246 columns: retail fills it with plain orange blocks, the kiosk build leaves it empty |
| Misty Mine | 34, 34, 0 | cells in the rock and in the empty area under the floor, outside what the camera shows |
| Orang-utan Gang | 19, 16, 28 | one spot around columns 182–192, where the dirt path and its ledge are shaped differently |
| Bouncy Bonanza, area 1 | 11, 8, 0 | the top of the first shaft: the kiosk build closes it with dark cave blocks, retail continues the walls to the top |
| Elevator Antics | 2, 2, 39 (+5) | a small pair of stubs at the foot of a wall in the kiosk build, plain wall in retail |
| Ice Age Alley | 1, 1, 0 | one cell where a tree top meets the mountains |
| 22 others | terrain only, 1 to 51 cells each | Jungle Hijinxs (4), Ropey Rampage (13), Barrel Cannon Canyon (20, and 44 in its first area), Reptile Rumble (46), Bouncy Bonanza (51), Poison Pond (31), Blackout Basement area 1 (43), Mine Cart Carnage (39), Necky Nutmare (15) and others |

The terrain layer is the collision map (what each 32×32 cell counts as for walking and falling), so most changes are invisible adjustments to where the Kongs can stand. No level was redesigned.

**Objects.** What a level object becomes is decided by its record. Each record in a level's object list (8 bytes: index, flags, x, y, pointer) is copied into the tables at `$A8xx`–`$AExx` by `LoadLevelObjects`, and `SpawnLevelObjects` reads bits 4–5 of the flags: `$00` makes the pointer a 16-byte banana string block in bank `$03` (`SpawnBananaString`), `$10` a group of objects (`SpawnObjectGroup`), and `$20`/`$30` an object initialiser list in bank `$0E`, applied by `InitObject`, which sets the object's handler and the rest. So the type of an object is the handler its initialiser list sets. Comparing every level's list by type and position (kiosk handlers named after the retail handler found at the same positions), 67 of the 112 lists have the same objects, 31 more differ only in where objects are placed (mostly by a few pixels), and 14 have objects one build has and the other does not:

| Level | Only in retail | Only in the kiosk build |
|---|---|---|
| Torchlight Trouble | all 4 Squawks crates | none; no level of the kiosk build has a Squawks crate |
| Misty Mine | 36 `SetBrightness` objects along the level | none; no level of the kiosk build has them |
| Tree Top Town | 2 barrel cannons and 2 object groups near the end | |
| Manic Mincers, Poison Pond, Elevator Antics | 4, 4 and 2 object groups beside existing ones | |
| Snow Barrel Blast | a barrel cannon and a KONG letter | |
| Barrel Cannon Canyon, area 1 | a third column of banana strings | |
| Platform Perils, Mine Cart Madness | a banana string each | |
| the area `LevelDesc_UnusedRoom1` (unreachable in both builds; empty in retail) | | a return exit, an Expresso crate, 8 banana strings and an extra-life balloon, placed at x 674–1391 although the room is one screen wide: leftovers of a larger area (see Unused rooms in [`unused.md`](unused.md)) |
| Tanked Up Trouble, Blackout Basement area 1, Jungle Hijinxs | | an item and 2 banana strings; an item; an item |

Two of the moves are larger. In Very Gnawty's Lair, Necky's Nuts and Gang-Plank Galleon the DK barrel (`DKBarrel2`) stands at x 92 in the kiosk build instead of 71, and Very Gnawty starts at x 160 instead of 240. Their kiosk handlers sit at other addresses (`$0A:5649` and `$0A:41E9`), but they are the same objects: their initialiser lists set the same values in every field that is not an address, their animations show the same tiles at the same speed (all 8 frames of the barrel, the one frame of Very Gnawty), and their code matches instruction for instruction once addresses are masked (36 and 38 of the first 40 instructions; the rest store the same next handler, moved).

The Gnawty at the start of Jungle Hijinxs is one of the small moves: it is a `Gnawty_Red` in both builds, but it starts at x 347 in the kiosk build instead of 307. In retail it is created as the level begins and walks into Donkey Kong within three seconds; in the kiosk build it only appeared once the Kongs moved right.

**Crosshair Cranky.** With Bonus switched off, none of this can be reached on the cartridge as it is. To see it, one byte was changed in a scratch copy (Bonus given retail's action, "open ring 2") and the copy played in PyBoy. The Bonus ring then has three items, Funky Fishing, Hi-Score and Crosshair Cranky (retail has View Items as well). Crosshair Cranky opens a ring retail does not have, ring 14, a plain menu of five games: Kremling Krackdown, Kremling & Kong, Barrel O'Kremlings, Wanted and Buddy's Beware. Each starts straight away through ring action `$8A`, shows its instruction screen and plays: the crosshair, the targets and the score counter all work. There is no island map, and nothing is unlocked one game at a time.

This explains two leftovers in retail. Action `$8A` is still in retail's action table (`FE_Action_CrankyFromRing`: it starts Crosshair Cranky with the chosen ring item as the game), though no retail ring uses it, since retail starts the game from the island map instead (action `$8D`). And the table that turns a menu position into a game number in the kiosk build, `{3,4,1,2,0,5}` at `$FE:4077`, is retail's unused `CrankyModeToGame_Unused`: it is this menu's order.

**Galleon Gunner.** It is not on the kiosk build's menu, but it is in the ROM, in an earlier form, and it runs. Changing the first entry of that table to 5 in the scratch copy and choosing the first game starts it: the side of the galleon with its portholes, the crosshair, the score counter and cannon smoke from the portholes all appear (under Kremling Krackdown's instruction screen, since the menu slot is that game's). Present in the ROM: its entry in the background table (here in bank `$FE` at `$63B4`, the sixth entry, picture 143 with song `$06`, as in retail), the first 12 of the 44 tiles of its background animation (`$F5:6D00`; in retail these tiles appear nowhere else), and its code. Searching the kiosk build's banks `$F5` and `$FE` for each retail Galleon Gunner routine, with addresses masked, finds the sinking ship, the cannon shot spawner and the game's spawner instruction for instruction (each shape occurs only once in retail, in that routine), and the setup, reloading, losing check, gradient and cannonball routines largely (18 to 21 of the first 24 instructions; the other games' setup routines also changed, to 13–15). Its shooting routine (14), its ship (13) and its target updates (11) are clearly different, while the other games' shooting routines and actors match completely, so Galleon Gunner was still being worked on. Missing: its name, which retail takes from the level-name list (blank here), and any way in. Retail's way in is the island map, world map 7, drawn by the main game's map code in bank `$05`: seven locations of type 6 (Cranky's hut and the six games) open as `sCrankyUnlock` rises, and at `$05:43F2` the code ORs the level `$29` byte of the three save files and, if Gang-Plank Galleon has been beaten, shows the galleon that is the Galleon Gunner node. The kiosk build has none of that: its location table (`$05:4656`, otherwise the same as retail's at `$05:491E`) has empty records where retail has the seven type-6 locations, no code in its bank `$05` checks for map 7, and none of it reads `sCrankyUnlock` or those save bytes. The island map came later.

**Music.** All 35 songs write the same values to the sound chip as retail, except the ending's noise channel, for the same reason as in the Japanese version.

## Two sound quirks of the retail ROM

Comparing the music turned up two places where retail songs read data that is not what it looks like, which is why moving code or tables changes their sound.

`mus_wave` selects the wave channel's waveform by a byte offset into `WavePatterns` (`$36F8`), which holds nine 16-byte patterns, offsets `$00`–`$80`. Song `$03`, the water levels' theme, also uses `$A0` and `$E0`, past the end of the table. `LoadWavePattern` copies the 16 bytes found there into the wave RAM regardless: for `$A0` part of `SongTempos`, for `$E0` part of the `SongChannels` pointer table. The Japanese build moved song data, so those pointers, and with them the waveform, differ.

A note is an index into `NotePeriods` (`$3607`), 63 frequency values, and the channel's transpose is added first. The noise channel's notes are 63–79, which index on into the 17 entries that follow (`NoiseNotes`, `$3685`): noise settings, used by the percussion of every song. The ending's noise channel has a `mus_octave_up` before its first note, so where its script says 69 and 78 it plays 81 and 90, past the end of that table too. Note 81 reads two bytes of the code of `ResetSoundHardware`, and note 90 the `ld bc, WavePatterns` instruction inside `LoadWavePattern`: its opcode and the low byte of the table's address, `$F8` in retail, `$A5` in the Japanese build and a different value again in the kiosk build, because the table sits elsewhere in each. That is the one difference in their endings.

## Not checked yet

For the Japanese version: decoding all of its text with the font (and confirming the control codes), its title screen graphics and the other front-end changes, and whether the moved code hides any change in behaviour. For the kiosk demo: whether the team messages are reached by some path the static search misses, what the fixed starting location does in play, how Torchlight Trouble plays without Squawks and Misty Mine without its brightness objects, whether the Tree Top Town row and the other visible map changes can be seen in play, what the TITLE option was meant to choose (nothing reads it), whether a full round of each Crosshair Cranky game ends properly (each was only played for some seconds), and its Funky Fishing and Hi-Score, which were not opened.
