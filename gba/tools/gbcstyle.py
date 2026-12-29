#!/usr/bin/env python3
"""Redraw a picture the way the Game Boy Color game draws its own.

  python3 gba/tools/gbcstyle.py IN.png OUT.png [--palettes 8] [--contrast 1.15]

The picture (any size in steps of 8 pixels, usually 240x160 from DKC on the
GBA) is brought down to what a Game Boy Color background can show: 8 palettes
of 4 colours, one palette for each 8x8 tile, and two colours mixed in a fixed
4x4 pattern for the shades between, as Rare did. OUT.png is a normal picture
to look at; with --data NAME the tiles (4 bits per pixel, one palette row
each), map and colours are written as NAME.tiles, NAME.map and NAME.pal in the
GBA's format.

Pictures made from a ROM belong to that ROM: do not commit them.
"""
import argparse
import itertools

import numpy as np
from PIL import Image, ImageEnhance

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])
PAIRS = np.array(list(itertools.combinations(range(4), 2)))
WEIGHT = np.sqrt(np.array([0.30, 0.55, 0.15]))   # the eye sees green best
ROUGH = 0.10                                     # how much two mixed colours may differ


def to555(c):
    return np.clip(np.round(c / 255 * 31), 0, 31) * 255 / 31


def mix(px, pal):
    """Best mix of two palette colours for each pixel: (error, first, second, share of the second)."""
    a, b = pal[PAIRS[:, 0]], pal[PAIRS[:, 1]]
    d = b - a
    dd = (d ** 2).sum(1)
    t = np.clip(((px[:, None] - a) * d).sum(2) / np.maximum(dd, 1e-6), 0, 1)
    t = np.round(t * 8) / 8
    e = ((a + t[..., None] * d - px[:, None]) ** 2).sum(2) + ROUGH * dd * 4 * t * (1 - t)
    k = e.argmin(1)
    r = np.arange(len(px))
    return e[r, k], PAIRS[k, 0], PAIRS[k, 1], t[r, k]


def four(px, rng, start=None):
    """Four colours for these pixels (k-means, a little spread out for mixing)."""
    if len(px) > 3000:
        px = px[rng.choice(len(px), 3000, False)]
    if start is None:
        o = px[px.sum(1).argsort()]
        start = o[[int(len(o) * q) for q in (0.03, 0.35, 0.65, 0.97)]]
    c = start.copy()
    for _ in range(12):
        n = ((px[:, None] - c) ** 2).sum(2).argmin(1)
        for i in range(4):
            if (n == i).any():
                c[i] = px[n == i].mean(0)
    mid = c.mean(0)
    return mid + (c - mid) * 1.12


def convert(im, count=8, seed=1, rounds=14):
    rng = np.random.default_rng(seed)
    w, h = im.size
    rgb = np.asarray(im, float)
    tiles = rgb.reshape(h // 8, 8, w // 8, 8, 3).swapaxes(1, 2).reshape(-1, 64, 3) * WEIGHT
    feat = np.concatenate([tiles.mean(1), tiles.std(1) * 0.7], 1)
    c = feat[rng.choice(len(feat), 1)]
    while len(c) < count:                        # start from tiles that differ most
        d = ((feat[:, None] - c) ** 2).sum(2).min(1)
        c = np.vstack([c, feat[rng.choice(len(feat), p=d / d.sum())]])
    who = ((feat[:, None] - c) ** 2).sum(2).argmin(1)
    pals = [None] * count
    for _ in range(rounds):
        for i in range(count):
            if (who == i).any():
                p = four(tiles[who == i].reshape(-1, 3), rng, None if pals[i] is None else pals[i])
                pals[i] = to555(np.clip(p / WEIGHT, 0, 255)) * WEIGHT
        err = np.stack([mix(tiles.reshape(-1, 3), p)[0].reshape(-1, 64).sum(1) for p in pals], 1)
        new = err.argmin(1)
        for i in range(count):                   # a palette nobody wants goes to the worst tile
            if not (new == i).any():
                bad = err[np.arange(len(new)), new].argmax()
                new[bad] = i
                pals[i] = None
        if (new == who).all():
            break
        who = new
    out = np.zeros((len(tiles), 64), int)
    thr = np.tile((BAYER + 0.5) / 16, (2, 2)).ravel()
    for i in range(count):
        s = who == i
        if s.any() and pals[i] is not None:
            _, a, b, t = mix(tiles[s].reshape(-1, 3), pals[i])
            # the darker colour always takes the same places, so mixes line up across tiles
            la, lb = pals[i][a].sum(1), pals[i][b].sum(1)
            a, b, t = np.where(la <= lb, a, b), np.where(la <= lb, b, a), np.where(la <= lb, t, 1 - t)
            out[s] = np.where(t > np.tile(thr, s.sum()), b, a).reshape(-1, 64)
    colours = np.stack([np.zeros((4, 3)) if p is None else p / WEIGHT for p in pals])
    err = sum(mix(tiles[who == i].reshape(-1, 3), pals[i])[0].sum() for i in range(count) if (who == i).any())
    return out, who, colours, err


def picture(out, who, colours, size):
    w, h = size
    px = colours[who[:, None], out].reshape(h // 8, w // 8, 8, 8, 3).swapaxes(1, 2).reshape(h, w, 3)
    return Image.fromarray(np.round(px).astype(np.uint8))


def data(out, who, colours, size):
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
    ap.add_argument("--palettes", type=int, default=8)
    ap.add_argument("--contrast", type=float, default=1.15)
    ap.add_argument("--tries", type=int, default=3, help="keep the best of this many starts")
    ap.add_argument("--data")
    a = ap.parse_args()
    im = Image.open(a.input).convert("RGB")
    im = im.crop((0, 0, im.width // 8 * 8, im.height // 8 * 8))
    im = ImageEnhance.Color(ImageEnhance.Contrast(im).enhance(a.contrast)).enhance(1.15)
    out, who, colours, err = min((convert(im, a.palettes, s) for s in range(a.tries)), key=lambda r: r[3])
    picture(out, who, colours, im.size).save(a.output)
    tiles, entries, pal = data(out, who, colours, im.size)
    print("%s: %d different tiles" % (a.output, len(tiles) // 32))
    if a.data:
        for ext, d in ((".tiles", tiles), (".map", entries), (".pal", pal)):
            with open(a.data + ext, "wb") as f:
                f.write(d)


if __name__ == "__main__":
    main()
