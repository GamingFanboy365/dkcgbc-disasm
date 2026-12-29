/* The Game Boy as the translated code sees it. The layout of struct ctx is
 * also in src/core.s and tools/recomp.py. */
#ifndef GB_H
#define GB_H
#include <stdint.h>
typedef int8_t s8; typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;
typedef volatile u8 vu8; typedef volatile u16 vu16; typedef volatile u32 vu32;

#define IWRAM __attribute__((section(".iwram.text"), long_call, target("arm")))
#define EWRAM_BSS __attribute__((section(".sbss")))
#define R16(a) (*(vu16 *)(0x04000000 + (a)))
#define R8(a) (*(vu8 *)(0x04000000 + (a)))
#define R32(a) (*(vu32 *)(0x04000000 + (a)))
#define PAL ((vu16 *)0x05000000)
#define VRAM ((vu32 *)0x06000000)
#define VRAM16 ((vu16 *)0x06000000)
#define OAM ((vu32 *)0x07000000)

/* the 160x144 picture sits in the middle of the 240x160 screen */
#define X0 40
#define Y0 8

struct ctx {
    const u8 *rd[16];       /* 00: memory for reading, by address >> 12, less the address */
    u8 *wr[16];             /* 40: the same for writing; 0: gb_write_slow */
    const u32 *dtab[4];     /* 80: translated code, by address >> 14 */
    vu32 att;               /* 90: something to look at before going on */
    vu32 ime, iflag, ie;    /* 94, 98, 9c */
    u8 *wx;                 /* a0: the bank at $D000 */
    u32 a, z, cy, bc, de, hl; u8 *sp; /* a4: r4-r10 while the interpreter runs */
    u32 pad;                /* c0 */
    u32 pad2;               /* c4 */
    u32 n, h;               /* c8, cc: for daa */
    void *p[9];             /* d0: P_RET ... P_IOR */
    u32 romb;               /* f4 */
    u8 vbk, svbk, key1, p1; /* f8 */
    u8 fill[0x200 - 0xfc];
    u8 hi[0x200] __attribute__((aligned(4)));          /* 200: $FE00-$FFFF */
};
extern struct ctx ctx;
extern u8 wram0[0x1000];    /* $C000-$CFFF, directly below ctx */
extern u8 wramx[8][0x1000];
extern u8 vram[2][0x2000];
extern u8 video_cpal[2][64];                 /* palettes, as written to BCPD and OCPD */
extern const u8 rom[];
extern const u32 *const gb_dtabs[256], dtab_ram[0x4000];

#define IO(n) ctx.hi[0x100 + (n)]
u32 gb_io_read(u32 n);
void gb_io_write(u32 n, u32 v);
void gb_write_slow(u32 ad, u32 v);
void gb_set_rom_bank(u32 v);
u32 gb_interpret(u32 pc);
void video_init(void);
void video_lcdc(void);
void video_scroll(void);
void video_oam(const u8 *src);
void video_oam_byte(u32 i, u32 v);
void video_vram_byte(u32 ad, u32 v);
void video_copy(u32 dst, const u8 *src, u32 n);
void video_cells(u32 at, u32 step, const u8 *p, u32 n);
void video_pal(u32 obj, u32 idx, u32 v);
void video_vblank(void);
void video_cell(u32 i);
void lyc_changed(void);
extern u32 pic_end;

void art_vblank(void);   /* art.c */

/* wide.c: the levels on the whole screen */
struct wide {
    u32 on, sprites;        /* the large window is in use; and so are its sprites */
    s32 x, y;               /* its position in the level */
    s32 margin;             /* black columns at each side, where the map is narrower */
    u32 oam[256];
};
#ifdef WIDE
extern struct wide wide;
void wide_switch(u32 on);
void video_blank_cell(u32 i);
void video_sprite_tiles(u32 n, const u8 *src, u32 count);

/* the Game Boy's stack */
static inline u32 gb_pop(void)
{
    u32 v = ctx.sp[0] | ctx.sp[1] << 8;
    ctx.sp += 2;
    return v;
}
static inline void gb_push(u32 v)
{
    *--ctx.sp = v >> 8;
    *--ctx.sp = v;
}
#endif
#endif
