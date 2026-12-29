# What has been tested

Everything here was run in mGBA next to the original with the same buttons, not
on a real GBA.

| Part | State |
|---|---|
| Logos, language menu, title | Works; all three title pictures match |
| Menus, in all five languages | Works: files (copy, erase), options, sticker book, Hi-Score, view items, alphabet, Make Flag, and what the printer, link and infrared screens do with nothing connected. Of 1,310 pictures compared, 1,275 are the same to the pixel. 15 differ by 5 pixels in the copy menu, where the Game Boy Color leaves out a sprite because it shows only 10 on a line; the other 20 are inside Funky's Fishing |
| World map (Kongo Jungle) | Works |
| Jungle Hijinxs | Works at full speed |
| Levels on the whole screen | One or more pictures of each level type looked at next to the original: jungle, cave, water, treetop, mine, minecarts, snow, ice cave, temple, factory, all bosses, animal bonus, bonus rooms |
| Same play with and without the whole screen | All 41 levels run for 1200 frames with the same buttons, in both builds: camera and all objects in RAM are the same until the level loads again (after losing a life). Loading is up to about 10 frames faster on the whole screen, so the same buttons then come at another moment |
| Speed on the whole screen | No frames lost in those runs; in 7 levels measured, 24-34% of the time is used, 76% in the worst frame |
| K. Rool's end and the credits on the whole screen | Not tested |
| Pausing, leaving a level, soft reset | Works |
| Saving | The save memory is the same, byte for byte, and each version loads the other's file |
| Sound | Every write to the sound hardware is the same in every song and all 72 effects of the sound test, and it is as loud |
| Funky's Fishing | Works at full speed: from the same start the two versions stay the same for thousands of frames. Speech and effects use the GBA's sampled channel |
| Hi-Score screen, entering a name | Works |
| Crosshair Cranky: map, instructions, all six games, pause, losing, unlocks | Works at full speed; winning was tried in two of the six |

Known differences:

- Menus open about a tenth of a second sooner, and levels load faster.

Not tested: a real GBA, a real Game Boy Printer, Funky's Fishing beyond level 4,
and a second player on the link cable or infrared.
