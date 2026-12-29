/* The rest of the Game Boy's hardware: memory banks, interrupts, sound, buttons. */
#include "gb.h"

#define FISH_TOP 0x2a                        /* Funky's Fishing: the lines where the waves start and end */
#define FISH_END 0x3f
#define SOUND_LINES 12                       /* and how often its samples are fed */

u8 wramx[8][0x1000] EWRAM_BSS;
static u8 bcps, ocps;
static u32 lyc_line;
u32 pic_end = Y0 + 144;                      /* the line where VBlank begins */
static u32 map_due;                          /* map_line is wanted at the end of this line */
static u8 sampling;                          /* the timer for Funky's Fishing's samples runs */
static u32 ly_latch;                         /* line + 1 of an HBlank interrupt whose handler has not read LY yet */

IWRAM static u32 line(void)
{
    u32 v = R16(6);
    if (!(IO(0x40) & 0x80))
        return 0;
    if (v >= Y0 && v < Y0 + 144)
        return v - Y0;
    v = (v >= Y0 + 144 ? v - (Y0 + 144) : v + 228 - Y0 - 144) >> 3;
    return 144 + (v > 9 ? 9 : v);
}

IWRAM void gb_set_rom_bank(u32 v)
{
    const u8 *p = rom + (v & 255) * 0x4000 - 0x4000;
    ctx.romb = v;
    ctx.rd[4] = ctx.rd[5] = ctx.rd[6] = ctx.rd[7] = p;
    ctx.dtab[1] = gb_dtabs[v & 255];
}

IWRAM static void set_wram_bank(u32 v)
{
    v &= 7;
    ctx.svbk = v;
    ctx.wx = wramx[v ? v : 1];
    ctx.rd[13] = ctx.wr[13] = ctx.wx - 0xd000;
}

IWRAM u32 gb_io_read(u32 n)
{
    u32 v;
    if (n >= 0x80)
        return n == 0xff ? ctx.ie : IO(n);
    switch (n) {
    case 0x00: {
        u32 k = R16(0x130), r = 0xc0 | ctx.p1 | 0x0f;
        if (!(ctx.p1 & 0x10))
            r &= ~0x0f | (k >> 4 & 15);      /* right left up down, in the same order */
        if (!(ctx.p1 & 0x20))
            r &= ~0x0f | (k & 15);           /* A B Select Start */
        return r;
    }
    case 0x04: return R16(0x100) & 255;
    case 0x0f: return ctx.iflag | 0xe0;
    case 0x26: return R8(0x84) | 0x70;
    case 0x41:
        if (!(IO(0x40) & 0x80))
            return 0x80 | (IO(0x41) & 0x78);
        v = line();
        return 0x80 | (IO(0x41) & 0x78) | (v == IO(0x45) ? 4 : 0) | (v >= 144 ? 1 : R16(4) & 2 ? 0 : 3);
    case 0x44:
        if (ly_latch) {
            v = ly_latch - 1;
            ly_latch = 0;
            return v;
        }
        return line();
    case 0x4d: return ctx.key1 | 0x7e;
    case 0x4f: return ctx.vbk | 0xfe;
    case 0x55: return 0xff;
    case 0x56: return IO(0x56) | 0x3e;
    case 0x69: return video_cpal[0][bcps & 63];
    case 0x6b: return video_cpal[1][ocps & 63];
    case 0x70: return ctx.svbk | 0xf8;
    }
    return IO(n);
}

/* Is Funky's Fishing's handler for the end of every line in? (Fishing_STATScroll, $CCC0) */
IWRAM static u32 fishing(void)
{
    const u8 *w = wram0;
    return w[0x331] == 0xc0 && w[0x332] == 0xcc && w[0xcc4] == FISH_TOP && (ctx.ie & 2);
}

/* the lines from line v to line t, 1 to 228 */
static inline u32 lines_to(u32 t, u32 v)
{
    return t > v ? t - v : t + 228 - v;
}

IWRAM void lyc_changed(void)
{
    u32 y = IO(0x45), v = R16(6), t = pic_end;
    /* the next line of interest: the end of the picture, or LYC */
    lyc_line = y < 144 ? y + Y0 : y < 154 ? Y0 + 144 + (y - 144) * 8 : 255;
    if (lyc_line < 228 && (IO(0x41) & 0x40) && lines_to(lyc_line, v) < lines_to(t, v))
        t = lyc_line;
    if (fishing()) {                         /* the ends of the waves, and time for more sound */
        u32 s = v < SOUND_LINES * 18 ? (v / SOUND_LINES + 1) * SOUND_LINES : 0;
        if (lines_to(Y0 + FISH_TOP, v) < lines_to(t, v))
            t = Y0 + FISH_TOP;
        if (lines_to(Y0 + FISH_END, v) < lines_to(t, v))
            t = Y0 + FISH_END;
        if (lines_to(s, v) < lines_to(t, v))
            t = s;
    }
    R16(4) = (R16(4) & 0x38) | 0x20 | t << 8;
}

/* The GBA's interrupt at the end of every line takes time, so it is only on for
 * screens that do something with it. Most of the game leaves the Game Boy's on,
 * but pointed at a bare reti ($004B). */
IWRAM static void hblank_needed(void)
{
    const u8 *w = wram0;
    u32 to = w[0x331] | w[0x332] << 8, on = 0;
    if ((IO(0x40) & 0x80) && (ctx.ie & 2))
        on = map_due || ((IO(0x41) & 8) && !(w[0x330] == 0xc3 && to == 0x4b));
    if (fishing())
        on = R16(6) == Y0 + FISH_TOP || R16(6) == Y0 + FISH_END;
    else
        sampling = 0;
    R16(4) = (R16(4) & 0xff28) | on << 4;
}

IWRAM static void snd_wave(void)
{
    /* the GBA has two wave banks; the one not selected is the one that can be written */
    R8(0x70) = 0x40;
    for (int i = 0; i < 16; i += 4)
        R32(0x90 + i) = *(u32 *)&IO(0x30 + i);
    R8(0x70) = 0;
}

/* Where $FF10-$FF25 are on the GBA. Pairs that share a GBA register are always
 * written together: emulators turn a byte into the whole register, and would
 * forget the length of a note when its volume is set. */
static const u8 snd[0x17] __attribute__((section(".iwram.data"))) = {
    0x60, 0x62, 0x62, 0x64, 0x64, 0, 0x68, 0x68, 0x6c, 0x6c, 0x70, 0x72, 0x72, 0x74, 0x74, 0,
    0x78, 0x78, 0x7c, 0x7c, 0x80, 0x80, 0x84 };
#define SND_HIGH 0x2a5294                    /* the ones in the high byte: NR12 14 22 24 32 34 42 44 51 */
#define SND_START 0x84210                   /* the ones whose bit 7 starts a note: NR14 24 34 44 */

IWRAM void gb_io_write(u32 n, u32 v)
{
    v &= 255;
    if (n >= 0x80) {
        IO(n) = v;
        if (n == 0xff) {
            ctx.ie = v & 31;
            ctx.att = 1;
            hblank_needed();
        }
        return;
    }
    IO(n) = v;
    if (n >= 0x10 && n < 0x27) {
        u32 r = snd[n - 0x10];
        if (n == 0x1a) {
            if ((v & 0x80) && !(R8(0x70) & 0x80))
                snd_wave();
            v &= 0x80;
        }
        n -= 0x10;
        if (n == 0 || n == 10)
            R8(r) = v;
        else if (n == 22) {                  /* NR52: switching sound off cleared 0x82 too */
            R8(r) = v;
            if (v & 0x80)
                R16(0x82) = 2;               /* the four Game Boy channels at full volume */
            sampling = 0;
        } else if (SND_HIGH >> n & 1)
            R16(r) = IO(0x0f + n) | v << 8;
        else if (r)
            R16(r) = v | (IO(0x11 + n) & (SND_START >> (n + 1) & 1 ? 0x7f : 0xff)) << 8;
        return;
    }
    switch (n) {
    case 0x00: ctx.p1 = v & 0x30; break;
    case 0x02:
        if ((v & 0x81) == 0x81) {            /* nobody at the other end of the cable */
            IO(1) = 0xff;
            IO(2) = v & 0x7f;
            R16(0x208) = 0;
            ctx.iflag |= 8;
            R16(0x208) = 1;
            ctx.att = 1;
        }
        break;
    case 0x0f:
        R16(0x208) = 0;
        ctx.iflag = v & 31;
        R16(0x208) = 1;
        ctx.att = 1;
        break;
    case 0x40: video_lcdc(); hblank_needed(); break;
    case 0x41:
        IO(0x41) = v & 0x78;
        lyc_changed();
        hblank_needed();
        break;
    case 0x45: lyc_changed(); break;
    case 0x42: case 0x43: video_scroll(); break;
    case 0x46: video_oam(ctx.rd[v >> 4] + (v << 8)); break;
    case 0x4d: ctx.key1 = (ctx.key1 & 0x80) | (v & 1); break;
    case 0x4f:
        ctx.vbk = v & 1;
        ctx.rd[8] = ctx.rd[9] = vram[v & 1] - 0x8000;
        break;
    case 0x55: {
        u32 s = IO(0x51) << 8 | (IO(0x52) & 0xf0), d = IO(0x53) << 8 | (IO(0x54) & 0xf0), c = ((v & 0x7f) + 1) * 16;
        while (c) {                          /* a piece at a time: the source may cross into another bank */
            u32 k = 0x1000 - (s & 0xfff);
            if (k > c)
                k = c;
            video_copy(d, ctx.rd[s >> 12 & 15] + s, k);
            s += k; d += k; c -= k;
        }
        IO(0x51) = s >> 8; IO(0x52) = s; IO(0x53) = d >> 8; IO(0x54) = d;
        break;
    }
    case 0x68: bcps = v; break;
    case 0x6a: ocps = v; break;
    case 0x69:
        video_pal(0, bcps & 63, v);
        if (bcps & 0x80)
            bcps = 0x80 | ((bcps + 1) & 63);
        IO(0x68) = bcps;
        break;
    case 0x6b:
        video_pal(1, ocps & 63, v);
        if (ocps & 0x80)
            ocps = 0x80 | ((ocps + 1) & 63);
        IO(0x6a) = ocps;
        break;
    case 0x70: set_wram_bank(v); break;
    }
}

IWRAM void gb_write_slow(u32 ad, u32 v)
{
    switch (ad >> 12) {
    case 2: gb_set_rom_bank(v); break;
    case 8: case 9: video_vram_byte(ad, v & 255); break;
    case 10: case 11: ctx.wr[10][ad] = v; break;     /* save RAM, by its address (recomp.py's wr_abs) */
    case 15:
        if (ad >= 0xff00)
            gb_io_write(ad & 255, v);
        else if (ad >= 0xfe00)
            video_oam_byte(ad - 0xfe00, v & 255);
        else
            ctx.wx[ad - 0xf000] = v;
        break;
    }
}

/* The game's handlers for changes on the way down the screen, done here at the
 * end of the right line. The return value says whether the game's own handler
 * is still needed. */
IWRAM static void pal8(u32 i, const u8 *c)
{
    for (int k = 0; k < 8; k++)
        video_pal(0, i + k, c[k]);
}

IWRAM static u32 title_line(u32 y)           /* $241D: RasterLCDHandler */
{
    u8 *w = wram0 + 0xf00;
    const u8 *e = w + w[0x63];
    if (e[0] == ((y + IO(0x42)) & 255) && e[0] != 0xff) {
        pal8(e[2] & 63, wram0 + 0x200 + e[1]);
        w[0x63] += 3;
    }
    return 0;
}

IWRAM static u32 split_line(u32 y)           /* $0616: LCDSplitHandler */
{
    static const u8 none[8];
    u32 top = IO(0xc0), end = IO(0xc1), d;
    if (top == end || y < top || y > end)
        return 0;
    if (y == top || y == end) {
        pal8(0, y == top ? none : wram0 + 0x200);
        IO(0x40) = y == top ? IO(0x40) | 8 : IO(0x40) & ~8;
        IO(0x42) = y == top ? IO(0xc4) : 0;
        video_lcdc();
        video_scroll();
        return 0;
    }
    d = y - top;
    if (d >= 4)
        d = end - 1 - y;
    if (d < 4) {
        video_pal(0, 6, wram0[0x240 + d * 2]);
        video_pal(0, 7, wram0[0x241 + d * 2]);
    }
    return 0;
}

IWRAM static void map_line(void)             /* $1CEC: WorldMapLCDHandler */
{
    const u8 *t = wram0 + 0x500;
    u32 i = IO(0xc6);
    if (t[i] == 0) {                         /* another 40 sprites, 8x16 */
        IO(0x40) |= 4;
        video_oam(wram0 + ((t[i + 1] << 8) & 0xfff));
        video_lcdc();
        i += 2;
    } else {
        pal8(t[i + 1] & 63, wram0 + 0x200 + t[i + 2]);
        i += 3;
    }
    IO(0x45) = t[i];
    IO(0xc6) = i + 1;
}

IWRAM static u32 menu_line(u32 y)            /* $CD47: FE_HBlank_Menu */
{
    const u8 *g = wramx[1] + 0xb00;
    if (y == 0x65)                           /* plays the sound */
        return 1;
    if (y == 15) {
        const u8 *c = wram0 + 0x806;
        for (int i = 0; i < 6; i++)
            video_pal(0, i, c[i]);
        video_pal(0, 6, g[16]); video_pal(0, 7, g[17]);
        video_pal(0, 0x16, g[16]); video_pal(0, 0x17, g[17]);
        IO(0x40) &= ~0x10;
        video_lcdc();
    } else if (!(y & 1) && y < 16) {
        video_pal(0, 0, g[y]); video_pal(0, 1, g[y + 1]);
    } else if (!(y & 1) && y < 0x50) {
        video_pal(0, 6, g[y]); video_pal(0, 7, g[y + 1]);
        video_pal(0, 0x16, g[y]); video_pal(0, 0x17, g[y + 1]);
    }
    return 0;
}

IWRAM static u32 fishing_line(u32 y)         /* $CCC0: Fishing_STATScroll */
{
    IO(0x43) = y == FISH_TOP ? IO(0xe1) : 0;
    IO(0x42) = y == FISH_TOP ? IO(0xe2) : 0;
    video_scroll();
    R16(4) &= ~0x10;                         /* until lyc_changed's next line */
    return 0;
}

/* Funky's Fishing plays speech by changing the volume of silent channels
 * (NR50) on every other line of the picture (Fishing_STATSample). That makes
 * no sound on the GBA (in mGBA; not tried on a real one), so its sampled
 * channel plays them. The Game Boy goes through 76 bytes a frame: 72
 * lines, and Fishing_VBlankWork skips 4. Here it is 19 times 4 bytes, by a
 * timer that runs 76 times a frame. The step of 7 makes them as loud, next to
 * the music, as mGBA plays them for the original. */
IWRAM static void fishing_sound(void)
{
    static const u8 *next;
    static u32 seen;
    const u8 *w = wram0 + 0xc00;
    u32 at = w[0xe8] | w[0xe9] << 8, out = 0;        /* Fishing_SamplePos */
    if (!sampling) {
        sampling = 1;
        R16(0x106) = 0;
        R16(0x82) = 0x0f02;                  /* channel A at half volume on both sides, timer 1; empty it */
        R32(0xa0) = 0;
        R32(0xa0) = 0;
        R16(0x104) = -(228 * 1232 / 76);
        R16(0x106) = 0x80;
        seen = 0;
    }
    if (w[0xde]) {                           /* Fishing_STATPatch: a sample plays */
        if (at != seen && at != seen + 4)
            next = rom + w[0xe3] * 0x4000 + (at & 0x3fff);
        seen = at;
        for (int i = 0; i < 4; i++)
            out |= (((*next++ & 7) - 4) * 7 & 255) << (i * 8);
    } else {
        seen = 0;
    }
    R32(0xa0) = out;
}

IWRAM static void irq(void)
{
    u32 f = R16(0x202) & R16(0x200);
    if (f & 4) {
        u32 v = R16(6);
        if (IO(0x40) & 0x80) {
            if (v == pic_end)
                ctx.iflag |= 1;
            if (v == lyc_line && (IO(0x41) & 0x40)) {
                if (wram0[0x331] == 0xec && wram0[0x332] == 0x1c) {
                    if (wram0[0x500 + IO(0xc6)])
                        map_due = 1;         /* colours: at the end of the line */
                    else if (ctx.ie & 2) {
                        map_line();          /* sprites: they take a line to convert */
                        if (IO(0x45) < 144 && IO(0x45) + Y0 <= R16(6))
                            map_due = 1;     /* and the next change may be due already */
                    }
                } else
                    ctx.iflag |= 2;
            }
        }
        if (v % SOUND_LINES == 0 && fishing())
            fishing_sound();
        lyc_changed();
        hblank_needed();
    }
    if ((f & 2) && (IO(0x40) & 0x80)) {
        u32 y = R16(6) - Y0;
        if (map_due) {
            map_due = 0;
            /* changing the sprites takes a line or two, and the next change may be due by then */
            if (ctx.ie & 2) {
                u32 l;
                do {
                    l = IO(0x45);
                    map_line();
                } while (IO(0x45) > l && IO(0x45) < 144 && IO(0x45) + Y0 <= R16(6));
            }
            lyc_changed();
            hblank_needed();
        }
        if ((IO(0x41) & 8) && y < 144 && (ctx.ie & 2)) {
            const u8 *w = wram0;
            u32 to = w[0x331] | w[0x332] << 8, go = w[0x330] != 0xc3 || to != 0x4b;    /* $004B: a bare reti */
            if (go) {
                if (to == 0xcd47 && w[0xd47] == 0xfb && w[0xd48] == 0xf5 && ctx.ime)
                    go = menu_line(y);
                else if (to == 0x241d && ctx.ime)
                    go = title_line(y);
                else if (to == 0x0616 && ctx.ime)
                    go = split_line(y);
                else if (fishing())
                    go = fishing_line(y);
            }
            if (go) {
                ly_latch = y + 1;
                ctx.iflag |= 2;
            }
        }
    }
    if (f & 1)
        video_vblank();
    if (ctx.iflag & ctx.ie)
        ctx.att = 1;
    R16(0x202) = f;
    *(vu16 *)0x03007ff8 |= f;
}

extern void gb_ret(void), gb_dispatch(void), gb_reti(void), gb_halt(void), gb_irq(void);

void gba_init(void)
{
    static void *const p[9] = { gb_ret, gb_dispatch, gb_reti, gb_halt, gb_irq, gb_set_rom_bank, gb_write_slow,
                                gb_io_write, gb_io_read };
    for (int i = 0; i < 9; i++)
        ctx.p[i] = p[i];
    for (int i = 0; i < 4; i++)
        ctx.rd[i] = rom;
    ctx.rd[8] = ctx.rd[9] = vram[0] - 0x8000;
    ctx.rd[10] = ctx.rd[11] = (u8 *)0x0e000000 - 0xa000;
    ctx.wr[10] = ctx.wr[11] = (u8 *)0x0e000000 - 0xa000;
    ctx.rd[12] = ctx.wr[12] = wram0 - 0xc000;
    ctx.rd[14] = ctx.wr[14] = wram0 - 0xe000;
    ctx.rd[15] = ctx.hi - 0xfe00;
    ctx.dtab[0] = gb_dtabs[0];
    ctx.dtab[2] = gb_dtabs[255];
    ctx.dtab[3] = dtab_ram;
    gb_set_rom_bank(1);
    set_wram_bank(1);
    ctx.p1 = 0x30;
    IO(0x40) = 0x91;
    IO(0x45) = 0xff;
    R16(0x84) = 0x80;
    R16(0x82) = 2;
    R16(0x102) = 0x83;                       /* DIV: 16384 Hz */
    video_init();
    *(void (**)(void))0x03007ffc = irq;
    R16(4) = 0x28;
    lyc_changed();
    R16(0x200) = 7;
    R16(0x208) = 1;
}

/* emulators and flash cartridges look for this to know how the game saves */
__attribute__((used, section(".rodata"), aligned(4))) const char save_type[] = "SRAM_V113";
