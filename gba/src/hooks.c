/* Small routines of the game that run natively (HOOKS in tools/recomp.py).
 * Each leaves the registers as the original does; the Z flag is always set. */
#include "gb.h"

IWRAM void hook_copy_bytes(void)             /* CopyBytes: bc bytes from de to hl */
{
    u32 s = ctx.de, d = ctx.hl, n = ctx.bc ? ctx.bc : 0x10000, v = 0;
    while (n) {
        u32 k = 0x1000 - (s & 0xfff), j = 0x1000 - (d & 0xfff);
        const u8 *p = ctx.rd[s >> 12] + s;
        u8 *q = ctx.wr[d >> 12];
        if (k > j)
            k = j;
        if (k > n)
            k = n;
        n -= k; 
        s = (s + k) & 0xffff;
        if (q) {
            q += d;
            d = (d + k) & 0xffff;
            do
                *q++ = v = *p++;
            while (--k);
        } else {
            do {
                gb_write_slow(d, v = *p++);
                d = (d + 1) & 0xffff;
            } while (--k);
        }
    }
    ctx.de = s; ctx.hl = d; ctx.bc = 0; ctx.a = ctx.z = 0;
}

IWRAM void hook_fill_memory(void)            /* FillMemory: bc bytes of a at hl */
{
    u32 d = ctx.hl, n = ctx.bc ? ctx.bc : 0x10000, v = ctx.a;
    ctx.de = (ctx.de & 255) | v << 8;
    while (n) {
        u8 *q = ctx.wr[d >> 12];
        u32 k = 0x1000 - (d & 0xfff);
        if (k > n)
            k = n;
        n -= k;
        if (q) {
            q += d;
            d = (d + k) & 0xffff;
            do
                *q++ = v;
            while (--k);
        } else {
            do {
                gb_write_slow(d, v);
                d = (d + 1) & 0xffff;
            } while (--k);
        }
    }
    ctx.hl = d; ctx.bc = 0; ctx.a = ctx.z = 0;
}

IWRAM static void palettes(u32 obj)
{
    const u8 *p = ctx.rd[ctx.hl >> 12] + ctx.hl;
    for (u32 i = 0; i < 64; i++)
        video_pal(obj, i, p[i]);
    gb_io_write(obj ? 0x6a : 0x68, 0x80);
    ctx.a = p[63]; ctx.z = 0;
    ctx.bc = obj ? 0x6b : 0x69;
    ctx.hl += 64;
}

/* The originals of some of these wait for the end of a line before each
 * palette. The GBA can be given colours at any time. */
IWRAM void hook_load_bg_palettes(void) { palettes(0); }
IWRAM void hook_load_obj_palettes(void) { palettes(1); }
IWRAM void hook_load_obj_palettes_hblank(void) { palettes(1); }
IWRAM void hook_upload_bg_palettes(void) { ctx.hl = 0xc200; palettes(0); }
IWRAM void hook_upload_obj_palettes(void) { ctx.hl = 0xc280; palettes(1); }

/* The front end copies its routines for reading other banks to RAM, where they
 * would be interpreted a byte at a time. These two move all of its pictures.
 * Both keep the ROM bank the front end is in at $FF81. */
IWRAM static u32 far_copy_sprites(void)      /* FE_FarCopySprites: [$FF83] sprite tiles from [$FF82]:bc to de */
{
    u32 s = ctx.bc, d = ctx.de, n = IO(0x83) ? IO(0x83) : 0x100, home = IO(0x81);
    gb_set_rom_bank(IO(0x82));
    do {
        const u8 *p = ctx.rd[s >> 12] + s;
        u8 *q = ctx.wr[d >> 12] + d;
        for (int i = 0; i < 16; i++)
            q[i] = p[i];
        s = (s + 16) & 0xffff;
        d = (d + 16) & 0xffff;
    } while (--n);
    gb_set_rom_bank(home);
    ctx.a = home;
    ctx.bc &= 0xff00; ctx.de = d; ctx.hl = s;
    return 1;
}

IWRAM static u32 far_copy(void)              /* FE_FarCopy: de bytes from [$C800]:hl to bc */
{
    u32 d = ctx.bc, home = IO(0x81);
    ctx.bc = ctx.de; ctx.de = ctx.hl; ctx.hl = d;
    gb_set_rom_bank(wram0[0x800]);
    hook_copy_bytes();
    gb_set_rom_bank(home);
    d = ctx.hl; ctx.hl = ctx.de; ctx.de = ctx.bc; ctx.bc = d;
    ctx.a = home;
    return 1;
}

/* Is the routine at this address in RAM one of them? Then do it. */
IWRAM u32 hook_ram(u32 pc)
{
    const u8 *p = wram0 + (pc & 0xfff);
    if (pc == 0xc8e7 && p[0] == 0xf0 && p[1] == 0x81 && p[3] == 0xf0 && p[4] == 0x82 && !(ctx.de & 15) && ctx.wr[ctx.de >> 12])
        return far_copy_sprites();
    if (pc == 0xc886 && p[0] == 0xf0 && p[1] == 0x81 && p[3] == 0xfa && p[5] == 0xc8)
        return far_copy();
    return 0;
}
