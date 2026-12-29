# What has been tested

Everything here was run in mGBA next to the original with the same buttons, not
on a real GBA.

| Part | State |
|---|---|
| Logos, language menu, title | Works; all three title pictures match |
| Menus, in all five languages | Works: files (copy, erase), options, sticker book, Hi-Score, view items, alphabet, Make Flag, and what the printer, link and infrared screens do with nothing connected. Of 1,310 pictures compared, 1,275 are the same to the pixel. 15 differ by 5 pixels in the copy menu, where the Game Boy Color leaves out a sprite because it shows only 10 on a line; the other 20 are inside Funky's Fishing |
| Every entrance in the game (237: levels, bonus rooms, bosses, animal bonuses, Candy's Challenges, unused rooms) | Run in step with the original for 200 turns of the game's main loop: the player, all objects and the camera in memory are identical |
| Leaving and coming back to rooms, and starting all over the levels (351 starts) | The same, but for 3 starts with a Kong put outside the map, which play cannot reach as far as is known |
| World maps, shops, bosses, Banana Hoard, dying, game over | Works, all in step with the original |
| Ending and credits | Works |
| Speed | No level is slower than on the Game Boy Color; crowded rooms slow down less |
| Levels on the whole screen | One or more pictures of each level type looked at next to the original: jungle, cave, water, treetop, mine, minecarts, snow, ice cave, temple, factory, all bosses, animal bonus, bonus rooms |
| Same play with and without the whole screen | All 41 levels run for 1200 frames with the same buttons, in both builds: camera and all objects in RAM are the same until the level loads again (after losing a life). Loading is up to about 10 frames faster on the whole screen, so the same buttons then come at another moment |
| Whole levels, from start to exit | Played with buttons only, by routes that `test/findroute.c` finds on the original and `test/playroute.c` repeats. 40 of the 41 so far: Jungle Hijinxs, Ropey Rampage, Orang-utan Gang, Barrel Cannon Canyon, Reptile Rumble, Bouncy Bonanza, Manic Mincers, Elevator Antics, Platform Perils, Trick Track Trek, Mine Cart Madness, Winky's Walkway, Misty Mine, Stop & Go Station, Loopy Lights, Mine Cart Carnage, Poison Pond, Croctopus Chase, Coral Capers, Clam City, Millstone Mayhem, Temple Tempest, Snow Barrel Blast, Ice Age Alley, Tree Top Town, Rope Bridge Rumble, Vulture Culture, Forest Frenzy, Slipslide Ride, Torchlight Trouble, Oil Drum Alley, Blackout Basement, Necky Nutmare, Very Gnawty's Lair, Necky's Nuts, Bumble B Rumble, Really Gnawty Rampage, Boss Dumb Drum, Necky's Revenge, Gang-Plank Galleon. Kong and camera are the same at every turn, the level is saved as cleared, and the pictures are 240x160 with nothing wrong at their edges (Necky's Nuts, Necky's Revenge and Boss Dumb Drum are narrower rooms, with leaves at the sides) |
| Speed on the whole screen | No frames lost in those runs; in 7 levels measured, 24-34% of the time is used, 76% in the worst frame |
| Pictures from DKC on the GBA | Looked at: title, menus, all eight maps, the three shops, Game Over, Necky's rooms, Banana Hoard, the credits' first half, Funky's Fishing, Galleon Gunner. Fades follow the game's, no part got slower, and without them the ROM is the same as before. Made from the European ROM; the American and Japanese ones should work but were not tried |
| K. Rool's fight and false credits on the whole screen | Played, and pictures looked at: nothing wrong seen |
| The ending and the real credits on the whole screen | Run through, but not looked at closely |
| Pausing, leaving a level, soft reset | Works |
| Saving | The save memory is the same, byte for byte, and each version loads the other's file |
| Sound | Every write to the sound hardware is the same in every song and all 72 effects of the sound test, and it is as loud |
| Funky's Fishing | Works at full speed: from the same start the two versions stay the same for thousands of frames. Speech and effects use the GBA's sampled channel |
| Hi-Score screen, entering a name | Works |
| Crosshair Cranky: map, instructions, all six games, pause, losing, unlocks | Works at full speed; winning was tried in two of the six |

Known differences:

- Menus open about a tenth of a second sooner, and levels load faster.

Not tested: a real GBA, the levels not named above from start to finish (each was
entered directly, and bosses were hit by changing memory), a real Game Boy
Printer, Funky's Fishing beyond level 4, and a second player on the link cable
or infrared.
