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

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tools"))
import backgrounds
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


def stall(g, room, layers=(0, 1), sky=None, low=112, clear=False, y=40, scale=.7, x=145, floor=90, sign=(82, 0, 135, 30), at=(122, 0)):
    """Candy's stall as a whole picture: the room from line y on, and the stall
    (layer 2) made smaller, so that the game's barrel stands on it: column 137 of
    it at x, line 125 at floor. The sign is the Game Boy Color's, because there
    it is a challenge and not a dance studio."""
    a = g.room(room, box=(0, y, W, y + H), layers=layers, back=sky)
    end = 168 - y                               # of the room: from there on more of it, darker
    a[end:] = g.room(room, box=(0, low, W, low + H - end), layers=layers, back=sky) * .45
    if sky and len(layers) > 1:                 # one colour, for the one at the top
        a[(abs(a.astype(int) - a[0, 100]) < 24).all(2)] = sky
    if clear:
        a[66:103, 44:84] = a[66:103, 84:124]    # no red flower behind the red Kong
    key = np.array([255, 0, 255])
    s = g.room(room, layers=(2,), back=tuple(key))
    mask = (s != key).any(2)
    s = np.where(mask[..., None], s, 0)
    size = round(W * scale), round(H * scale)
    im = gbcstyle.Image
    s = np.asarray(im.fromarray(np.dstack([s, mask * 255]).astype(np.uint8), "RGBA").convert("RGBa").resize(size, im.LANCZOS).convert("RGBA"))
    top, left = floor - round(125 * scale), x - round(137 * scale)
    for v in range(max(0, -top), min(size[1], H - top)):
        for u in range(max(0, -left), min(size[0], W - left)):
            if s[v, u, 3] > 127:
                a[v + top, u + left] = s[v, u, :3]
    x0, y0, x1, y1 = sign                       # of the Game Boy Color's screen
    b = np.array(backgrounds.render_screen(ROM, backgrounds.screen_record(ROM, 0x43, 0x6720)), np.uint8)[y0:y1, x0:x1]
    r = np.arange(y1 - y0)[:, None], np.arange(x1 - x0)[None]
    c = 7                                       # its corners are round
    dy = np.maximum(c - r[0], r[0] - (y1 - y0 - 1 - c)).clip(0)
    dx = np.maximum(c - r[1], r[1] - (x1 - x0 - 1 - c)).clip(0)
    a[at[1]:at[1] + y1 - y0, at[0]:at[0] + x1 - x0][dx + dy <= c + 2] = b[dx + dy <= c + 2]
    return a


# name: (whole or round_, its arguments, settings for gbcstyle)
ART = {
    "leaves": (round_, dict(room=193, left=0, right=200, layers=(1,)), {}),
    "game_over": (whole, dict(room=123, layers=(0,), back=(0, 0, 0)), dict(gamma=1.1)),
    "cranky": (whole, dict(room=130, y=8), dict(gamma=1.2, black=.06, colour=1.0, colours=28, tries=6)),
    "funky": (whole, dict(room=138, y=8), dict(gamma=1.05, black=.04, colour=1.7, colours=32, tries=6)),
    # Candy's stall, one for each world: art.c counts on their order
    "candy1": (stall, dict(room=171, layers=(0,), sky=(150, 215, 235), clear=True), dict(colour=1.2, tries=6)),
    "candy2": (stall, dict(room=172), dict(colour=1.2, colours=32, tries=6)),
    "candy3": (stall, dict(room=173), dict(colour=1.2, tries=6)),
    "candy4": (stall, dict(room=174, sky=(150, 215, 235)), dict(colour=1.2, tries=6)),
    "candy5": (stall, dict(room=175), dict(colour=1.2, tries=6)),
    "candy6": (stall, dict(room=176), dict(colours=32, tries=6)),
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
GAME, OWN, FOLDER, ROM = None, None, None, None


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
    global GAME, OWN, FOLDER, ROM
    preview = "--preview" in sys.argv
    rom, gbc, out = [a for a in sys.argv[1:] if a != "--preview"]
    GAME, OWN, FOLDER = dkcgba.Game(rom), gbcstyle.game_colours(gbc), out if preview else None
    ROM = open(gbc, "rb").read()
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
