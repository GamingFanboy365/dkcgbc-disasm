#!/usr/bin/env python3
"""Redraw a picture the way the Game Boy Color game draws its own.

  python3 gba/tools/gbcstyle.py IN.png OUT.png [--game baserom.gbc]

The picture (any size in steps of 8 pixels, usually 240x160 from DKC on the
GBA) is brought down to what a Game Boy Color background can show: 8 palettes
of 4 colours, one palette for each 8x8 tile, and 512 different tiles. The hardware's limits alone don't
give the game's look, so this follows what its own pictures do (measured on
its credits scenes, huts, treehouse and maps):

  - a material is black and three shades; only bright things such as sky have
    a palette without black, and deep shadow is always pure black;
  - few colours in all, the same ones shared between palettes, so that no seam
    shows where one tile's palette ends;
  - no dither pattern: flat patches whose edges are ragged by a pixel or two,
    and hardly any single pixels standing alone.

With --game, every colour is one that the game itself uses in its levels: they
are read from the ROM (55 sets of 8 palettes in bank $80, 519 colours in all;
72% of the palettes hold pure black, and the usual steps of a material are 0,
29%, 61% and 100% of its lightest shade).

The numbers to aim at, from the game's scenes: 13-20 colours, 5-15% black,
13-30% of pixels different from the one to the right, 1-4% standing alone.
They are printed for each picture.

OUT.png is a normal picture to look at. With --data NAME the tiles (4 bits per
pixel), map and colours are written as NAME.tiles, NAME.map and NAME.pal in
the GBA's format. Pictures made from a ROM belong to that ROM: do not commit
them.
"""
import argparse

import numpy as np
from PIL import Image

# Colours are compared as brightness and two hues, the hues counting extra: by
# brightness alone a red carpet or a blue curtain would just look dark.
HUE = 1.5
LIGHT = np.array([0.36, 0.50, 0.14])
SPACE = np.array([LIGHT, HUE * 0.6 * np.array([0.6, -0.5, -0.1]), HUE * 0.4 * np.array([-0.2, -0.4, 0.6])]).T
BACK = np.linalg.inv(SPACE)


def to555(c):
    return np.clip(np.round(np.asarray(c) / 255 * 31), 0, 31) * 255 / 31


def game_colours(rom):
    """Every colour in the levels' background palettes (BGPaletteSet_00 onwards)."""
    d = open(rom, "rb").read()
    if d[0x134:0x143] != b"DK COUNTRY\0BDDE":
        raise SystemExit("%s is not the USA/Europe Donkey Kong Country for Game Boy Color" % rom)
    v = np.unique(np.frombuffer(d, "<u2", 55 * 8 * 4, 0x80 * 0x4000 + 0x257) & 0x7FFF).astype(int)
    return np.stack([v & 31, v >> 5 & 31, v >> 10 & 31], 1) * 255 / 31


def prepare(im, black, contrast, colour, gamma):
    """Shadows down to black, a little more contrast and colour."""
    a = np.asarray(im.convert("RGB"), float) / 255
    y = 0.5 * (a @ LIGHT) + 0.5 * a.max(2)       # a strong colour is not a shadow
    # what is nearly black ends up black too, so stop a little short of it;
    # and a bright picture has no deep shadow to find
    lo = np.clip(np.quantile(y, black) - 0.10, 0, 0.22)
    n = np.clip((y - lo) / (1 - lo), 0, 1)
    n = np.clip(0.5 + (n ** gamma - 0.5) * contrast, 0, 1) * (n > 0)
    a = a * (n / np.maximum(y, 1e-3))[..., None]
    g = (a @ LIGHT)[..., None]
    a = g + (a - g) * colour
    top = a.max(2, keepdims=True)                # too strong a colour: darker, not paler
    return np.clip(a / np.maximum(top, 1), 0, 1) * 255


def ragged(h, w, rng):
    """Noise in short runs along a row: it makes the edges of patches wander."""
    n = rng.random((h, w))
    keep = rng.random((h, w)) < 0.55
    for x in range(1, w):
        n[:, x] = np.where(keep[:, x], n[:, x - 1], n[:, x])
    return n - 0.5


def dist(px, pal):
    return ((px[:, None] - pal) ** 2).sum(2)


def shades(px, dark, rng, start):
    """Black and three shades for these pixels, or four shades for a bright palette."""
    if len(px) > 4000:
        px = px[rng.choice(len(px), 4000, False)]
    if start is None:
        o = px[px[:, 0].argsort()]
        start = o[[int(len(o) * q) for q in (0.05, 0.3, 0.6, 0.92)]]
    c = start.copy()
    for _ in range(12):
        if dark:
            c[0] = 0
        n = dist(px, c).argmin(1)
        for i in range(4):
            if (n == i).any():
                c[i] = px[n == i].mean(0)
    if dark:
        c[0] = 0
    return c


def share(pals, use, limit):
    """Make palettes use the same colours: join the closest ones until `limit` are left."""
    c = pals.reshape(-1, 3).copy()
    u = use.reshape(-1).astype(float) + 1e-3
    group = list(range(len(c)))
    cols = {i: (c[i], u[i]) for i in group}
    while True:
        k = list(cols)
        p = np.array([cols[i][0] for i in k])
        n = np.array([cols[i][1] for i in k])
        d = ((p[:, None] - p) ** 2).sum(2) * (n[:, None] * n / (n[:, None] + n)) ** 0.35
        d[(np.abs(p) < 1e-6).all(1)] *= 4                  # leave black alone unless it is black already
        same = ((p[:, None] - p) ** 2).sum(2) < 1e-6
        d[same] = 0
        # two colours of one palette stay two
        for a in range(len(k)):
            for b in range(len(k)):
                if a == b or (not same[a, b] and {g // 4 for g in range(len(c)) if group[g] == k[a]}
                              & {g // 4 for g in range(len(c)) if group[g] == k[b]}):
                    d[a, b] = np.inf
        a, b = np.unravel_index(d.argmin(), d.shape)
        if not np.isfinite(d[a, b]) or (d[a, b] > 0 and len(k) <= limit):
            break
        if np.abs(p[a]).max() < 1e-6 or np.abs(p[b]).max() < 1e-6:
            m = np.zeros(3)
        else:
            m = (p[a] * n[a] + p[b] * n[b]) / (n[a] + n[b])
        cols[k[a]] = (m, n[a] + n[b])
        group = [k[a] if g == k[b] else g for g in group]
        del cols[k[b]]
    return np.array([cols[g][0] for g in group]).reshape(pals.shape)


def untile(t, w, h):
    return t.reshape((h // 8, w // 8, 8, 8) + t.shape[2:]).swapaxes(1, 2).reshape((h, w) + t.shape[2:])


def settle(who, err, tiles, pals, w, h, weight=5.0):
    """Choose palettes again so that neighbouring tiles agree along their common edge."""
    cols, rows = w // 8, h // 8
    t = tiles.reshape(-1, 8, 8, 3)
    drawn = np.stack([p[dist(tiles.reshape(-1, 3), p).argmin(1)].reshape(-1, 8, 8, 3) for p in pals], 1)
    off = drawn - t[:, None]                     # how each palette would be wrong, pixel by pixel
    edge = [(-1, 0, off[:, :, :, 0], off[:, :, :, 7]), (1, 0, off[:, :, :, 7], off[:, :, :, 0]),
            (0, -1, off[:, :, 0], off[:, :, 7]), (0, 1, off[:, :, 7], off[:, :, 0])]
    who = who.copy()
    for _ in range(6):
        before = who.copy()
        for i in range(len(who)):
            c = err[i].copy()
            for dx, dy, mine, theirs in edge:
                x, y = i % cols + dx, i // cols + dy
                if 0 <= x < cols and 0 <= y < rows:
                    j = y * cols + x
                    c += weight * ((mine[i] - theirs[j, who[j]]) ** 2).sum((1, 2))
            who[i] = c.argmin()
        if (who == before).all():
            break
    return who


def tidy(out, who, pals, tiles, w, h, slack):
    """Give a pixel that stands alone the colour of the neighbour that suits it best."""
    ids = {}
    key = np.array([[ids.setdefault(tuple(np.round(c, 3)), len(ids)) for c in p] for p in pals])
    pal_at = untile(np.repeat(who[:, None], 64, 1), w, h)
    want = untile(tiles, w, h)
    idx = untile(out, w, h).copy()
    for _ in range(3):
        k = key[pal_at, idx]
        p = np.pad(k, 1, constant_values=-1)
        near = np.stack([p[1:-1, :-2], p[1:-1, 2:], p[:-2, 1:-1], p[2:, 1:-1]], 2)
        alone = ~(near == k[..., None]).any(2)
        n = 0
        for y, x in zip(*np.nonzero(alone)):
            q = pal_at[y, x]
            cost = ((pals[q] - want[y, x]) ** 2).sum(1)
            pick = [i for i in range(4) if key[q, i] in near[y, x]]
            if pick:
                b = min(pick, key=lambda i: cost[i])
                if cost[b] - cost[idx[y, x]] < slack:
                    idx[y, x] = b
                    n += 1
        if not n:
            break
    return idx.reshape(h // 8, 8, w // 8, 8).swapaxes(1, 2).reshape(-1, 64)


def fewer_tiles(out, who, pals, w, h, limit):
    """Draw the tiles that differ least from another one with that other tile, until they fit."""
    while True:
        looks = {}
        for i, t in enumerate(out):
            q = t.reshape(8, 8)
            looks.setdefault(min(v.tobytes() for v in (q, q[:, ::-1], q[::-1], q[::-1, ::-1])), []).append(i)
        over = len(looks) - limit
        if over <= 0:
            return out, who
        first = np.array([c[0] for c in looks.values()])
        size = np.array([len(c) for c in looks.values()])
        seen = pals[who[first][:, None], out[first]].reshape(-1, 8, 8, 3).astype(np.float32)
        best = np.full((len(first),) * 2, np.inf, np.float32)
        turn = np.zeros(best.shape, int)
        a = seen.reshape(len(seen), -1)
        for f, v in enumerate((seen, seen[:, :, ::-1], seen[:, ::-1], seen[:, ::-1, ::-1])):
            b = v.reshape(len(v), -1)
            d = (a ** 2).sum(1)[:, None] + (b ** 2).sum(1) - 2 * a @ b.T
            turn[d < best] = f
            best = np.minimum(best, d)
        np.fill_diagonal(best, np.inf)
        cost = best * size[:, None]
        out, who = out.copy(), who.copy()
        moved, kept = set(), set()
        cells = list(looks.values())
        for k in np.argsort(cost, None):
            i, j = divmod(int(k), len(first))
            if over <= 0:
                break
            if i in moved or i in kept or j in moved or size[i] > 1:
                continue
            q = out[first[j]].reshape(8, 8)
            q = (q, q[:, ::-1], q[::-1], q[::-1, ::-1])[turn[i, j]]
            out[cells[i][0]], who[cells[i][0]] = q.ravel(), who[first[j]]
            moved.add(i)
            kept.add(j)
            over -= 1


def convert(rgb, count=8, colours=20, seed=1, rounds=12, rough=22.0, slack=700.0, allowed=None, limit=512):
    rng = np.random.default_rng(seed)
    h, w = rgb.shape[:2]
    cut = lambda a: a.reshape(h // 8, 8, w // 8, 8, 3).swapaxes(1, 2).reshape(-1, 64, 3)
    tiles = cut(rgb) @ SPACE
    noisy = cut(np.clip(rgb * (1 + ragged(h, w, rng)[..., None] * rough / 100), 0, 255)) @ SPACE
    feat = np.concatenate([tiles.mean(1), tiles.std(1) * 0.7], 1)
    c = feat[rng.choice(len(feat), 1)]
    while len(c) < count:                        # start from tiles that differ most
        d = dist(feat, c).min(1)
        c = np.vstack([c, feat[rng.choice(len(feat), p=d / d.sum())]])
    who = dist(feat, c).argmin(1)
    pals = np.zeros((count, 4, 3))
    known = np.zeros(count, bool)
    for r in range(rounds):
        for i in range(count):
            s = tiles[who == i].reshape(-1, 3)
            if len(s):
                dark = (s[:, 0] < 40).mean() > 0.01 or np.median(s[:, 0]) < 120
                pals[i] = to555(np.clip(shades(s, dark, rng, pals[i] if known[i] else None) @ BACK, 0, 255)) @ SPACE
                known[i] = True
        if r >= rounds - 4:                      # share colours, then let the tiles settle again
            use = np.array([np.bincount(dist(tiles[who == i].reshape(-1, 3), pals[i]).argmin(1), minlength=4)
                            if (who == i).any() else np.zeros(4) for i in range(count)])
            pals = to555(share(pals, use, colours) @ BACK) @ SPACE
            if allowed is not None:
                own, more = allowed @ SPACE, np.array([1, 2, 2])     # keep the hue first
                pals = own[dist(pals.reshape(-1, 3) * more, own * more).argmin(1)].reshape(pals.shape)
        err = np.stack([dist(tiles.reshape(-1, 3), p).min(1).reshape(-1, 64).sum(1) for p in pals], 1)
        who = err.argmin(1)
        if r < rounds - 5:
            for i in range(count):               # a palette nobody wants goes to the worst tile
                if not (who == i).any():
                    who[err[np.arange(len(who)), who].argmax()] = i
                    known[i] = False
    who = settle(who, err, tiles, pals, w, h)
    out = np.stack([dist(noisy[t], pals[who[t]]).argmin(1) for t in range(len(tiles))])
    out = tidy(out, who, pals, tiles, w, h, slack)
    out, who = fewer_tiles(out, who, pals, w, h, limit)
    return out, who, np.abs(np.round(pals @ BACK, 3)), err[np.arange(len(who)), who].sum()


def picture(out, who, colours, w, h):
    return Image.fromarray(np.round(untile(colours[who[:, None], out], w, h)).astype(np.uint8))


def measure(im):
    a = np.asarray(im.convert("RGB")).astype(int) @ np.array([65536, 256, 1])
    p = np.pad(a, 1, constant_values=-1)
    alone = (p[1:-1, :-2] != a) & (p[1:-1, 2:] != a) & (p[:-2, 1:-1] != a) & (p[2:, 1:-1] != a)
    return "%d colours, %.0f%% black, %.0f%% differ, %.0f%% alone" % (
        len(np.unique(a)), 100 * (a == 0).mean(), 100 * (a[:, 1:] != a[:, :-1]).mean(), 100 * alone.mean())


def data(out, who, colours):
    """GBA tiles (each different one once), map entries, and palettes."""
    seen, tiles, entries = {}, [], []
    for t, p in zip(out, who):
        t = t.reshape(8, 8)
        for f, v in ((0, t), (1, t[:, ::-1]), (2, t[::-1]), (3, t[::-1, ::-1])):
            if v.tobytes() in seen:
                entries.append(seen[v.tobytes()] | f << 10 | int(p) << 12)
                break
        else:
            seen[t.tobytes()] = len(tiles)
            entries.append(len(tiles) | int(p) << 12)
            tiles.append(t)
    raw = np.array(tiles, np.uint8).reshape(-1, 32, 2)
    pal = np.zeros((len(colours), 16), "<u2")
    c = np.round(colours / 255 * 31).astype(int)
    pal[:, :4] = c[..., 0] | c[..., 1] << 5 | c[..., 2] << 10
    return (raw[..., 0] | raw[..., 1] << 4).astype(np.uint8).tobytes(), np.array(entries, "<u2").tobytes(), pal.tobytes()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--game", metavar="ROM", help="use only colours from this ROM of the Game Boy Color game")
    ap.add_argument("--tiles", type=int, default=512, help="how many different tiles at most")
    ap.add_argument("--palettes", type=int, default=8)
    ap.add_argument("--colours", type=int, default=22, help="how many different colours in all")
    ap.add_argument("--black", type=float, default=0.10, help="share of the picture that becomes deep shadow")
    ap.add_argument("--contrast", type=float, default=1.10)
    ap.add_argument("--saturation", type=float, default=1.45)
    ap.add_argument("--gamma", type=float, default=1.35, help="above 1: darker middle shades, as the game has")
    ap.add_argument("--tries", type=int, default=3, help="keep the best of this many starts")
    ap.add_argument("--data")
    a = ap.parse_args()
    im = Image.open(a.input).convert("RGB")
    w, h = im.width // 8 * 8, im.height // 8 * 8
    rgb = prepare(im.crop((0, 0, w, h)), a.black, a.contrast, a.saturation, a.gamma)
    own = game_colours(a.game) if a.game else None
    out, who, colours, _ = min((convert(rgb, a.palettes, a.colours, s, allowed=own, limit=a.tiles) for s in range(a.tries)), key=lambda r: r[3])
    pic = picture(out, who, colours, w, h)
    pic.save(a.output)
    tiles, entries, pal = data(out, who, colours)
    print("%s: %d different tiles, %s" % (a.output, len(tiles) // 32, measure(pic)))
    if a.data:
        for ext, d in ((".tiles", tiles), (".map", entries), (".pal", pal)):
            with open(a.data + ext, "wb") as f:
                f.write(d)


if __name__ == "__main__":
    main()
