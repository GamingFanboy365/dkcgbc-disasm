/* The levels on the whole 240x160 screen (WIDE=1 in the Makefile).
 *
 * The game itself still thinks of a 160x144 window with its camera at the top
 * left, so everything plays as before. Only the drawing is done here, for a
 * larger window around that one:
 *
 *   - the tiles come straight from the level's map in WRAM, instead of from the
 *     columns and rows that the game prepares for the edges of its own window;
 *   - sprite frames, banana strings and ropes are drawn at their full 16-bit
 *     position, with tiles of their own in the half of the GBA's sprite memory
 *     that the Game Boy's tiles leave free. Sprites that the game writes to its
 *     buffers by other ways are taken from there.
 *
 * The larger window goes 40 pixels to each side and 8 up and down, but stays
 * inside the area the camera may show, as the game's own does.
 * wide_* functions are called at the start of a game routine (WIDE_HOOKS in
 * tools/recomp.py). 0: go on with it. Otherwise: go to this address.
 */
#include "gb.h"
#include "names.h"

#define W 240
#define H 160
#define HI16(n) (IO(n) | IO((n) + 1) << 8)
#define S16(v) ((s32)(int16_t)(v))

/* HRAM and WRAM of the game (include/ram.inc) */
#define MAP_FLAGS IO(0x88)
#define CAMERA_X HI16(0x89)
#define CAMERA_Y HI16(0x8b)
#define LAYER_FILL(n) IO(0xa2 + (n))
#define OBJECT(bc) (wram0 + 0x800 + (bc))
#define OBJ_WORD(o, n) S16((o)[n] | (o)[(n) + 1] << 8)
enum { OBJ_FLAGS = 0, OBJ_BANK = 1, OBJ_HANDLER = 2, OBJ_X = 0x14, OBJ_Y = 0x1d, OBJ_OAM_ATTR = 0x1f, OBJ_ANIM = 0x22,
       ROPE_BOTTOM = 0x34 };

struct wide wide;

/* ---- the window ---- */

struct axis { s32 lo, hi, slack, end; };     /* the camera's area; how far the window is behind; the map's size */
static struct axis ax, ay;

/* Where the window starts: around the game's own one, but inside the area. An
 * area smaller than the window is put in the middle, and what the map has next
 * to it shows. A map smaller than the window is itself put in the middle. */
static s32 place(s32 cam, s32 lo, s32 hi, s32 end, s32 size, s32 own)
{
    s32 v = cam - (size - own) / 2;
    if (hi - own < lo)                       /* as GetCameraTargetX does it */
        lo = hi - own;
    if (end < size)
        return -(size - end) / 2;
    if (hi - lo >= size)
        return v < lo ? lo : v > hi - size ? hi - size : v;
    v = lo - (size - (hi - lo)) / 2;
    return v < 0 ? 0 : v > end - size ? end - size : v;
}

static s32 follow(struct axis *a, s32 cam, s32 lo, s32 hi, s32 size, s32 own)
{
    s32 v = place(cam, lo, hi, a->end, size, own), s;
    if (lo != a->lo || hi != a->hi) {        /* another area: go there step by step, like the camera */
        a->slack += place(cam, a->lo, a->hi, a->end, size, own) - v;
        a->lo = lo;
        a->hi = hi;
    }
    s = a->slack;
    if (s) {
        s32 d = ((s < 0 ? -s : s) >> 3) + 1;
        if (d > 8)
            d = 8;
        a->slack = s < 0 ? s + d : s - d;
    }
    return v + a->slack;
}

static void move_window(void)
{
    wide.x = follow(&ax, S16(CAMERA_X), S16(HI16(0x8d)), S16(HI16(0x91)), W, 160);
    wide.y = follow(&ay, S16(CAMERA_Y), S16(HI16(0x8f)), S16(HI16(0x93)), H, 144);
}

/* ---- the map ---- */

#define ROWS 22                              /* tile rows kept up to date; there are always 32 columns */
static s32 tx0, ty0;                         /* the tile in the top left corner of what is drawn */

IWRAM static void draw_tile(s32 tx, s32 ty)
{
    s32 bx = tx >> 2, by = ty >> 2;
    u32 i = (ty & 31) * 32 + (tx & 31), bank, at;
    const u8 *p;
    if (tx < 0 || ty < 0 || tx * 8 >= ax.end || ty * 8 >= ay.end) {
        video_blank_cell(i);
        return;
    }
    if (MAP_FLAGS & 1) {                     /* a high level: 64 blocks wide */
        i |= (by * 64 + bx) << 16;
        bank = by & 64 ? 5 : 1;
    } else {
        i |= ((by & 15) << 8 | (bx & 255)) << 16;
        bank = bx & 256 ? 5 : 1;
    }
    p = &wramx[bank][i >> 16 & 0xfff];
    at = p[0x1000];
    p = rom + (IO(0x85) + (at >> 2 & 1)) * 0x4000 + (((at & 3) + (ty & 3) * 16 + (tx & 3) * 4) << 8) + p[0];
    i &= 0x3ff;
    vram[0][0x1800 + i] = p[0];
    vram[1][0x1800 + i] = p[1];
    video_cell(i);
}

IWRAM static void draw_tiles(s32 x, s32 y, s32 w, s32 h)
{
    for (; h > 0; h--, y++)
        for (s32 i = 0; i < w; i++)
            draw_tile(x + i, y);
}

IWRAM static void move_map(void)             /* draw what comes into view */
{
    s32 x = wide.x >> 3, y = wide.y >> 3, dx = x - tx0, dy = y - ty0;
    tx0 = x;
    ty0 = y;
    if (dx <= -32 || dx >= 32 || dy <= -ROWS || dy >= ROWS) {
        draw_tiles(x, y, 32, ROWS);
        return;
    }
    if (dx > 0)
        draw_tiles(x + 32 - dx, y, dx, ROWS);
    else if (dx < 0)
        draw_tiles(x, y, -dx, ROWS);
    if (dy > 0)
        draw_tiles(x, y + ROWS - dy, 32, dy);
    else if (dy < 0)
        draw_tiles(x, y, 32, -dy);
}

/* The size of the map in WRAM. Past its last block the map is all zeros, which
 * would be drawn as a pattern of the first block. */
static void measure_map(void)
{
    u32 high = MAP_FLAGS & 1, w = 0, h = 0;
    for (u32 b = 1; b <= (MAP_FLAGS & 2 ? 5 : 1); b += 4)
        for (u32 i = 0; i < 0x1000; i++)
            if (wramx[b][i] | wramx[b + 1][i]) {
                u32 x = high ? i & 63 : (i & 255) + (b == 5 ? 256 : 0);
                u32 y = high ? (i >> 6) + (b == 5 ? 64 : 0) : i >> 8;
                if (x >= w)
                    w = x + 1;
                if (y >= h)
                    h = y + 1;
            }
    ax.end = w * 32;
    ay.end = h * 32;
    /* Rooms of a single screen: next to the map all stays black, as what comes
     * in from there (Necky's neck) was never meant to be seen whole. Bosses'
     * rooms have a column of one empty block at each side that is no picture. */
    wide.margin = 0;
    if (ax.end < W) {
        wide.margin = (W - ax.end) / 2;
        for (u32 y = 0; y < h * 256 && wramx[1][y] == wramx[1][0] && wramx[1][y + w - 1] == wramx[1][0]; y += 256)
            if (y == (h - 1) * 256)
                wide.margin += 32;
    }
}

u32 wide_draw_map(void)                      /* DrawMapScreen: a level begins */
{
    measure_map();
    if (wide.on)                             /* straight from another level: its margin may differ */
        wide_switch(0);
    ax.lo = S16(HI16(0x8d)); ax.hi = S16(HI16(0x91));
    ay.lo = S16(HI16(0x8f)); ay.hi = S16(HI16(0x93));
    ax.slack = ay.slack = 0;
    move_window();
    tx0 = -1000;
    move_map();
    return gb_pop();
}

IWRAM u32 wide_scroll_edges(void)            /* WriteScrollEdges: right after VBlank */
{
    IO(0x43) = IO(0x89);
    IO(0x42) = IO(0x8b);
    if (!wide.on)
        wide_switch(1);
    move_map();
    video_scroll();
    return gb_pop();
}

IWRAM u32 wide_nothing(void)                 /* UpdateMapScroll: would prepare the edges of the game's window */
{
    return gb_pop();
}

u32 wide_set_cell(void)                      /* SetMapCell: block b, c of the map becomes the three bytes at hl */
{
    u32 by = ctx.bc >> 8, bx = ctx.bc & 255, bank = 1, at;
    const u8 *s = ctx.rd[ctx.hl >> 12] + ctx.hl;
    if (MAP_FLAGS & 1) {
        if (by & 64)
            bank = 5;
        by &= 127;
        at = (by * 64 + bx) & 0xfff;
    } else {
        at = (by & 15) << 8 | bx;
        if (by & 128) {
            bank = 5;
            bx += 256;
        }
        by &= 15;
    }
    for (int i = 0; i < 3; i++)
        wramx[bank + i][at] = s[i];
    ctx.hl += 3;
    for (s32 y = by * 4; y < (s32)by * 4 + 4; y++)
        for (s32 x = bx * 4; x < (s32)bx * 4 + 4; x++)
            if (x >= tx0 && x < tx0 + 32 && y >= ty0 && y < ty0 + ROWS)
                draw_tile(x, y);
    return gb_pop();
}

/* ---- sprites ---- */

#define MAX 96                               /* per layer */
static u32 list[3][MAX][2];
static u8 count[3], taken[3];                /* sprites in the list; bytes of the game's buffer already looked at */
static u32 half, tile;                       /* tiles: one half shows, the other is being filled */
static struct { u16 frame, first; } loaded[2][48];
static u32 frames;

/* Things that stay on the screen, or fly between a place in the level and one
 * on the screen: the counters go to the edges of the larger screen. */
struct flight { u32 who; s8 timer, dx, dy, back; };
static const struct flight flights[] = {
    /* bank and handler, frames left (of 32; 0: it stays), place from the game's own */
    { GB_CollectedBanana_Fly, 0x2e, 0, 0, 0 },
    { GB_MiniAnimalToken_Collected, 0x2e, 0, 0, 0 },
    { GB_ExtraLifeBalloon_FlyUp, 0x2f, 80, 0, 0 },
    { GB_BonusCoin_FlyToHUD, 0x2f, 40, 0, 0 },
    { GB_Sticker_FlyToHUD, 0x2f, 40, 0, 0 },
    { GB_KongLetter_FlyUp, 0x2f, 40, 0, 0 },
    { GB_AnimalToken_FlyToHUD, 0x31, 40, 0, 0 },
    { GB_KongLetter_Collected, 0, 40, 0, 0 },
    { GB_AnimalToken_Count, 0, 40, 0, 0 },
    { GB_Obj_Move, 0, 40, 0, 0 },
    { GB_KingKRool_KreditsRoll, 0, 40, 8, 0 },
    { GB_DKBarrel_Open, 0x2e, 0, 16, 0 },    /* the partner's icon, bottom left */
    { GB_Obj_MoveForTime, 0x2e, 0, 16, 0 },
    { GB_SwapKongs_Partner, 0x2e, 0, 16, 1 },
    { GB_HurtKong_RunAway, 0x2e, 0, 16, 1 },
};

struct shift { s32 x, y; u32 snow, count; };

/* 0: at the left edge, 80: at the right one, 40: in the middle */
static inline s32 from_edge(s32 x)
{
    return x == 0 ? wide.margin : x == 80 ? 80 - wide.margin : x;
}

/* What to add to a Game Boy screen position of a sprite of object bc */
IWRAM static struct shift shift_of(u32 bc)
{
    struct shift s = { S16(CAMERA_X) - wide.x, S16(CAMERA_Y) - wide.y, 0, 0 };
    const u8 *o = OBJECT(bc);
    u32 who = o[OBJ_BANK] << 16 | o[OBJ_HANDLER + 1] << 8 | o[OBJ_HANDLER];
    if (bc >= 0x700 && o[OBJ_BANK] == 0x0a) {        /* SpawnHUD's four objects */
        static const u8 hud[4][2] = { { 0, 16 }, { 80, 0 }, { 40, 0 }, { 0, 0 } };
        s.x = from_edge(hud[(bc >> 6) & 3][0]);
        s.y = hud[(bc >> 6) & 3][1];
        return s;
    }
    if (who == GB_Snowflakes)
        s.snow = 1;
    else if (who == GB_AnimalBonus_CountTokens || who == GB_TileAnimator)
        s.count = 1;
    else if (o[OBJ_FLAGS] == 0 || (o[OBJ_FLAGS] & 8))
        for (u32 i = 0; i < sizeof flights / sizeof flights[0]; i++) {
            const struct flight *f = &flights[i];
            s32 t, dx = from_edge(f->dx);
            if (f->who != who)
                continue;
            t = f->timer ? o[(int)f->timer] : 0;
            if (t > 32)
                t = 32;
            if (f->back)
                t = 32 - t;
            s.x = dx + ((s.x - dx) * t >> 5);
            s.y = f->dy + ((s.y - f->dy) * t >> 5);
            break;
        }
    return s;
}

IWRAM static void sprite(u32 layer, s32 x, s32 y, u32 n, u32 at)     /* a position on the GBA's screen */
{
    u32 *p = list[layer][count[layer]];
    if (x <= -8 || x >= W || y <= -16 || y >= H || count[layer] >= MAX)
        return;
    count[layer]++;
    p[0] = (y & 255) | 0x8000 | (x & 511) << 16 | (at & 0x60) << 23;
    p[1] = n | (at & 0x80 ? 2 << 10 : 1 << 10) | (at & 7) << 12;
}

/* Sprites that object bc has put in the game's own buffers */
IWRAM static void take(u32 bc)
{
    for (u32 l = 0; l < 3; l++) {
        u32 i = taken[l], end = LAYER_FILL(l);
        const u8 *p = wram0 + 0x500 + l * 0x100;
        struct shift s;
        if (i == end)
            continue;
        s = shift_of(bc);
        taken[l] = end;
        for (; i < end; i += 4) {
            s32 x = p[i + 1] - 8 + s.x;
            if (s.snow && x >= W)            /* the snow goes round every 256 pixels */
                x -= 256;
            if (s.count)                     /* tokens at the left, the time in the middle */
                x = p[i + 1] - 8 + (p[i + 1] >= 0x50 ? 40 : 0);
            sprite(l, x, p[i] - 16 + (s.count ? 0 : s.y), (p[i + 2] & 0xfe) | (p[i + 3] & 8) << 5, p[i + 3]);
        }
    }
}

IWRAM u32 wide_begin_sprites(void)           /* ResetOAMBuffers, when the camera has moved */
{
    if (!wide.on)
        return 0;
    move_window();
    for (int l = 0; l < 3; l++)
        count[l] = taken[l] = 0;
    tile = frames = 0;
    return 0;
}

IWRAM u32 wide_next_object(void)             /* NextObject: object bc is done */
{
    if (wide.on)
        take(ctx.bc);
    return 0;
}

IWRAM u32 wide_draw_frame(void)              /* DrawSpriteFrame */
{
    u32 layer = IO(0xa0) - 0xc5, fp = HI16(0x9d), at = IO(0x9b), n, own, seen, first;
    const u8 *f = rom + 0x20 * 0x4000 + (fp & 0x3fff), *base, *q;
    s32 x = S16(HI16(0x99)), y = S16(HI16(0x97));
    struct shift s;
    if (!wide.on || layer > 2)               /* the pause screen goes straight to the shadow OAM */
        return 0;
    take(ctx.bc);
    n = f[4];
    if (n == 0 || tile + n > 256)
        return gb_pop();
    base = rom + f[5] * 0x4000;
    q = base + ((f[2] | f[3] << 8) & 0x3fff);
    s = shift_of(ctx.bc);
    own = at & 0x10;
    at &= ~0x10;
    if (at & 0x20)
        x -= 8;
    else if ((at & 0x40) && !own)
        y -= 16;
    seen = count[layer];
    first = 512 + half * 256 + tile;
    for (u32 i = 0; i < (n & ~1); i += 2) {
        s32 dx = (s8)*q++, dy = (s8)*q++;
        u32 a = at;
        x = at & 0x20 ? x - dx : x + dx;
        y = (at & 0x60) == 0x40 && !own ? y - dy : y + dy;
        if (own)
            a += *q++;
        sprite(layer, x - 8 + s.x, y - 16 + s.y, first + i, a);
    }
    IO(0x99) = x; IO(0x9a) = x >> 8;
    IO(0x97) = y; IO(0x98) = y >> 8;
    if (count[layer] == seen)
        return gb_pop();
    /* the same frame at the same place as two screens ago needs no copy */
    if (frames >= 48 || loaded[half][frames].frame != fp || loaded[half][frames].first != first) {
        video_sprite_tiles(first, base + ((f[0] | f[1] << 8) & 0x3ff0), n);
        if (frames < 48) {
            loaded[half][frames].frame = fp;
            loaded[half][frames].first = first;
        }
    }
    frames++;
    tile += n;
    return gb_pop();
}

IWRAM u32 wide_bananas(void)                 /* Bananas: a string of up to 8x8 pairs of half bananas */
{
    const u8 *o = OBJECT(ctx.bc), *p = wramx[4] + (OBJ_WORD(o, OBJ_ANIM) & 0xfff);
    s32 x = OBJ_WORD(o, OBJ_X) - 32 - wide.x, y = OBJ_WORD(o, OBJ_Y) - 32 - wide.y;
    if (!wide.on)
        return 0;
    for (int r = 0; r < 8; r++, y += 8, p += 2)
        for (u32 b = p[0], c = p[1], k = 0; b | c; k += 8, b = b << 1 & 255, c = c << 1 & 255) {
            if (b & 0x80)
                sprite(0, x + k, y, 0x78, 0);
            if (c & 0x80)
                sprite(0, x + k, y, 0x7a, 0);
        }
    gb_io_write(0x70, 4);
    gb_push(GB_NextObject);
    return GB_DespawnIfOutOfRange;
}

u32 wide_mini_token(void)                    /* MiniAnimalToken_Draw */
{
    struct shift s;
    s32 x, y;
    if (!wide.on)
        return 0;
    s = shift_of(ctx.bc);
    x = S16(HI16(0x99)) - 8 + s.x;
    y = S16(HI16(0x97)) - 16 + s.y;
    sprite(0, x, y, 0x1f8, 0);
    sprite(0, x + 8, y, 0x1fa, 0);
    return gb_pop();
}

u32 wide_draw_rope(void)                     /* DrawRope: from its end up to the top of the screen */
{
    const u8 *o = OBJECT(ctx.bc);
    s32 y = OBJ_WORD(o, OBJ_Y) + OBJ_WORD(o, ROPE_BOTTOM) - 16 - wide.y;
    if (!wide.on)
        return 0;
    for (; y > -16; y -= 16)
        sprite(2, OBJ_WORD(o, OBJ_X) - 3 - wide.x, y, 0x74, o[OBJ_OAM_ATTR]);
    return gb_pop();
}

/* CopyOAMBuffersForward and Backward take turns, so that where sprites of one
 * layer overlap neither hides the other for good. */
IWRAM static u32 finish(s32 step)
{
    u32 *d = wide.oam, n = 0;
    if (!wide.on)
        return 0;
    take(0);
    for (u32 l = 0; l < 3; l++) {
        const u32 *p = step > 0 ? list[l][0] : list[l][count[l] - 1];
        for (u32 i = count[l]; i && n < 128; i--, n++, p += 2 * step) {
            *d++ = p[0];
            *d++ = p[1];
        }
    }
    for (; n < 128; n++, d += 2)
        *d = 0x200;
    wide.sprites = 1;
    for (; frames < 48 && loaded[half][frames].first; frames++)
        loaded[half][frames].first = 0;
    half ^= 1;
    return gb_pop();
}
IWRAM u32 wide_sprites_forward(void) { return finish(1); }
IWRAM u32 wide_sprites_backward(void) { return finish(-1); }

u32 wide_clear_oam(void)                     /* ClearOAM: the game wants its own sprites, or none */
{
    wide.sprites = 0;
    return 0;
}
