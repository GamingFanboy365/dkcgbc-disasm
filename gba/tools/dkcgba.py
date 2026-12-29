#!/usr/bin/env python3
"""Rooms of Donkey Kong Country for the Game Boy Advance, from a ROM of it.

  python3 dkcgba.py GBAROM ROOM OUT.png       the room's layers on top of each other

Works for the American, European and Japanese ROMs: the tables are found by what
is next to them. A room has a palette and up to four layers; a layer has blocks
of 3 x 3 tiles, tiles, and a map of blocks. All are entries of one archive.
"""
import struct
import sys

import numpy as np

BASE = 0x08000000
ROOMS, ROOM_SIZE = 195, 0x60
PALETTES, BLOCKS, MAPS, TILES = 0, 2, 3, 4


def unpack(d, o):
    """The GBA BIOS's formats: $1x LZ77, $2x Huffman, $3x run lengths; $0x and $4x are not packed."""
    kind, n = d[o] >> 4, struct.unpack_from("<I", d, o)[0] >> 8
    o += 4
    if kind in (0, 4):
        return bytes(d[o:o + n])
    out = bytearray()
    if kind == 1:
        while len(out) < n:
            flags = d[o]
            o += 1
            for bit in range(8):
                if len(out) >= n:
                    break
                if flags & 0x80 >> bit:
                    size, back = (d[o] >> 4) + 3, ((d[o] & 15) << 8 | d[o + 1]) + 1
                    o += 2
                    for _ in range(size):
                        out.append(out[-back])
                else:
                    out.append(d[o])
                    o += 1
    elif kind == 3:
        while len(out) < n:
            c = d[o]
            if c & 0x80:
                out += d[o + 1:o + 2] * ((c & 0x7F) + 3)
                o += 2
            else:
                out += d[o + 1:o + 2 + c]
                o += 2 + c
    elif kind == 2:
        bits, tree = d[o - 4] & 15, o + 1
        o += (d[o] + 1) * 2
        node, half, have = tree, 0, 0
        while len(out) < n:
            word = struct.unpack_from("<I", d, o)[0]
            o += 4
            for i in range(31, -1, -1):
                b = word >> i & 1
                v = d[node]
                leaf = v & (0x40 if b else 0x80)
                node = (node & ~1) + (v & 0x3F) * 2 + 2 + b
                if leaf:
                    half |= d[node] << have
                    have += bits
                    node = tree
                    if have == 8:
                        out.append(half)
                        half = have = 0
    else:
        raise ValueError("unknown packing at %X" % (o - 4))
    return bytes(out[:n])


class Game:
    def __init__(self, path):
        d = self.d = open(path, "rb").read()
        if d[0xAC:0xAF] != b"A5N":
            raise SystemExit("%s is not a ROM of Donkey Kong Country for the Game Boy Advance" % path)
        at = d.index(bytes.fromhex("8000c0180068"), 0, 0x2000)       # in GetResource
        pool = (at + 2 & ~3) + d[at - 2] * 4
        self.dir, self.base = (v - BASE for v in struct.unpack_from("<2I", d, pool))
        name = struct.pack("<I", BASE + d.index(b"SPRITE GRID\0"))   # of room 140
        self.rooms = d.index(name) - 140 * ROOM_SIZE

    def entry(self, kind, n):
        sub = self.base + struct.unpack_from("<I", self.d, self.dir + 4 * kind)[0]
        return self.base + struct.unpack_from("<I", self.d, sub + 4 + 4 * n)[0]

    def layer(self, blocks, tiles, plan):
        """Colour numbers, palette * 16 + colour; 0 where it is clear"""
        raw = unpack(self.d, self.entry(BLOCKS, blocks))
        n = raw[0] | (raw[1] & 0x7F) << 8
        e = np.frombuffer(raw, "<u2", n * 9, 2).astype(int)
        if raw[1] & 0x80:                        # more tiles than a map entry can name
            a = np.frombuffer(raw, np.uint8, n * 9, 2 + n * 18).astype(int)
            pal, hflip, vflip = a >> 4, a >> 2 & 1, a >> 3 & 1
        else:
            pal, hflip, vflip, e = e >> 12, e >> 10 & 1, e >> 11 & 1, e & 0x3FF
        raw = np.frombuffer(unpack(self.d, self.entry(TILES, tiles)), np.uint8)
        px = np.stack([raw & 15, raw >> 4], 1).reshape(-1, 8, 8).astype(int)
        px = np.concatenate([px, np.zeros((1, 8, 8), int)])
        t = px[np.minimum(e, len(px) - 1)]
        t = np.where(hflip[:, None, None], t[:, :, ::-1], t)
        t = np.where(vflip[:, None, None], t[:, ::-1], t)
        t = np.where(t, t + pal[:, None, None] * 16, 0)
        pics = t.reshape(n, 3, 3, 8, 8).swapaxes(2, 3).reshape(n, 24, 24)
        raw = unpack(self.d, self.entry(MAPS, plan))
        w, h = struct.unpack_from("<2H", raw)
        grid = np.frombuffer(raw, "<u2", w * h, 4).reshape(h, w)
        return pics[np.minimum(grid, n - 1)].swapaxes(1, 2).reshape(h * 24, w * 24)

    def room(self, n, layers=None, box=(0, 0, 240, 160), back=None):
        """RGB of a part of a room. layers: only these; back: colour behind them"""
        o = self.rooms + n * ROOM_SIZE
        c = np.frombuffer(self.d, "<u2", 256, self.entry(PALETTES, struct.unpack_from("<H", self.d, o + 4)[0])).astype(int)
        colours = np.stack([(c >> s & 31) * 255 // 31 for s in (0, 5, 10)], 1).astype(np.uint8)
        x0, y0, x1, y1 = box
        out = np.empty((y1 - y0, x1 - x0, 3), np.uint8)
        out[:] = colours[0] if back is None else back
        found = []
        for i in range(4):
            l = o + 0x10 + 0x14 * i
            ids = struct.unpack_from("<3H", self.d, l)
            if ids[0] != 0xFFFF and (layers is None or i in layers):
                found.append((-(self.d[l + 7] & 3), -i, ids))
        for _, _, ids in sorted(found):
            p = self.layer(*ids)
            p = p[np.arange(y0, y1) % p.shape[0]][:, np.arange(x0, x1) % p.shape[1]]
            out = np.where(p[..., None] > 0, colours[p], out)
        return out


if __name__ == "__main__":
    from PIL import Image
    Image.fromarray(Game(sys.argv[1]).room(int(sys.argv[2]))).save(sys.argv[3])
