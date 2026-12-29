/* Pictures from Donkey Kong Country for the GBA, round the Game Boy Color's
 * screens or in place of them (tools/art.py makes them; ART= in the Makefile).
 *
 * They are on BG0, behind everything, with tiles from 0x0600c000, the map at
 * 0x0600b800 and background palettes 8-15. Window 0 is what shows of the game's
 * own background: its whole picture inside a surround, and only the text box of
 * the shops, or nothing, on a whole picture. The brightness is the hardware's:
 * it follows the game's fades, and keeps the surrounds darker than the game.
 *
 * art_* functions are called at the start of a game routine (ART_HOOKS in
 * tools/recomp.py) and return 0, to go on with it.
 */
#include "gb.h"
#include "art.h"

#define NONE ART_COUNT

struct picture { const u32 *data; u32 words; };
extern const struct picture art_table[];

#ifdef WIDE                                      /* the level is drawn and on the whole screen */
#define LEVEL_SEEN wide.on
#else
#define LEVEL_SEEN 1
#endif

static u8 shown = NONE, level = 16;              /* level: 0 bright - 16 black */
static u8 dark;                                  /* the game faded out: stay so until it fades in */
static u8 second;                                /* the menus' program runs, not the game's */

static u32 is_shop(u32 n)
{
    return n == ART_CRANKY || n == ART_FUNKY || (n >= ART_CANDY1 && n <= ART_CANDY6);
}

static u32 is_whole(u32 n)
{
    return n == ART_GAME_OVER || is_shop(n);
}

static void brightness(void)
{
    u32 dim = is_whole(shown) ? 0 : shown == ART_LEAVES ? 8 : 5;     /* of 16 */
    R16(0x54) = dim + level * (16 - dim) / 16;
}

static void show(u32 n)
{
    if (n == shown)
        return;
    shown = n;
    level = 16;
    brightness();
    R16(0x50) = 0xc1;                            /* BG0 goes towards black */
    R16(0x08) = 23 << 8 | 3 << 2 | 3;
    R32(0x10) = 0;
    R16(0x4a) = n == NONE ? 0 : is_whole(n) ? 0x31 : 0x21;
    R16(0x44) = is_whole(n) ? 0 : Y0 << 8 | (Y0 + 144);
    if (n == NONE)
        return;
    const u32 *s = art_table[n].data;
    for (u32 i = 0; i < 64; i++)
        ((vu32 *)0x05000100)[i] = *s++;
    for (u32 y = 0; y < 20; y++)
        for (u32 x = 0; x < 15; x++)
            ((vu32 *)0x0600b800)[y * 16 + x] = *s++;
    for (u32 i = 0; i < art_table[n].words; i++)
        ((vu32 *)0x0600c000)[i] = *s++;
}

void art_vblank(void)
{
    u32 state = IO(0x84);                        /* hGameState */
    if (shown == NONE)
        return;
    if (!second && state == 0x43) {              /* State_Fading; wFlowArg1, wFlowArg2 */
        u32 v = wram0[0x306];
        level = v >= 0x80 ? 0 : 16 - (v >> 3);
        dark = !(wram0[0x305] & 1);
    } else {
        if (second || state == 0x3d || (state == 0x40 && LEVEL_SEEN))    /* State_Title, State_Level */
            dark = 0;
        if (dark)
            level += level < 16;
        else
            level -= level > 0;
    }
    brightness();
    if (is_shop(shown)) {                        /* hSplitTop, hSplitBottom */
        /* The box without its outer lines, which are blank: when it closes,
         * the game moves the edges by one before the picture is drawn. */
        u32 a = IO(0xc0) + 2, b = IO(0xc1);
        R16(0x44) = a < b && b < 144 ? (Y0 + a) << 8 | (Y0 + b) : 0;
    }
}

u32 art_menu(void)                               /* FE_Enter, FE_InitMenuState */
{
    second = 1;
    show(ART_LEAVES);
    return 0;
}

u32 art_title(void)                              /* State_TitleInit */
{
    second = dark = 0;
    show(ART_LEAVES);
    return 0;
}

u32 art_fishing(void)                            /* Fishing_Start */
{
    show(ART_FISHING);
    return 0;
}

u32 art_map(void)                                /* State_WorldMapInit; wMapLocation */
{
    static const u8 worlds[8] = { ART_ISLAND, ART_JUNGLE, ART_MINES, ART_VALLEY, ART_GLACIER, ART_FACTORY, ART_CAVERNS, ART_ISLAND };
    second = 0;
    dark = 1;
    show(worlds[rom[5 * 0x4000 + 0x91e + wram0[0x30b] * 4] & 7]);   /* its world, from a table */
    return 0;
}

u32 art_level(void)                              /* State_LoadLevel */
{
    second = 0;
    dark = 1;
    show(ART_LEAVES);                            /* seen beside rooms narrower than the screen */
    return 0;
}

/* The game's screens, by the bank and address of their records */
static void screen(u32 bank, u32 at)
{
    static const struct { u16 at; u8 bank, art; } own[] = {
        { 0x5be0, 0x44, ART_GAME_OVER }, { 0x5be6, 0x44, NONE }, { 0x5bec, 0x44, NONE },
        { 0x6726, 0x43, ART_CRANKY }, { 0x75e0, 0x42, ART_FUNKY }, { 0x6720, 0x43, ART_CANDY1 },
        { 0x5490, 0x74, ART_HOARD },
    };
    u32 n = ART_SHIP;                            /* the credits */
    for (u32 i = 0; i < sizeof own / sizeof *own; i++)
        if (own[i].bank == bank && own[i].at == at)
            n = own[i].art;
    if (n == ART_CANDY1 && wram0[0x30a] - 1u < 6)       /* wWorld: 1 Kongo Jungle - 6 Chimp Caverns */
        n += wram0[0x30a] - 1;
    second = 0;
    dark = 1;
    show(n);
}

u32 art_shop(void)                               /* LoadScreen */
{
    screen(ctx.bc >> 8 & 255, ctx.hl & 0xffff);
    return 0;
}

u32 art_screen(void)                             /* State_LoadScreenPalettes; wFlowArg1-3 */
{
    screen(wram0[0x307], wram0[0x305] | wram0[0x306] << 8);
    return 0;
}
