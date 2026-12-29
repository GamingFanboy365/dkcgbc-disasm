#!/usr/bin/env python3
"""Finish a GBA ROM: header check digit, and size rounded up to 4 bytes.

  python3 tools/header.py ROM [OTHER_GBA_ROM]

A real GBA only starts a cartridge whose header holds the boot logo. It is not
in this repository: give any GBA ROM of your own as the second argument to copy
its 156 bytes. Emulators do not need it.
"""
import sys

d = bytearray(open(sys.argv[1], "rb").read())
if len(sys.argv) > 2:
    d[4:0xA0] = open(sys.argv[2], "rb").read(0xA0)[4:]
d[0xBD] = -(sum(d[0xA0:0xBD]) + 0x19) & 0xFF
d += bytes(-len(d) % 4)
open(sys.argv[1], "wb").write(d)
