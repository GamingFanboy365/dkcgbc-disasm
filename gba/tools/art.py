#!/usr/bin/env python3
"""The pictures round (and instead of) the Game Boy Color's screens: rooms of
Donkey Kong Country for the GBA, redrawn the way the Game Boy Color game is.

  python3 art.py GBAROM GBCROM OUTDIR [--preview]     writes OUTDIR/art.s (and PNGs)

  whole pictures   240x160, shown in place of the game's own
  surrounds        the 40 pixels left and right and 8 above and below it
"""
import multiprocessing
import os
import sys

import numpy as np

import dkcgba
import gbcstyle

W, H, X0, Y0 = 240, 160, 40, 8


def whole(g, room, y=0, **k):
    """A room from line y on. Rooms end at line 160: mirrored below that."""
    a = g.room(room, box=(0, y, W, H), **k)
    return np.concatenate([a, a[::-1][:y]])


def round_(g, room, left, right, y=0, tint=None, **k):
    """Two pieces of a (wide) room"""
    a = g.room(room, box=(left, y, left + W, y + H), **k).astype(float)
    a[:, W - X0:] = g.room(room, box=(right, y, right + X0, y + H), **k)
    if tint:                                    # one colour of light for all
        a = a.mean(2, keepdims=True) * np.array(tint)
    return np.clip(a, 0, 255).astype(np.uint8)


# name: (whole or round_, its arguments, settings for gbcstyle)
ART = {
    "leaves": (round_, dict(room=193, left=0, right=200, layers=(1,)), {}),
    "game_over": (whole, dict(room=123, layers=(0,), back=(0, 0, 0)), dict(gamma=1.1)),
    "cranky": (whole, dict(room=130, y=8), dict(gamma=1.2, black=.06, colour=1.0, colours=28, tries=6)),
    "funky": (whole, dict(room=138, y=8), dict(gamma=1.05, black=.04, colour=1.7, colours=32, tries=6)),
    "candy": (round_, dict(room=171, left=0, right=200), {}),
    "ship": (round_, dict(room=185, left=0, right=200), {}),
    "hoard": (round_, dict(room=152, left=0, right=200), {}),
    "fishing": (round_, dict(room=124, left=0, right=200), {}),
    "jungle": (round_, dict(room=114, left=60, right=580), {}),
    "mines": (round_, dict(room=116, left=245, right=590, y=20), {}),
    "valley": (round_, dict(room=117, left=0, right=625, y=10), {}),
    "glacier": (round_, dict(room=118, left=0, right=680, y=60, layers=(0, 1)), {}),
    "factory": (round_, dict(room=119, left=80, right=550), {}),
    "caverns": (round_, dict(room=120, left=130, right=500, y=20, tint=(.95, .75, .5)), {}),
    "island": (round_, dict(room=121, left=0, right=440, y=100), {}),
}
GAME, OWN, FOLDER = None, None, None


def make(name):
    how, args, style = ART[name]
    s = dict(black=.10, contrast=1.10, colour=1.45, gamma=1.2, colours=22, tries=3)
    s.update(style)
    rgb = gbcstyle.prepare(gbcstyle.Image.fromarray(how(GAME, **args)), s["black"], s["contrast"], s["colour"], s["gamma"])
    if how is round_:                           # what the game covers is not to be seen
        rgb[Y0 - 1:H - Y0 + 1, X0 - 1:W - X0 + 1] = 0
    out, who, colours, _ = min((gbcstyle.convert(rgb, 8, s["colours"], n, allowed=OWN, limit=512) for n in range(s["tries"])), key=lambda r: r[3])
    if FOLDER:
        gbcstyle.picture(out, who, colours, W, H).save(os.path.join(FOLDER, name + ".png"))
    return name, gbcstyle.data(out, who, colours)


def words(d):
    d = d + bytes(-len(d) % 4)
    v = np.frombuffer(d, "<u4")
    return "".join("\t.word %s\n" % ",".join("0x%x" % x for x in v[i:i + 12]) for i in range(0, len(v), 12))


def main():
    global GAME, OWN, FOLDER
    preview = "--preview" in sys.argv
    rom, gbc, out = [a for a in sys.argv[1:] if a != "--preview"]
    GAME, OWN, FOLDER = dkcgba.Game(rom), gbcstyle.game_colours(gbc), out if preview else None
    os.makedirs(out, exist_ok=True)
    with multiprocessing.get_context("fork").Pool() as p:
        made = p.map(make, ART, 1)
    s, table, total = "@ made by tools/art.py from the user's own ROM\n\t.section .rodata\n\t.align 2\n", "", 0
    for name, (tiles, cells, pal) in made:
        # colours 1-4, because 0 is clear; palettes 8-15
        pal = np.roll(np.frombuffer(pal, "<u2").reshape(8, 16), 1, 1).tobytes()
        cells = (np.frombuffer(cells, "<u2") + 0x8000).astype("<u2").tobytes()
        tiles = (np.frombuffer(tiles, np.uint8) + 0x11).tobytes()
        s += "art_%s:\n" % name + words(pal) + words(cells) + words(tiles)
        table += "\t.word art_%s, %d\n" % (name, len(tiles) // 4)
        total += len(pal) + len(cells) + len(tiles)
        print("%-10s %3d tiles" % (name, len(tiles) // 32))
    s += "\t.global art_table\nart_table:\n" + table
    with open(os.path.join(out, "art.s"), "w") as f:
        f.write(s)
    with open(os.path.join(out, "art.h"), "w") as f:
        f.write("enum { %s, ART_COUNT };\n" % ", ".join("ART_" + n.upper() for n in ART))
    print("%d bytes" % total)


if __name__ == "__main__":
    main()
