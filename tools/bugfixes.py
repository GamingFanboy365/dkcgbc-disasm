"""Optional fixes for five bugs of the original game (docs: docs/bugs.md).

The normal build reproduces the original ROM, bugs included. "make bugfix"
assembles the same sources with BUGFIX defined and writes dkc_bugfix.gbc.
tools/emit.py puts each fix next to the original code:

    IF DEF(BUGFIX)
        (fixed)
    ELSE
        (original)
    ENDC

Every fix takes exactly as many bytes as the code it replaces, so nothing else
in the ROM moves. The original lines are compared with what the generator
writes, so a fix can't end up at the wrong place unnoticed.
"""

# (bank, address): (what it fixes, original lines, fixed lines)
FIXES = {
    (0x08, 0x52AE): ("halve the launch speed properly",
                     ["rl e"], ["rr e"]),
    (0x08, 0x52D9): ("halve the launch speed properly",
                     ["rl e"], ["rr e"]),
    (0x08, 0x4AD0): ("speed up as much to the left as to the right",
                     ["sub $40"], ["sub $20"]),
    (0x08, 0x55CA): ("use the object's own number",
                     ["ld l, a"], ["ld l, [hl]"]),
    (0x08, 0x562D): ("use the object's own number",
                     ["ld l, a"], ["ld l, [hl]"]),
    (0x09, 0x7492): ("use the object's own number",
                     ["ld l, a"], ["ld l, [hl]"]),
    (0x09, 0x7501): ("use the object's own number",
                     ["ld l, a"], ["ld l, [hl]"]),
    (0xF2, 0x50DF): ("end like a banner with a border, which checks for a printer error",
                     ["ld a, BANK(FE_EnableInterrupts_Printer)", "ld hl, FE_EnableInterrupts_Printer"], ["jp .last_strip", "nop", "nop"]),
    (0xF0, 0x6BAE): ("put the start of the line back on the stack",
                     ["jr .next_char"], ["jr .next_line"]),
}

# extra labels the fixes jump to: (bank, address): label
LABELS = {
    (0xF2, 0x5174): ".last_strip",
    (0xF0, 0x6B69): ".next_line",
}
