/* Before anything else: a known state, whatever ran before. A flash
 * cartridge's menu may leave the display, DMA, timers, sound and interrupts
 * set up its own way, and other data in all memory. */
#include "gb.h"

/* Called from src/core.s with interrupts off, before any variable is set up:
 * it runs from ROM and must not use any. */
void hardware_reset(void)
{
    R16(0x200) = 0;                              /* no interrupts, and none waiting */
    R16(0x202) = 0xffff;
    for (u32 i = 0; i < 4; i++)                  /* DMA */
        R16(0xba + i * 12) = 0;
    R16(0) = 0x80;                               /* a blank picture */
    R16(2) = 0;
    R16(4) = 0;
    for (u32 i = 8; i < 0x56; i += i == 0x4c ? 4 : 2)            /* layers, windows, mosaic, blending */
        R16(i) = 0;
    R16(0x20) = R16(0x26) = R16(0x30) = R16(0x36) = 0x100;
    for (u32 i = 0; i < 4; i++) {                /* timers */
        R16(0x102 + i * 4) = 0;
        R16(0x100 + i * 4) = 0;
    }
    R16(0x84) = 0;                               /* sound: off clears 0x60-0x81 */
    R16(0x82) = 0x8800;                          /* and both sample buffers are emptied */
    R16(0x82) = 0;
    R16(0x88) = 0x200;
    R16(0x132) = 0;                              /* no interrupt from the buttons */
    R16(0x134) = 0;                              /* the link port, idle */
    R16(0x128) = 0;
    for (u32 i = 0; i < 0x18000 / 4; i++)
        VRAM[i] = 0;
    for (u32 i = 0; i < 0x400 / 4; i++) {
        ((vu32 *)PAL)[i] = 0;
        OAM[i] = i & 1 ? 0 : 0x200;
    }
}

/* Not every flash cartridge keeps up with the timing that games on real
 * cartridges use (3/1 with prefetch), and one that does not gives wrong
 * instructions: a white screen. So it is tried here, from RAM, on data only:
 * a sample of all of the ROM has to read the same as with the slowest timing.
 * With Select held at the start, or if anything differs, it stays slow. */
#define FAST 0x4317                              /* bits 0-1: save memory at its slowest, always */
#define SAFE 0x0003

extern const u8 rom_end[];

IWRAM static u32 sample(void)
{
    u32 sum = 0;
    /* 1 KB of every 32 in a row; and single words, far apart */
    for (const vu32 *p = (const vu32 *)0x08000000; p + 256 <= (const vu32 *)rom_end; p += 0x2000)
        for (u32 i = 0; i < 256; i += 8) {
            sum = (sum << 1 | sum >> 31) + p[i] + p[i + 1] * 3 + p[i + 2] * 5 + p[i + 3] * 7;
            sum = (sum << 1 | sum >> 31) + p[i + 4] + p[i + 5] * 3 + p[i + 6] * 5 + p[i + 7] * 7;
        }
    /* in one go, as instructions are read */
    for (u32 a = 0x08000000; a + 32 <= (u32)rom_end; a += 0x3e60) {
        register u32 r0 asm("r0") = a;
        register u32 r1 asm("r1");
        asm volatile("ldmia r0, {r1-r8}\n\teor r1, r1, r2, ror #3\n\teor r1, r1, r3, ror #7\n\teor r1, r1, r4, ror #11\n\t"
                     "eor r1, r1, r5, ror #13\n\teor r1, r1, r6, ror #17\n\teor r1, r1, r7, ror #19\n\teor r1, r1, r8, ror #23"
                     : "+r"(r0), "=r"(r1) : : "r2", "r3", "r4", "r5", "r6", "r7", "r8", "memory");
        sum = (sum << 1 | sum >> 31) + r1;
    }
    return sum;
}

IWRAM void cart_speed(void)
{
    u32 want, ok = R16(0x130) & 4;               /* 0: Select is held */
    R16(0x204) = SAFE;
    if (!ok)
        return;
    want = sample();
    if (want != sample())
        return;
    R16(0x204) = FAST;
    for (u32 i = 0; i < 4 && ok; i++)
        ok = sample() == want;
#ifdef CART_TEST_FAIL                            /* make DEFS=-DCART_TEST_FAIL: act as a slow cartridge */
    ok = 0;
#endif
    if (!ok)
        R16(0x204) = SAFE;
}
