/* The Game Boy Color's picture on the GBA's own hardware.
 *
 * A tile is stored as the game writes it and also converted for the GBA, both
 * as a background tile and, for the first 256 of each bank, as a sprite tile.
 * Each Game Boy map cell is drawn by three layers, because colour 0 is behind
 * the sprites whatever the rest of the cell does:
 *
 *   BG1  cells with the priority bit  in front of all sprites
 *   BG2  every cell, colours 1-3      behind sprites, in front of the ones
 *                                     that ask to be behind the background
 *   BG3  every cell's colour 0, solid (palette entry 4)
 *
 * BG0 is left for what goes round the picture.
 */
#include "gb.h"

/* Maps: for BG1 and for BG2, the two Game Boy maps with the tile numbers of
 * either LCDC bit 4 setting (some screens change it on the way down); for BG3
 * the two maps. */
#define SB(n) (0x6800 / 2 + (n) * 0x400)
#define SOLID 768
#define BLANK 769

u8 vram[2][0x2000] EWRAM_BSS;
static u32 spread[256];
static u32 oambuf[80];
u8 video_cpal[2][64];                    /* the colours as the game wrote them */
static u8 oam_dirty, oam_changed, tall;

void video_init(void)
{
    for (int i = 0; i < 256; i++) {
        u32 v = 0;
        for (int b = 0; b < 8; b++)
            if (i & (0x80 >> b))
                v |= 1u << (4 * b);
        spread[i] = v;
    }
    for (int i = 0; i < 8; i++)
        VRAM[SOLID * 8 + i] = 0x44444444;
    for (int i = 0; i < 0x400; i++) {
        for (int m = 0; m < 2; m++) {
            VRAM16[SB(m) + i] = VRAM16[SB(2 + m) + i] = BLANK;
            VRAM16[SB(4 + m) + i] = 256;
            VRAM16[SB(6 + m) + i] = 0;
            VRAM16[SB(8 + m) + i] = SOLID;
        }
    }
    for (int i = 0; i < 80; i += 2) {
        oambuf[i] = 0x200;
        oambuf[i + 1] = 0;
    }
    for (int i = 0; i < 128; i++)
        OAM[i * 2] = 0x200;
    R16(0x40) = X0 << 8 | (X0 + 160);        /* window 0: the Game Boy's picture */
    R16(0x44) = Y0 << 8 | (Y0 + 144);
    R16(0x4a) = 0;                           /* outside it: nothing yet */
    R16(0x48) = 0;
    video_lcdc();
    video_scroll();
}

IWRAM void video_cell(u32 i)                 /* i: 0-7ff, offset from $9800 */
{
    u32 at = vram[1][0x1800 + i], n = vram[0][0x1800 + i];
    u32 x = (at & 8 ? 384 : 0) | (at & 0x60) << 5 | (at & 7) << 12;
    u32 t = (n < 128 ? n + 256 : n) + x, u = n + x;
    vu16 *p = &VRAM16[SB(0) + i];
    p[0] = at & 0x80 ? t : BLANK;
    p[0x800] = at & 0x80 ? u : BLANK;
    p[0x1000] = t;
    p[0x1800] = u;
    p[0x2000] = SOLID | (at & 7) << 12;
}

IWRAM void video_vram_byte(u32 ad, u32 v)
{
    u32 b = ctx.vbk, o = ad & 0x1fff;
    if (vram[b][o] == v)
        return;
    vram[b][o] = v;
    if (o < 0x1800) {
        u32 w = spread[vram[b][o & ~1]] | spread[vram[b][o | 1]] << 1;
        VRAM[(o >> 1) + b * 384 * 8] = w;
        if (o < 0x1000)
            VRAM[0x4000 + (o >> 1) + b * 256 * 8] = w;
    } else {
        video_cell(o - 0x1800);
    }
}

/* n words; save memory can only be read by the byte */
IWRAM static void fetch(u32 *d, const u8 *src, u32 n)
{
    if ((u32)src < 0x0e000000)
        for (const u32 *s = (const u32 *)src; n; n--)
            *d++ = *s++;
    else
        for (; n; n--, src += 4)
            *d++ = src[0] | src[1] << 8 | src[2] << 16 | src[3] << 24;
}

/* n bytes (a multiple of 16) to video memory, as the Game Boy's HDMA does */
IWRAM void video_copy(u32 dst, const u8 *src, u32 n)
{
    u32 b = ctx.vbk;
    while (n) {
        u32 o = dst & 0x1ff0;
        u8 *q = &vram[b][o];
        if (o < 0x1800) {
            const u32 *p = (const u32 *)src;
            u32 *k = (u32 *)q, tile[4];
            if ((u32)src >= 0x0e000000) {
                fetch(tile, src, 4);
                p = tile;
            }
            /* sprites are sent again every frame, and mostly the same ones */
            if (p[0] != k[0] || p[1] != k[1] || p[2] != k[2] || p[3] != k[3]) {
                vu32 *t = &VRAM[(o >> 1) + b * 384 * 8];
                vu32 *s = o < 0x1000 ? &VRAM[0x4000 + (o >> 1) + b * 256 * 8] : t;
                for (int i = 0; i < 4; i++) {
                    u32 v = *p++, w;
                    *k++ = v;
                    w = spread[v & 255] | spread[v >> 8 & 255] << 1;
                    *t++ = w;
                    *s++ = w;
                    w = spread[v >> 16 & 255] | spread[v >> 24] << 1;
                    *t++ = w;
                    *s++ = w;
                }
            }
            src += 16;
        } else {
            for (int i = 0; i < 16; i++) {
                u32 v = *src++;
                if (q[i] != v) {
                    q[i] = v;
                    video_cell(o - 0x1800 + i);
                }
            }
        }
        dst += 16;
        n -= 16;
    }
}

/* n map cells from pairs of tile and attribute; at: offset from $9800, step: 1 or 32 */
IWRAM void video_cells(u32 at, u32 step, const u8 *p, u32 n)
{
    for (; n; n--, at += step, p += 2) {
        u8 *t = &vram[0][0x1800 + at], *a = &vram[1][0x1800 + at];
        if (*t != p[0] || *a != p[1]) {
            *t = p[0];
            *a = p[1];
            video_cell(at);
        }
    }
}

static inline void convert_sprite(u32 i, u32 s, u32 big)
{
    u32 *d = oambuf + i * 2;
    u32 y = s & 255, x = s >> 8 & 255, n = s >> 16 & 255, at = s >> 24;
    if (y == 0 || y >= 160 || x == 0 || x >= 168) {
        d[0] = 0x200;
        return;
    }
    if (big)
        n &= 0xfe;
    d[0] = ((y - 16 + Y0) & 255) | (big ? 0x8000 : 0) | (x - 8 + X0) << 16 | (at & 0x60) << 23;
    d[1] = n | (at & 8) << 5 | (at & 0x80 ? 2 << 10 : 1 << 10) | (at & 7) << 12;
}

IWRAM static void convert_oam(const u32 *s)
{
    u32 big = IO(0x40) & 4;
    tall = big;
    for (int i = 0; i < 40; i++)
        convert_sprite(i, s[i], big);
}

/* All 80 words fit into the time between two lines this way. */
IWRAM static void put_oam(void)
{
    register u32 *d asm("r0") = oambuf;
    register vu32 *p asm("r1") = OAM;
    asm volatile(".rept 10\n\tldmia r0!, {r2-r9}\n\tstmia r1!, {r2-r9}\n\t.endr"
                 : "+r"(d), "+r"(p) : : "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "memory");
    oam_dirty = 0;
}

/* In the middle of the picture, for more sprites: between two lines, because
 * sprite memory cannot be written while a line is drawn. */
IWRAM static void put_oam_hblank(void)
{
    u32 ime = R16(0x208);
    R16(0x208) = 0;                          /* an interrupt here would leave too little time */
    while (R16(4) & 2)
        ;
    while (!(R16(4) & 2))
        ;
    put_oam();
    R16(0x208) = ime;
}

#ifdef WIDE
/* Sprites 40-127 are only used in the wide picture. When it ends they are taken
 * away between two frames, as sprite memory cannot be written at any time. */
static u8 high;

IWRAM static void clear_high(void)
{
    vu32 *p = &OAM[40 * 2];
    if (high && !(wide.on && wide.sprites)) {
        for (int i = 88; i; i--, p += 2)
            *p = 0x200;
        high = 0;
    }
}
#endif

IWRAM void video_oam(const u8 *src)          /* src is at the start of a page */
{
    u32 v;
#ifdef WIDE
    if (wide.on && wide.sprites) {
        for (int i = 0; i < 256; i += 2) {
            OAM[i] = wide.oam[i];
            OAM[i + 1] = wide.oam[i + 1];
        }
        high = 1;
        return;
    }
#endif
    fetch((u32 *)ctx.hi, src, 40);
    convert_oam((u32 *)ctx.hi);
    /* Below the picture it waits for the end of the screen, a few lines on. In
     * the middle of the picture it is on purpose, for more sprites; and when the
     * game is late, their tiles are already the new ones. */
    v = R16(6);
    if (v >= Y0 + 144 && v < 160)
        oam_dirty = 1;
    else if (v >= 160 && v < 227)
        put_oam();
    else
        put_oam_hblank();
}

/* Sprite memory written without DMA, as the Hi-Score screen and the minigames
 * do. That is shown from the next frame on. */
IWRAM void video_oam_byte(u32 i, u32 v)
{
    ctx.hi[i] = v;
    oam_changed = 1;
}

IWRAM void video_vblank(void)
{
    if (oam_changed) {
        oam_changed = 0;
        convert_oam((u32 *)ctx.hi);
        oam_dirty = 1;
    }
    if (oam_dirty)
        put_oam();
#ifdef WIDE
    clear_high();
#endif
#ifdef ART
    art_vblank();
#endif
#ifdef WIDE
    if (wide.on && IO(0x84) != 0x40)         /* hGameState: no longer State_Level */
        wide_switch(0);
#endif
}

#ifdef WIDE
void wide_switch(u32 on)
{
    wide.on = on;
    wide.sprites = 0;
    R16(0x40) = on ? wide.margin << 8 | (240 - wide.margin) : X0 << 8 | (X0 + 160);
    R16(0x44) = on ? 160 : Y0 << 8 | (Y0 + 144);
    pic_end = on ? 160 : Y0 + 144;           /* where VBlank begins */
    video_lcdc();
    lyc_changed();
    if (!on)                                 /* cells that wide.c left blank */
        for (int i = 0; i < 0x400; i++)
            video_cell(i);
}

IWRAM void video_blank_cell(u32 i)
{
    vu16 *p = &VRAM16[SB(0) + i];
    p[0] = p[0x800] = p[0x1000] = p[0x1800] = p[0x2000] = BLANK;
}

IWRAM void video_sprite_tiles(u32 n, const u8 *src, u32 count)
{
    vu32 *t = &VRAM[0x4000 + n * 8];
    for (count *= 8; count; count--, src += 2)
        *t++ = spread[src[0]] | spread[src[1]] << 1;
}
#endif

IWRAM void video_pal(u32 obj, u32 idx, u32 v)
{
    u8 *p = video_cpal[obj];
    u32 c = (idx >> 1) & 3, e;
    p[idx] = v;
    e = (idx >> 3) * 16 + (c ? c : 4) + obj * 256;
    PAL[e] = (p[idx & ~1] | p[idx | 1] << 8) & 0x7fff;
}

IWRAM void video_scroll(void)
{
    u32 v = ((IO(0x43) - X0) & 0xff) | ((IO(0x42) - Y0) & 0xff) << 16;
#ifdef WIDE
    if (wide.on)
        v = (wide.x & 0xff) | (wide.y & 0xff) << 16;
#endif
    R32(0x14) = v;
    R32(0x18) = v;
    R32(0x1c) = v;
}

IWRAM void video_lcdc(void)
{
    static u8 old;
    u32 c = IO(0x40), m = c >> 3 & 1, diff = c ^ old, k = m + (c >> 3 & 2);
    old = c;
    R16(0x0a) = (13 + k) << 8 | (c & 1 ? 0 : 2);
    R16(0x0c) = (17 + k) << 8 | (c & 1 ? 1 : 2);
    R16(0x0e) = (21 + m) << 8 | 3;
    R16(0x48) = c & 0x80 ? 0x0e | (c & 2) << 3 : 0;
    if ((diff & 4) && !(c & 4) != !tall) {
        u32 v = R16(6);
        convert_oam((u32 *)ctx.hi);
        if (v >= Y0 && v < Y0 + 144)
            put_oam_hblank();
        else
            oam_dirty = 1;
    }
    /* 0x20: sprite memory can be written between lines, at the cost of time to
     * draw sprites; a level on the whole screen has more of them instead */
#ifdef WIDE
    R16(0) = wide.on ? 0x3f40 : 0x3f60;
#else
    R16(0) = 0x3f60;
#endif
}
