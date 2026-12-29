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

/* WriteScrollEdges: the scroll registers, and the column and the row of the map
 * at the edge of the picture, every frame of a level */
IWRAM void hook_write_scroll_edges(void)
{
    const u8 *w = wram0;
    u32 row = w[0x458] | w[0x459] << 8;
    IO(0x43) = IO(0x89);
    IO(0x42) = IO(0x8b);
    video_scroll();
    video_cells(w[0x45a], 32, w + 0x380, 32);
    video_cells(row & 0x7ff, 1, w + 0x3c0, 32);
    gb_io_write(0x4f, 1);
    ctx.a = w[0x3ff];
    ctx.hl = 0xc401;
    ctx.de = (row & 0xff00) | ((row + 32) & 255);
    ctx.bc &= 255;
    ctx.cy = ctx.z = 0;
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

IWRAM static void copy_oam(u32 s)            /* sprites from s to $FE00, a byte at a time in the originals */
{
    const u8 *p = ctx.rd[s >> 12] + s;
    video_oam(p);
    ctx.hl = s + 160;
    ctx.bc = 0xfea0;
    ctx.a = p[159];
}

IWRAM void hook_cranky_copy_oam(void) { copy_oam(ctx.bc & 0xff00); }
IWRAM void hook_fishing_copy_oam(void) { copy_oam(0xc800 + (wram0[0x8a4] << 6)); }    /* wFishing_TileBufferHalf: 0 or 4 */

IWRAM void hook_copy_frame_tiles(void)       /* Fishing_CopyFrameTiles: b pairs of tiles from de to hl */
{
    u32 c = ctx.bc & 255, n = ctx.bc >> 8;
    ctx.bc = (n ? n : 256) * 32;
    hook_copy_bytes();
    ctx.bc = c;
}
