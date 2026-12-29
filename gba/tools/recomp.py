#!/usr/bin/env python3
"""Translate the game's Game Boy code (SM83) into ARM code for the GBA.

  python3 gba/tools/recomp.py ROM OUTDIR [wide]

Uses the disassembly's own tracer (tools/run_trace.py), which knows every
instruction in the ROM, and writes one ARM source file per code bank.

Registers while translated code runs:

  r4  a          r7  bc     r10 sp, as a pointer into the GBA's memory
  r5  0 = Z set  r8  de     r11 the context (gba/src/ctx.inc)
  r6  carry      r9  hl     r0-r3, r12, lr  scratch

A Game Boy address is turned into the ARM code for it by a table per bank with
one word per address (0: not translated, src/interp.c runs it). Code that the
game copies to RAM is translated too, for the addresses it runs at (RAM_CODE);
before each use the bytes in RAM are checked, because different parts of the
game put different code in the same place. Return
addresses on the stack are the Game Boy's own, so the game's far calls, jump
tables and stack tricks work without knowing about any of this.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import hints  # noqa: E402
import ramcode  # noqa: E402
from names import NAMES  # noqa: E402
from run_trace import make  # noqa: E402
from tracer import Insn  # noqa: E402
from sm83 import CB, OPS  # noqa: E402

# offsets in the context; the same as in src/ctx.inc and src/gb.h
RD, WR, DTAB, ATT, IME, IF_, IE_, WX = 0x00, 0x40, 0x80, 0x90, 0x94, 0x98, 0x9C, 0xA0
HN, HH = 0xC8, 0xCC
P_RET, P_DISPATCH, P_RETI, P_HALT, P_IRQ, P_ROMB, P_WRSLOW = 0xD0, 0xD4, 0xD8, 0xDC, 0xE0, 0xE4, 0xE8
P_IOW, P_IOR = 0xEC, 0xF0
HIPAGE = 0x200              # $FE00-$FFFF
W0 = 0x1000                 # $C000-$CFFF lies this far below the context

PAIR = {"b": ("r7", 1), "c": ("r7", 0), "d": ("r8", 1), "e": ("r8", 0), "h": ("r9", 1), "l": ("r9", 0)}
R16 = {"bc": "r7", "de": "r8", "hl": "r9"}
Z, C, H = 1, 2, 4
CC = {"nz": (Z, "ne"), "z": (Z, "eq"), "nc": (C, "eq"), "c": (C, "ne")}
INV = {"eq": "ne", "ne": "eq"}
# I/O registers whose value is not just what was last written
LIVE_IO = {0x00, 0x01, 0x02, 0x04, 0x05, 0x0F, 0x26, 0x41, 0x44, 0x4D, 0x4F, 0x55, 0x56, 0x69, 0x6B, 0x70}


# Routines of the game that src/hooks.c does natively. The bytes they start
# with are checked, so another version of the game cannot get the wrong ones.
HOOKS = {
    (0, 0x0023): ("hook_copy_bytes", "1a2213"),
    (0, 0x002C): ("hook_fill_memory", "577a22"),
    (0, 0x0718): ("hook_write_scroll_edges", "f089e043f08be042"),
    (0, 0x2DAB): ("hook_load_bg_palettes", "3e800e68"),
    (0, 0x2DBA): ("hook_upload_bg_palettes", "2100c23e80"),
    (0, 0x2DDF): ("hook_load_obj_palettes", "3e80e06a0640"),
    (0, 0x2DED): ("hook_upload_obj_palettes", "2180c2"),
    (0, 0x2DF0): ("hook_load_obj_palettes_hblank", "3e80e06a0608"),
    (0x50, 0x4AB6): ("hook_fishing_copy_oam", "2100c8faa4c8cb3f"),
    (0x52, 0x413D): ("hook_copy_frame_tiles", "1a13221a1322"),
    (0xF5, 0x42B6): ("hook_cranky_copy_oam", "600100fe692a"),
}

# "cp n" instructions that wait for one screen line, and the lines (first, end)
# that will do. Cranky_WaitLineAndUpdateSound waits for line $82 and must be
# done by the end of the picture: the GBA has less time for that.
WAITS = {(0xFE, 0x4664): ("fe8220fa", 100, 144)}

# Code the game copies to RAM: ROM bank and address, length, RAM address, the
# banks that call it, more entry points (as in tools/hints.py)
RAM_CODE = [
    (0xF0, 0x40EB, 0x47, 0xC886, hints.FE_BANKS, ()),     # FE_FarCopy, FE_FarReadWord, FE_FarReadByte
    (0xF0, 0x4020, 0x1A, 0xC8CD, hints.FE_BANKS, ()),     # FE_HDMA
    (0xF0, 0x528B, 0x49, 0xC8E7, hints.FE_BANKS, ()),     # FE_FarCopySprites
    (0xF0, 0x52F8, 0x30, 0xC930, hints.FE_BANKS, ()),     # FE_UpdateSound, FE_PlaySong
    (0xF5, 0x449C, 0x45, 0xCCDC, (0xF5, 0xFE), ()),       # Cranky_FarCopySprites, over some of the menus' code
] + [x[:4] + ((0xF0, 0xF1, 0xF2) if x[0] == 0xF1 else x[4], x[5]) for x in hints.RAM_CODE]
# Operands in a block (by where it comes from) that the game changes while it is
# in RAM. Their instructions are left to src/interp.c.
RAM_PATCHED = {(0x51, 0x42F4): {0xCCDE, 0xCCDF, 0xCCE3, 0xCCE8, 0xCCE9}}   # Fishing_STATPatch, _SampleBank, _SamplePos
RAM_BANK = 0x100            # block n is bank RAM_BANK + n here

# The same for the 240x160 view of the levels (src/wide.c, "make WIDE=1").
# These return 0 to go on with the game's own routine, or the address to go to
# instead.
WIDE_HOOKS = {
    (0, 0x0718): ("wide_scroll_edges", "f089e043"),
    (0, 0x0780): ("wide_nothing", "f088cb47"),
    (0, 0x0BE4): ("wide_draw_map", "f0880fda"),
    (0, 0x0D9D): ("wide_set_cell", "2a5f3a57"),
    (0, 0x0EE2): ("wide_begin_sprites", "afe0a2e0"),
    (0, 0x0EEE): ("wide_clear_oam", "af2100c0"),
    (0, 0x0F52): ("wide_sprites_forward", "21a0c0f0"),
    (0, 0x0FBB): ("wide_sprites_backward", "2100c0f0"),
    (0, 0x1037): ("wide_draw_frame", "c5f0a5b7"),
    (0, 0x1598): ("wide_draw_rope", "2189ff2a"),
    (0, 0x3995): ("wide_next_object", "2100c809"),
    (0x0A, 0x58C8): ("wide_bananas", "cd35163e"),
    (0x08, 0x62CA): ("wide_mini_token", "26c5f0a2"),
}


# Where the pictures round the screens change (src/art.c, "make ART=..."). These
# also return 0.
ART_HOOKS = {
    (0, 0x1A58): ("art_map", "f33e83e040"),              # State_WorldMapInit
    (0, 0x23EA): ("art_title", "3e07ea0020"),            # State_TitleInit
    (0, 0x249E): ("art_level", "f33e87e040"),            # State_LoadLevel
    (0, 0x2B6B): ("art_screen", "cd5f2b2100"),           # State_LoadScreenPalettes
    (0, 0x2C48): ("art_shop", "fa0040f5af"),             # LoadScreen
    (0x50, 0x4000): ("art_fishing", "f3afe0ffe0"),       # Fishing_Start
    (0xF1, 0x4000): ("art_menu", "f30803c831"),          # FE_Enter
    (0xF1, 0x4E61): ("art_menu", "f3afe00fe0"),          # FE_FunkysFishing_Return
}


# Names of game routines that src/wide.c needs the addresses of (names.h)
NAMES_WANTED = """NextObject DespawnIfOutOfRange CollectedBanana_Fly MiniAnimalToken_Collected
ExtraLifeBalloon_FlyUp BonusCoin_FlyToHUD Sticker_FlyToHUD KongLetter_FlyUp KongLetter_Collected
AnimalToken_FlyToHUD AnimalToken_Count Obj_Move KingKRool_KreditsRoll DKBarrel_Open Obj_MoveForTime
SwapKongs_Partner HurtKong_RunAway Snowflakes AnimalBonus_CountTokens TileAnimator""".split()

# Bytes of the game to translate differently: where, what is there, what to use.
PATCHES = {
    # DrawSpriteFrame, for a sprite that is off the screen: it waits for the end of
    # the line to stop the copying of its tiles. Here that is over at once.
    (0, 0x1110): ("f041e60220fa", "f041e60020fa"),
    # LoadMapColumn_Vertical, for a column that runs on into the next bank of the
    # map: $E000 | $D0 makes the address $F000. That is $D000 again on the Game
    # Boy, but would cost every read a check here; make it $D000.
    (0, 0x0A5A): ("e6f0f6d0", "e60ff6d0"),
}

# The same, with the pictures of tools/art.py
ART_PATCHES = {
    # Shop_SpawnExtra: no blue A button in the corner of the three shops
    (0x0F, 0x422F): ("cdc018213942cd8b18c9", "c9c018213942cd8b18c9"),
}



def split(i):
    """(mnemonic, [operands]) of an instruction."""
    text = CB[i.raw[1]] if i.op == 0xCB else OPS[i.op][0]
    m, _, rest = text.partition(" ")
    return m, [x.strip() for x in rest.split(",")] if rest else []


def flag_effect(m, a):
    """(flags read, flags written) by an instruction."""
    if m in ("adc", "sbc"):
        return C, Z | C | H
    if m in ("sub", "and", "or", "xor", "cp") or (m == "add" and a[0] == "a"):
        return 0, Z | C | H
    if m in ("inc", "dec"):
        return (0, 0) if a[0] in ("bc", "de", "hl", "sp") else (0, Z | H)
    if m == "add":
        return 0, C | H
    if m in ("rl", "rr", "rla", "rra"):
        return C, Z | C | H
    if m in ("rlc", "rrc", "sla", "sra", "srl", "swap", "rlca", "rrca"):
        return 0, Z | C | H
    if m == "bit":
        return 0, Z | H
    if m == "scf":
        return 0, C
    if m == "ccf":
        return C, C
    if m == "daa":
        return C | H, Z | C
    if m == "push" and a[0] == "af":
        return Z | C, 0
    if m == "pop" and a[0] == "af":
        return 0, Z | C | H
    return 0, 0


class Recompiler:
    def __init__(self, rom, wide=False, art=False):
        rom = bytearray(rom)
        for (b, a), (old, new) in [*PATCHES.items(), *(ART_PATCHES.items() if art else ())]:
            o = b * 0x4000 + (a & 0x3FFF)
            if rom[o:o + len(old) // 2].hex() != old:
                raise SystemExit("the code to change is not at %02x:%04x in this ROM" % (b, a))
            rom[o:o + len(new) // 2] = bytes.fromhex(new)
        self.rom = rom = bytes(rom)
        self.t = make(rom)
        self.ins = dict(self.t.insns)
        self.banks = sorted({o >> 14 for o in self.ins})
        self.ram_labels = set()
        for k, block in enumerate(RAM_CODE):
            self.add_ram_code(RAM_BANK + k, *block)
        self.parsed = {o: split(i) for o, i in self.ins.items()}
        self.next = {o: o + i.length for o, i in self.ins.items()}
        self.hooks = {}
        for (b, a), (fn, start) in [*HOOKS.items(), *(WIDE_HOOKS.items() if wide else ()), *(ART_HOOKS.items() if art else ())]:
            o = b * 0x4000 + (a & 0x3FFF)
            if rom[o:o + len(start) // 2].hex() != start or o not in self.ins:
                raise SystemExit("%s: not at %02x:%04x in this ROM" % (fn, b, a))
            self.hooks[o] = fn
        self.waits = {}
        for (b, a), (start, first, end) in WAITS.items():
            o = b * 0x4000 + (a & 0x3FFF)
            if rom[o:o + len(start) // 2].hex() != start:
                raise SystemExit("no wait at %02x:%04x in this ROM" % (b, a))
            self.waits[o] = first, end
        self.find_leaders()
        self.liveness()

    def add_ram_code(self, k, bank, src, n, dst, callers, extra):
        patched = RAM_PATCHED.get((bank, src), set())
        src = bank * 0x4000 + (src & 0x3FFF)
        buf = self.rom[src:src + n]
        entries = {dst} | set(extra)
        for i in self.t.insns.values():
            if i.bank in callers and i.imm is not None and i.length == 3 and dst <= i.imm < dst + n \
                    and OPS[i.op][0].split(" ")[0] in ("ld", "call", "jp") and "[{" not in OPS[i.op][0]:
                entries.add(i.imm)
        ins, labels = ramcode.trace(buf, dst, entries)
        for a, (text, length, flow, imm, target) in ins.items():
            if not patched & set(range(a, a + length)):
                i = Insn()
                i.bank, i.addr, i.op, i.raw = k, a, buf[a - dst], buf[a - dst:a - dst + length]
                i.length, i.flow, i.imm, i.target, i.text = length, flow, imm, target, text
                self.ins[k << 14 | a & 0x3FFF] = i
        self.ram_labels |= {k << 14 | a & 0x3FFF for a in labels}

    # ---- control flow ----

    def local(self, bank, addr):
        """Offset of the code at addr as seen from bank, or None if only the running game knows it."""
        if addr < 0x4000:
            o = addr
        elif bank >= RAM_BANK:
            o = bank << 14 | addr & 0x3FFF
            if addr < 0xC000:
                return None
        elif addr < 0x8000 and bank:
            o = bank * 0x4000 + (addr & 0x3FFF)
        else:
            return None
        return o if o in self.ins else None

    def find_leaders(self):
        L = {o for o in set(self.t.labels) | self.ram_labels if o in self.ins} | set(self.hooks)
        self.polled = set()
        for o, i in self.ins.items():
            m, a = self.parsed[o]
            n = self.next[o]
            if m in ("jp", "jr", "call", "rst") and i.target is not None or m == "rst":
                dst = self.local(i.bank, i.target if i.target is not None else i.op & 0x38)
                if dst is not None:
                    L.add(dst)
                    if m in ("jp", "jr") and dst <= o:
                        self.polled.add(dst)
            if (m in ("call", "rst", "halt", "stop", "ei", "jp", "jr", "ret") or i.op == 0xD9) and n in self.ins:
                L.add(n)
        self.leaders = L

    def liveness(self):
        """Which of Z, C and H is still needed after each instruction."""
        order = sorted(self.ins, reverse=True)
        livein = dict.fromkeys(self.ins, 0)
        out = {}
        for o in order:
            i = self.ins[o]
            m, a = self.parsed[o]
            succ, base = [], 0
            fall = True
            if m in ("jp", "jr"):
                fall = len(a) == 2
                if i.target is None or self.local(i.bank, i.target) is None:
                    base = Z | C
                else:
                    succ.append(self.local(i.bank, i.target))
            elif m in ("ret", "reti"):
                fall, base = bool(a), Z | C
            elif m in ("call",):
                dst = self.local(i.bank, i.target)
                if dst is None:
                    base = Z | C
                else:
                    succ.append(dst)
            elif m in ("rst", "halt", "stop"):
                base = Z | C
            if fall:
                if self.next[o] in self.ins:
                    succ.append(self.next[o])
                else:
                    base = Z | C
            use, define = flag_effect(m, a)
            if m in ("jp", "jr", "call", "ret") and a and a[0] in CC and (m == "ret" or len(a) == 2):
                use |= CC[a[0]][0]
            out[o] = (succ, base, use, define)
        changed = True
        self.live = {}
        while changed:
            changed = False
            for o in order:
                succ, base, use, define = out[o]
                l = base
                for s in succ:
                    l |= livein[s]
                self.live[o] = l
                n = use | (l & ~define)
                if n != livein[o]:
                    livein[o] = n
                    changed = True

    # ---- code ----

    def name(self, o):
        b = o >> 14
        return "L_%02x_%04x" % (b, (o & 0x3FFF) + (0xC000 if b >= RAM_BANK else 0x4000 if b else 0))

    def e(self, *lines):
        self.out.extend("\t" + x for x in lines)

    def const(self, reg, v):
        parts = [v & (0xFF << s) for s in (0, 8) if v & (0xFF << s)] or [0]
        self.e("mov %s, #%d" % (reg, parts[0]))
        for p in parts[1:]:
            self.e("orr %s, %s, #%d" % (reg, reg, p))

    def get(self, r):
        """Register holding the value of an 8-bit register (loads it if needed)."""
        if r == "a":
            return "r4"
        p, hi = PAIR[r]
        self.e("mov r1, %s, lsr #8" % p if hi else "and r1, %s, #255" % p)
        return "r1"

    def operand(self, r):
        """The same as a second operand, without an extra instruction where possible."""
        if r in PAIR and PAIR[r][1]:
            return "%s, lsr #8" % PAIR[r][0]
        return self.get(r)

    def put(self, r, src):
        if r == "a":
            if src != "r4":
                self.e("mov r4, %s" % src)
            return
        p, hi = PAIR[r]
        self.known.pop(p, None)
        if hi:
            self.e("and %s, %s, #255" % (p, p), "orr %s, %s, %s, lsl #8" % (p, p, src))
        else:
            self.e("bic %s, %s, #255" % (p, p), "orr %s, %s, %s" % (p, p, src))

    def rd_abs(self, rd, ad):
        if 0xC000 <= ad < 0xD000 or 0xE000 <= ad < 0xF000:
            ad &= 0xFFF
            if ad:
                self.e("ldrb %s, [r11, #-%d]" % (rd, W0 - ad))
            else:
                self.e("sub r0, r11, #%d" % W0, "ldrb %s, [r0]" % rd)
        elif 0xD000 <= ad < 0xE000:
            self.e("ldr r0, [r11, #%d]" % WX, "ldrb %s, [r0, #%d]" % (rd, ad & 0xFFF))
        elif ad >= 0xFF80 or 0xFE00 <= ad < 0xFF00:
            self.e("ldrb %s, [r11, #%d]" % (rd, HIPAGE + ad - 0xFE00))
        elif ad >= 0xFF00:
            if ad & 0x7F in LIVE_IO:
                self.e("mov r0, #%d" % (ad & 0x7F), "mov lr, pc", "ldr pc, [r11, #%d]" % P_IOR)
                if rd != "r0":
                    self.e("mov %s, r0" % rd)
            else:
                self.e("ldrb %s, [r11, #%d]" % (rd, HIPAGE + ad - 0xFE00))
        else:
            self.const("r1", ad)
            self.rd_reg(rd, "r1")

    def rd_reg(self, rd, ra):
        self.e("mov r0, %s, lsr #12" % ra, "ldr r0, [r11, r0, lsl #2]", "ldrb %s, [r0, %s]" % (rd, ra))

    def wr_abs(self, rs, ad):
        if 0xC000 <= ad < 0xD000 or 0xE000 <= ad < 0xF000:
            ad &= 0xFFF
            if ad:
                self.e("strb %s, [r11, #-%d]" % (rs, W0 - ad))
            else:
                self.e("sub r0, r11, #%d" % W0, "strb %s, [r0]" % rs)
        elif 0xD000 <= ad < 0xE000:
            self.e("ldr r0, [r11, #%d]" % WX, "strb %s, [r0, #%d]" % (rs, ad & 0xFFF))
        elif ad >= 0xFF80 and ad != 0xFFFF:
            self.e("strb %s, [r11, #%d]" % (rs, HIPAGE + ad - 0xFE00))
        elif ad >= 0xFF00:
            if rs != "r1":
                self.e("mov r1, %s" % rs)
            self.e("mov r0, #%d" % (ad & 0xFF), "mov lr, pc", "ldr pc, [r11, #%d]" % P_IOW)
        elif 0x2000 <= ad < 0x3000:
            if rs != "r0":
                self.e("mov r0, %s" % rs)
            self.e("mov lr, pc", "ldr pc, [r11, #%d]" % P_ROMB)
        else:
            if rs != "r1":
                self.e("mov r1, %s" % rs)
            self.const("r0", ad)
            self.e("mov lr, pc", "ldr pc, [r11, #%d]" % P_WRSLOW)

    def wr_reg(self, rs, ra):
        if rs == "r0":
            self.e("mov r1, r0")
            rs = "r1"
        self.e("mov r0, %s, lsr #12" % ra, "add r0, r11, r0, lsl #2", "ldr r0, [r0, #%d]" % WR, "cmp r0, #0",
               "strneb %s, [r0, %s]" % (rs, ra))
        self.skip += 1
        self.e("bne .Lw%d_%x" % (self.skip, self.bank))
        self.e("mov r0, %s" % ra)
        if rs != "r1":
            self.e("mov r1, %s" % rs)
        self.e("mov lr, pc", "ldr pc, [r11, #%d]" % P_WRSLOW)
        self.out.append(".Lw%d_%x:" % (self.skip, self.bank))

    def rd(self, rd, pair):
        p = R16[pair]
        if p in self.known:
            self.rd_abs(rd, self.known[p])
        else:
            self.rd_reg(rd, p)

    def wr(self, rs, pair):
        p = R16[pair]
        if p in self.known:
            self.wr_abs(rs, self.known[p])
        else:
            self.wr_reg(rs, p)

    def bump(self, p, d):
        if d > 0:
            self.e("add %s, %s, #1" % (p, p), "bic %s, %s, #0x10000" % (p, p))
        else:
            self.e("subs %s, %s, #1" % (p, p), "addmi %s, %s, #0x10000" % (p, p))
        if p in self.known:
            self.known[p] = (self.known[p] + d) & 0xFFFF

    def push(self, r):
        """Push a pair. Where code in C-compiler style leaves sp odd, a byte at a time."""
        if self.odd:
            self.e("mov r1, %s, lsr #8" % r, "strb r1, [r10, #-1]!", "strb %s, [r10, #-1]!" % r)
        else:
            self.e("strh %s, [r10, #-2]!" % r)

    def goto(self, bank, addr, cond=""):
        dst = self.local(bank, addr)
        if dst is not None:
            self.e("b%s %s" % (cond, self.name(dst)))
            return
        if cond:
            self.skip += 1
            self.e("b%s .Lw%d_%x" % (INV[cond], self.skip, self.bank))
        self.const("r0", addr)
        self.e("ldr pc, [r11, #%d]" % P_DISPATCH)
        if cond:
            self.out.append(".Lw%d_%x:" % (self.skip, self.bank))

    def test(self, cc):
        f, cond = CC[cc]
        self.e("cmp %s, #0" % ("r5" if f == Z else "r6"))
        return cond

    def half(self, x, sub, carry):
        """Half carry and N for a later daa; x is the other operand."""
        self.e("and r2, r4, #15", "mov r3, %s" % x, "and r3, r3, #15")
        self.e("%s r2, r2, r3" % ("sub" if sub else "add"))
        if carry:
            self.e("%s r2, r2, r6" % ("sub" if sub else "add"))
        self.e("and r2, r2, #16", "str r2, [r11, #%d]" % HH, "mov r2, #%d" % sub, "str r2, [r11, #%d]" % HN)

    def alu(self, m, x, live):
        """a = a <m> x; x is a register, a shifted register or an immediate."""
        if m in ("add", "adc", "sub", "sbc", "cp"):
            sub = m in ("sub", "sbc", "cp")
            if live & H:
                self.half(x, int(sub), m in ("adc", "sbc"))
            if m == "cp":
                if live & (Z | C):
                    t = "r5" if live & Z else "r0"
                    self.e("sub %s, r4, %s" % (t, x))
                    if live & C:
                        self.e("mov r6, %s, lsr #31" % t)
                return
            self.e("%s r4, r4, %s" % ("sub" if sub else "add", x))
            if m in ("adc", "sbc"):
                self.e("%s r4, r4, r6" % ("sub" if sub else "add"))
            if live & C:
                self.e("mov r6, r4, lsr #31" if sub else "mov r6, r4, lsr #8")
            self.e("and r4, r4, #255")
        elif m == "xor" and x == "r4":
            self.e("mov r4, #0")
        elif not (m in ("or", "and") and x == "r4"):
            self.e("%s r4, r4, %s" % ({"and": "and", "or": "orr", "xor": "eor"}[m], x))
        if m in ("and", "or", "xor"):
            if live & C:
                self.e("mov r6, #0")
            if live & H:
                self.e("mov r2, #%d" % (16 if m == "and" else 0), "str r2, [r11, #%d]" % HH, "mov r2, #0",
                       "str r2, [r11, #%d]" % HN)
        if live & Z:
            self.e("mov r5, r4")

    def shift(self, m, v, live):
        """r0 = v shifted; sets the carry if it is needed."""
        c = live & C
        if m == "rlc":
            self.e("mov r0, %s, lsl #1" % v, "orr r0, r0, r0, lsr #8")
            if c:
                self.e("mov r6, r0, lsr #8")
            self.e("and r0, r0, #255")
        elif m == "rrc":
            self.e("and r2, %s, #1" % v, "mov r0, %s, lsr #1" % v, "orr r0, r0, r2, lsl #7")
            if c:
                self.e("mov r6, r2")
        elif m in ("rl", "sla"):
            self.e("mov r0, %s, lsl #1" % v)
            if m == "rl":
                self.e("orr r0, r0, r6")
            if c:
                self.e("mov r6, r0, lsr #8")
            self.e("and r0, r0, #255")
        elif m == "rr":
            self.e("orr r0, %s, r6, lsl #8" % v)
            if c:
                self.e("and r6, r0, #1")
            self.e("mov r0, r0, lsr #1")
        elif m in ("sra", "srl"):
            if m == "sra":
                self.e("and r2, %s, #128" % v)
            if c:
                self.e("and r6, %s, #1" % v)
            self.e("mov r0, %s, lsr #1" % v)
            if m == "sra":
                self.e("orr r0, r0, r2")
        elif m == "swap":
            self.e("mov r0, %s, lsr #4" % v, "orr r0, r0, %s, lsl #4" % v, "and r0, r0, #255")
            if c:
                self.e("mov r6, #0")

    def one(self, o):
        i = self.ins[o]
        m, a = self.parsed[o]
        live = self.live[o]
        n16 = i.imm if i.imm is not None else 0
        e = self.e
        if m == "nop":
            return
        if m == "ld" or m == "ldh":
            d, s = a
            if d == "[{n16}]" and s == "sp":
                self.const("r0", n16)
                e("mov r1, r10", "bl gb_store_sp")
            elif d == "sp" and s == "hl":
                e("mov r0, r9", "bl gb_sp_to_host", "mov r10, r0")
            elif d == "sp":
                self.const("r0", n16)
                e("bl gb_sp_to_host", "mov r10, r0")
            elif d in R16:
                self.const(R16[d], n16)
                self.known[R16[d]] = n16
            elif d[0] == "[":
                t = d[1:-1]
                val = None
                if s == "{n8}":
                    e("mov r1, #%d" % (n16 & 255))
                    val = "r1"
                else:
                    val = self.get(s)
                if t == "{n16}":
                    self.wr_abs(val, n16)
                elif t == "{a8}":
                    self.wr_abs(val, 0xFF00 + n16)
                elif t == "c":
                    if val != "r1":
                        e("mov r1, %s" % val)
                    e("and r0, r7, #255", "mov lr, pc", "ldr pc, [r11, #%d]" % P_IOW)
                else:
                    self.wr(val, "hl" if t in ("hli", "hld") else t)
                    if t in ("hli", "hld"):
                        self.bump("r9", 1 if t == "hli" else -1)
            elif s[0] == "[":
                t = s[1:-1]
                rd = "r4" if d == "a" else "r1"
                if t == "{n16}":
                    self.rd_abs(rd, n16)
                elif t == "{a8}":
                    self.rd_abs(rd, 0xFF00 + n16)
                elif t == "c":
                    e("and r0, r7, #255", "mov lr, pc", "ldr pc, [r11, #%d]" % P_IOR, "mov %s, r0" % rd)
                else:
                    self.rd(rd, "hl" if t in ("hli", "hld") else t)
                    if t in ("hli", "hld"):
                        self.bump("r9", 1 if t == "hli" else -1)
                if d != "a":
                    self.put(d, rd)
            elif s == "{n8}":
                v = n16 & 255
                if d == "a":
                    e("mov r4, #%d" % v)
                else:
                    p, hi = PAIR[d]
                    if p in self.known:
                        self.known[p] = self.known[p] & 0x00FF | v << 8 if hi else self.known[p] & 0xFF00 | v
                    e("and %s, %s, #255" % (p, p) if hi else "bic %s, %s, #255" % (p, p))
                    if v:
                        e("orr %s, %s, #%d" % (p, p, v << 8 if hi else v))
            elif d != s:
                self.put(d, self.get(s))
            return
        if m == "push":
            if a[0] == "af":
                e("mov r0, r6, lsl #4", "cmp r5, #0", "orreq r0, r0, #128", "strb r4, [r10, #-1]!",
                  "strb r0, [r10, #-1]!")
            else:
                self.push(R16[a[0]])
            return
        if m == "pop":
            if a[0] == "af":
                e("ldrb r0, [r10], #1", "ldrb r4, [r10], #1", "mvn r5, r0", "and r5, r5, #128", "mov r6, r0, lsr #4",
                  "and r6, r6, #1")
            else:
                if self.odd:
                    e("ldrb %s, [r10], #1" % R16[a[0]], "ldrb r0, [r10], #1",
                      "orr %s, %s, r0, lsl #8" % (R16[a[0]], R16[a[0]]))
                else:
                    e("ldrh %s, [r10], #2" % R16[a[0]])
                self.known.pop(R16[a[0]], None)
            return
        if m == "add" and a[0] == "hl":
            if a[1] == "sp":
                e("mov r0, r10", "bl gb_host_to_sp", "add r9, r9, r0")
            else:
                e("add r9, r9, %s" % R16[a[1]])
            if live & C:
                e("mov r6, r9, lsr #16")
            e("bic r9, r9, #0x10000")
            self.known.pop("r9", None)
            return
        if m in ("add", "adc", "sub", "sbc", "and", "xor", "or", "cp"):
            s = a[-1]
            if o in self.waits:                 # Z if a is one of the lines
                first, end = self.waits[o]
                e("sub r5, r4, #%d" % first, "cmp r5, #%d" % (end - first), "movlo r5, #0")
                return
            if s == "{n8}":
                x = "#%d" % (n16 & 255)
            elif s == "[hl]":
                self.rd("r1", "hl")
                x = "r1"
            else:
                x = self.operand(s)
            self.alu(m, x, live)
            return
        if m in ("inc", "dec"):
            r = a[0]
            d = 1 if m == "inc" else -1
            if r in R16:
                self.bump(R16[r], d)
                return
            if r == "sp":
                e("%s r10, r10, #1" % ("add" if d > 0 else "sub"))
                return
            if live & H:
                if r == "[hl]":
                    self.rd("r1", "hl")
                    v = "r1"
                else:
                    v = self.get(r)
                e("and r2, %s, #15" % v, "add r2, r2, #1" if d > 0 else "sub r2, r2, #1", "and r2, r2, #16",
                  "str r2, [r11, #%d]" % HH, "mov r2, #%d" % (d < 0), "str r2, [r11, #%d]" % HN)
            if r == "a":
                e("add r4, r4, #%d" % (d & 255), "and r4, r4, #255")
                if live & Z:
                    e("mov r5, r4")
            elif r == "[hl]":
                self.rd("r1", "hl")
                e("add r1, r1, #%d" % (d & 255), "and r1, r1, #255")
                if live & Z:
                    e("mov r5, r1")
                self.wr("r1", "hl")
            else:
                p, hi = PAIR[r]
                self.known.pop(p, None)
                if hi:
                    e("add %s, %s, #0x%x" % (p, p, (d & 255) << 8), "bic %s, %s, #0x10000" % (p, p))
                    if live & Z:
                        e("mov r5, %s, lsr #8" % p)
                else:
                    e("add r0, %s, #%d" % (p, d & 255), "and r0, r0, #255", "bic %s, %s, #255" % (p, p),
                      "orr %s, %s, r0" % (p, p))
                    if live & Z:
                        e("mov r5, r0")
            return
        if m in ("rlca", "rrca", "rla", "rra"):
            self.shift(m[:-1], "r4", live)
            e("mov r4, r0")
            if live & Z:
                e("mov r5, #1")
            return
        if m in ("rlc", "rrc", "rl", "rr", "sla", "sra", "srl", "swap"):
            r = a[0]
            if r == "[hl]":
                self.rd("r1", "hl")
                self.shift(m, "r1", live)
                e("mov r1, r0")
                if live & Z:
                    e("mov r5, r1")
                self.wr("r1", "hl")
            else:
                self.shift(m, self.get(r), live)
                if live & Z:
                    e("mov r5, r0")
                self.put(r, "r0")
            return
        if m in ("bit", "res", "set"):
            b, r = int(a[0]), a[1]
            if r == "[hl]":
                self.rd("r1", "hl")
                if m == "bit":
                    e("and r5, r1, #%d" % (1 << b))
                else:
                    e("%s r1, r1, #%d" % ("bic" if m == "res" else "orr", 1 << b))
                    self.wr("r1", "hl")
                return
            p, hi = PAIR.get(r, ("r4", 0))
            mask = 1 << (b + 8 * hi)
            if m == "bit":
                if live & Z:
                    e("and r5, %s, #%d" % (p, mask))
            else:
                self.known.pop(p, None)
                e("%s %s, %s, #%d" % ("bic" if m == "res" else "orr", p, p, mask))
            return
        if m == "cpl":
            e("eor r4, r4, #255")
        elif m == "scf":
            e("mov r6, #1")
        elif m == "ccf":
            e("eor r6, r6, #1")
        elif m == "daa":
            e("mov r0, r4", "mov r1, r6", "bl gb_daa", "and r4, r0, #255", "mov r6, r0, lsr #8")
            if live & Z:
                e("mov r5, r4")
        elif m == "di":
            e("mov r0, #0", "str r0, [r11, #%d]" % IME)
        elif m == "ei":
            e("mov r0, #1", "str r0, [r11, #%d]" % IME, "str r0, [r11, #%d]" % ATT)
        elif m == "stop":
            e("bl gb_stop")
        elif m == "halt":
            self.const("r0", (i.addr + 1) & 0xFFFF)
            e("ldr pc, [r11, #%d]" % P_HALT)
        elif m == "reti":
            e("ldr pc, [r11, #%d]" % P_RETI)
        elif m == "ret":
            if a:
                e("%s" % ("cmp r5, #0" if CC[a[0]][0] == Z else "cmp r6, #0"),
                  "ldr%s pc, [r11, #%d]" % (CC[a[0]][1], P_RET))
            else:
                e("ldr pc, [r11, #%d]" % P_RET)
        elif m in ("jp", "jr"):
            if i.target is None:
                e("mov r0, r9", "ldr pc, [r11, #%d]" % P_DISPATCH)
            elif len(a) == 2:
                self.goto(i.bank, i.target, self.test(a[0]))
            else:
                self.goto(i.bank, i.target)
        elif m in ("call", "rst"):
            skip = None
            if len(a) == 2:
                cond = self.test(a[0])
                self.skip += 1
                skip = ".Lw%d_%x" % (self.skip, self.bank)
                e("b%s %s" % (INV[cond], skip))
            ret = (i.addr + (1 if m == "rst" else 3)) & 0xFFFF
            self.const("r0", ret)
            self.push("r0")
            self.goto(i.bank, i.op & 0x38 if m == "rst" else i.target)
            if skip:
                self.out.append(skip + ":")
        else:
            raise SystemExit("cannot translate %r %r at %02x:%04x" % (m, a, i.bank, i.addr))

    def waits_on_io(self, o):
        """Is o the top of a short loop, entered only from above, that leaves hl alone and hl = a hardware register?"""
        if self.known.get("r9", 0) < 0xFF00:
            return False
        p, end = o, None
        for _ in range(6):
            if p not in self.ins:
                return False
            m, a = self.parsed[p]
            i = self.ins[p]
            if m in ("jr", "jp") and i.target is not None and self.local(i.bank, i.target) == o:
                end = p
                break
            if m not in ("bit", "and", "cp") and not (m == "ld" and a == ["a", "[hl]"]):
                return False
            p = self.next[p]
        if end is None:
            return False
        return not any(self.ins[q].target is not None and self.local(self.ins[q].bank, self.ins[q].target) == o and q != end
                       for q in self.ins if q >> 14 == o >> 14)

    def bank_source(self, bank):
        self.bank, self.skip, self.out = bank, 0, []
        self.odd = bank == 0 or bank >= 0xF0
        out = self.out
        out += ['@ Bank $%02x, translated by gba/tools/recomp.py' % bank, "\t.text", "\t.arm", "\t.align 2", ""]
        offs = sorted(o for o in self.ins if o >> 14 == bank)
        polls = []
        self.known = {}
        for k, o in enumerate(offs):
            i = self.ins[o]
            if o in self.leaders:
                self.known = {"r9": self.known["r9"]} if o in self.polled and self.waits_on_io(o) else {}
                out += ["\t.global " + self.name(o), self.name(o) + ":"]
                if o in self.polled:
                    self.e("ldr r0, [r11, #%d]" % ATT, "cmp r0, #0", "bne P%s" % self.name(o)[1:])
                    polls.append(o)
            if o in self.hooks:
                self.e("add r0, r11, #0xa4", "stmia r0, {r4-r10}", "ldr r12, =%s" % self.hooks[o], "mov lr, pc", "bx r12",
                       "add r1, r11, #0xa4", "ldmia r1, {r4-r10}")
                if self.hooks[o].startswith(("wide_", "art_")):
                    self.e("cmp r0, #0", "ldrne pc, [r11, #%d]" % P_DISPATCH, "b 1f", ".ltorg")
                    out.append("1:")
                else:
                    self.e("ldr pc, [r11, #%d]" % P_RET, ".ltorg")
            self.one(o)
            m, a = self.parsed[o]
            if m == "call" or m == "rst":
                self.known = {}
            n = self.next[o]
            ends = m in ("ret", "reti", "halt", "rst") and not a or m in ("jp", "jr", "ret", "call") and len(a) < 2 \
                and not (m == "ret" and a)
            if m == "rst":
                ends = True
            if not ends and n not in self.ins:
                self.goto(bank, i.addr + i.length)
            elif not ends and (k + 1 >= len(offs) or offs[k + 1] != n):
                self.e("b " + self.name(n))
        for o in polls:
            out.append("P%s:" % self.name(o)[1:])
            self.const("r0", self.ins[o].addr)
            self.e("ldr pc, [r11, #%d]" % P_IRQ)
        if bank >= RAM_BANK:
            return "\n".join(out) + "\n"
        out += ["", "\t.section .rodata", "\t.align 2", "\t.global dtab_%02x" % bank, "dtab_%02x:" % bank]
        last = -1
        for o in offs:
            if o in self.leaders:
                p = o & 0x3FFF
                if p - last > 1:
                    out.append("\t.space %d" % (4 * (p - last - 1)))
                out.append("\t.word " + self.name(o))
                last = p
        out.append("\t.space %d" % (4 * (0x3FFF - last)))
        return "\n".join(out) + "\n"

    def ram_guard(self, o):
        """One or two words of a RAM block that show that it is there: (address, value)."""
        bank, src, n, dst, _, _ = RAM_CODE[(o >> 14) - RAM_BANK]
        patched = RAM_PATCHED.get((bank, src), set())
        src = bank * 0x4000 + (src & 0x3FFF)
        a = (o & 0x3FFF) + 0xC000
        words = [w for w in range((dst + 3) & ~3, dst + n - 3, 4) if not patched & set(range(w, w + 4))]
        words = sorted(sorted(words, key=lambda w: abs(w - a))[:2])
        return [(w, int.from_bytes(self.rom[src + w - dst:src + w - dst + 4], "little")) for w in words]

    def ram_source(self):
        """The code in RAM: every block, the checks before it, and a table for $C000-$FFFF."""
        self.out = []
        text, at = "", {}
        for k in range(len(RAM_CODE)):
            text += self.bank_source(RAM_BANK + k)
        for o in sorted(self.leaders):
            if o >> 14 >= RAM_BANK:
                at.setdefault((o & 0x3FFF) + 0xC000, []).append(o)
        self.out = out = ["\t.text"]
        for a, offs in sorted(at.items()):
            out.append("R_%04x:" % a)
            guards = [tuple(self.ram_guard(o)) for o in offs]
            for k, (o, g) in enumerate(zip(offs, guards)):
                if any(dict(g).items() <= dict(h).items() for h in guards[:k]):
                    raise SystemExit("cannot tell the code at %04x apart" % a)
                for j, (w, v) in enumerate(g):
                    eq = "eq" if j else ""
                    self.e("ldr%s r1, [r11, #-%d]" % (eq, W0 - (w & 0xFFF)), "ldr%s r2, =0x%08x" % (eq, v),
                           "cmp%s r1, r2" % eq)
                self.e("beq " + self.name(o))
            self.e("ldr pc, =gb_untranslated", ".ltorg")
        out += ["", "\t.section .rodata", "\t.align 2", "\t.global dtab_ram", "dtab_ram:"]
        last = 0xBFFF
        for a in sorted(at):
            if a - last > 1:
                out.append("\t.space %d" % (4 * (a - last - 1)))
            out.append("\t.word R_%04x" % a)
            last = a
        out.append("\t.space %d" % (4 * (0xFFFF - last)))
        return text + "\n".join(out) + "\n"

    def table_source(self):
        out = ["@ One entry per ROM bank, written by gba/tools/recomp.py", "\t.section .rodata", "\t.align 2",
               "\t.global gb_dtabs", "gb_dtabs:"]
        for b in range(len(self.rom) >> 14):
            out.append("\t.word %s" % ("dtab_%02x" % b if b in self.banks else "dtab_none"))
        out += ["dtab_none:", "\t.space 0x10000"]
        return "\n".join(out) + "\n"


def main():
    rom, dst = open(sys.argv[1], "rb").read(), sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    r = Recompiler(rom, "wide" in sys.argv[3:], "art" in sys.argv[3:])
    total = 0
    for b in r.banks:
        s = r.bank_source(b)
        total += len(r.out)
        open(os.path.join(dst, "bank_%02x.s" % b), "w").write(s)
    open(os.path.join(dst, "ram.s"), "w").write(r.ram_source())
    where = {n: a for a, n in {**NAMES, **hints.NAMES}.items()}
    open(os.path.join(dst, "names.h"), "w").write("/* bank and address of game routines, written by gba/tools/recomp.py */\n" + "".join(
        "#define GB_%s 0x%02x%04x\n" % (n, *where[n]) for n in NAMES_WANTED))
    open(os.path.join(dst, "tables.s"), "w").write(r.table_source())
    print("%d instructions in %d banks, about %d ARM instructions, %d entry points" % (
        len(r.ins), len(r.banks), total, len(r.leaders)))


if __name__ == "__main__":
    main()
