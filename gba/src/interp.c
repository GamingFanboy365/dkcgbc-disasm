/* Runs the code that the game copies to RAM, one instruction at a time, until
 * it comes back to code that has been translated. */
#include "gb.h"

static inline u32 rb(u32 a)
{
    if (a >= 0xff00)
        return gb_io_read(a & 255);
    return ctx.rd[a >> 12][a];
}

static inline void wb(u32 a, u32 v)
{
    u8 *p = ctx.wr[a >> 12];
    if (p)
        p[a] = v;
    else
        gb_write_slow(a, v & 255);
}

IWRAM static u32 getr(u32 r)
{
    switch (r) {
    case 0: return ctx.bc >> 8;
    case 1: return ctx.bc & 255;
    case 2: return ctx.de >> 8;
    case 3: return ctx.de & 255;
    case 4: return ctx.hl >> 8;
    case 5: return ctx.hl & 255;
    case 6: return rb(ctx.hl);
    }
    return ctx.a;
}

IWRAM static void putr(u32 r, u32 v)
{
    switch (r) {
    case 0: ctx.bc = (ctx.bc & 255) | v << 8; break;
    case 1: ctx.bc = (ctx.bc & 0xff00) | v; break;
    case 2: ctx.de = (ctx.de & 255) | v << 8; break;
    case 3: ctx.de = (ctx.de & 0xff00) | v; break;
    case 4: ctx.hl = (ctx.hl & 255) | v << 8; break;
    case 5: ctx.hl = (ctx.hl & 0xff00) | v; break;
    case 6: wb(ctx.hl, v); break;
    default: ctx.a = v;
    }
}

IWRAM static void alu(u32 op, u32 x)
{
    u32 a = ctx.a, c = op == 1 || op == 3 ? ctx.cy : 0, r;
    switch (op) {
    case 0: case 1:
        r = a + x + c;
        ctx.h = ((a & 15) + (x & 15) + c) & 16; ctx.n = 0;
        ctx.cy = r >> 8;
        break;
    case 2: case 3: case 7:
        r = a - x - c;
        ctx.h = ((a & 15) - (x & 15) - c) & 16; ctx.n = 1;
        ctx.cy = r >> 31;
        break;
    default:
        r = op == 4 ? a & x : op == 5 ? a ^ x : a | x;
        ctx.cy = 0; ctx.n = 0; ctx.h = op == 4 ? 16 : 0;
    }
    ctx.z = r & 255;
    if (op != 7)
        ctx.a = r & 255;
}

IWRAM static u32 shift(u32 op, u32 v)
{
    u32 c = ctx.cy, r;
    switch (op) {
    case 0: r = v << 1 | v >> 7; c = v >> 7; break;
    case 1: r = v >> 1 | v << 7; c = v & 1; break;
    case 2: r = v << 1 | c; c = v >> 7; break;
    case 3: r = v >> 1 | c << 7; c = v & 1; break;
    case 4: r = v << 1; c = v >> 7; break;
    case 5: r = v >> 1 | (v & 128); c = v & 1; break;
    case 6: r = v >> 4 | v << 4; c = 0; break;
    default: r = v >> 1; c = v & 1;
    }
    ctx.cy = c; ctx.n = ctx.h = 0;
    return r & 255;
}

static u32 *const rp[3] __attribute__((section(".iwram.data"))) = { &ctx.bc, &ctx.de, &ctx.hl };
extern u32 gb_host_to_sp(u8 *p);

IWRAM static inline u32 cond(u32 op)
{
    switch (op >> 3 & 3) {
    case 0: return ctx.z != 0;
    case 1: return ctx.z == 0;
    case 2: return !ctx.cy;
    }
    return ctx.cy;
}

#ifdef TRACE
u32 interp_count EWRAM_BSS, interp_pc[4096] EWRAM_BSS;
#endif

IWRAM u32 gb_interpret(u32 pc)
{
    for (;;) {
        const u8 *p = ctx.rd[pc >> 12] + pc;
        u32 op = p[0], n = p[1], nn = n | p[2] << 8, r = op >> 3 & 7, t;
#ifdef TRACE
        interp_count++;
        interp_pc[pc & 4095]++;
#endif
        pc++;
        if (op >= 0x40 && op < 0x80 && op != 0x76) {
            putr(r, getr(op & 7));
            continue;
        }
        if (op >= 0x80 && op < 0xc0) {
            alu(r, getr(op & 7));
            continue;
        }
        switch (op) {
        case 0x00: break;
        case 0x01: case 0x11: case 0x21: *rp[op >> 4] = nn; pc += 2; break;
        case 0x02: wb(ctx.bc, ctx.a); break;
        case 0x12: wb(ctx.de, ctx.a); break;
        case 0x22: wb(ctx.hl, ctx.a); ctx.hl = (ctx.hl + 1) & 0xffff; break;
        case 0x32: wb(ctx.hl, ctx.a); ctx.hl = (ctx.hl - 1) & 0xffff; break;
        case 0x0a: ctx.a = rb(ctx.bc); break;
        case 0x1a: ctx.a = rb(ctx.de); break;
        case 0x2a: ctx.a = rb(ctx.hl); ctx.hl = (ctx.hl + 1) & 0xffff; break;
        case 0x3a: ctx.a = rb(ctx.hl); ctx.hl = (ctx.hl - 1) & 0xffff; break;
        case 0x03: case 0x13: case 0x23: *rp[op >> 4] = (*rp[op >> 4] + 1) & 0xffff; break;
        case 0x0b: case 0x1b: case 0x2b: *rp[op >> 4] = (*rp[op >> 4] - 1) & 0xffff; break;
        case 0x33: ctx.sp++; break;
        case 0x3b: ctx.sp--; break;
        case 0x09: case 0x19: case 0x29:
            t = ctx.hl + *rp[op >> 4]; ctx.cy = t >> 16; ctx.hl = t & 0xffff; ctx.n = 0; break;
        case 0x04: case 0x0c: case 0x14: case 0x1c: case 0x24: case 0x2c: case 0x34: case 0x3c:
            t = getr(r); ctx.h = ((t & 15) + 1) & 16; ctx.n = 0; t = (t + 1) & 255; putr(r, t); ctx.z = t; break;
        case 0x3d:
            if (n == 0x20 && p[2] == 0xfd) { /* dec a / jr nz, here: a delay, not needed */
                ctx.a = 0; ctx.z = 0; pc += 2; break;
            }
            /* fall through */
        case 0x05: case 0x0d: case 0x15: case 0x1d: case 0x25: case 0x2d: case 0x35:
            t = getr(r); ctx.h = ((t & 15) - 1) & 16; ctx.n = 1; t = (t - 1) & 255; putr(r, t); ctx.z = t; break;
        case 0x06: case 0x0e: case 0x16: case 0x1e: case 0x26: case 0x2e: case 0x36: case 0x3e:
            putr(r, n); pc++; break;
        case 0x07: case 0x0f: case 0x17: case 0x1f: ctx.a = shift(r, ctx.a); ctx.z = 1; break;
        case 0x2f: ctx.a ^= 255; break;
        case 0x37: ctx.cy = 1; break;
        case 0x3f: ctx.cy ^= 1; break;
        case 0x18: t = pc + 1 + (signed char)n; pc = t & 0xffff; goto jumped;
        case 0x20: case 0x28: case 0x30: case 0x38:
            pc++;
            if (cond(op)) { pc = (pc + (signed char)n) & 0xffff; goto jumped; }
            break;
        case 0xc6: case 0xce: case 0xd6: case 0xde: case 0xe6: case 0xee: case 0xf6: case 0xfe:
            alu(r, n); pc++; break;
        case 0xc1: case 0xd1: case 0xe1:
            *rp[op >> 4 & 3] = ctx.sp[0] | ctx.sp[1] << 8; ctx.sp += 2; break;
        case 0xf1:
            t = ctx.sp[0]; ctx.a = ctx.sp[1]; ctx.sp += 2; ctx.z = ~t & 128; ctx.cy = t >> 4 & 1; break;
        case 0xc5: case 0xd5: case 0xe5:
            t = *rp[op >> 4 & 3]; *--ctx.sp = t >> 8; *--ctx.sp = t; break;
        case 0xf5: *--ctx.sp = ctx.a; *--ctx.sp = (ctx.z ? 0 : 128) | ctx.cy << 4; break;
        case 0xc3: pc = nn; goto jumped;
        case 0xc2: case 0xca: case 0xd2: case 0xda:
            pc += 2;
            if (cond(op)) { pc = nn; goto jumped; }
            break;
        case 0xc4: case 0xcc: case 0xd4: case 0xdc:
            pc += 2;
            if (!cond(op)) break;
            goto call;
        case 0xcd: pc += 2;
        call: *--ctx.sp = pc >> 8; *--ctx.sp = pc; pc = nn; goto jumped;
        case 0xc7: case 0xcf: case 0xd7: case 0xdf: case 0xe7: case 0xef: case 0xf7: case 0xff:
            *--ctx.sp = pc >> 8; *--ctx.sp = pc; pc = op & 0x38; goto jumped;
        case 0xc0: case 0xc8: case 0xd0: case 0xd8: if (!cond(op)) break; goto ret;
        case 0xd9: ctx.ime = 1; ctx.att = 1;
            /* fall through */
        case 0xc9:
        ret: pc = ctx.sp[0] | ctx.sp[1] << 8; ctx.sp += 2; goto jumped;
        case 0xe9: pc = ctx.hl; goto jumped;
        case 0xe0: gb_io_write(n, ctx.a); pc++; break;
        case 0xf0: ctx.a = gb_io_read(n); pc++; break;
        case 0xe2: gb_io_write(ctx.bc & 255, ctx.a); break;
        case 0xf2: ctx.a = gb_io_read(ctx.bc & 255); break;
        case 0xea: wb(nn, ctx.a); pc += 2; break;
        case 0xfa: ctx.a = rb(nn); pc += 2; break;
        case 0xf3: ctx.ime = 0; break;
        case 0xfb: ctx.ime = 1; ctx.att = 1; break;
        case 0x31: ctx.sp = (nn >= 0xfe00 ? ctx.hi - 0xfe00 : ctx.rd[nn >> 12] == 0 ? 0 : (u8 *)ctx.rd[nn >> 12]) + nn;
            pc += 2; break;
        case 0xf9: ctx.sp = (u8 *)ctx.rd[ctx.hl >> 12] + ctx.hl; break;
        case 0xcb:
            pc++;
            t = getr(n & 7); r = n >> 3 & 7;
            switch (n >> 6) {
            case 0: t = shift(r, t); ctx.z = t; putr(n & 7, t); break;
            case 1: ctx.z = t & 1 << r; ctx.h = 16; ctx.n = 0; break;
            case 2: putr(n & 7, t & ~(1 << r)); break;
            case 3: putr(n & 7, t | 1 << r); break;
            }
            break;
        default: /* nothing the game's RAM code uses */
            ctx.pad = pc - 1; ctx.pad2 = op;
            for (;;) ;
        }
        if (0) {
        jumped:
            if (ctx.att || (pc >= 0xc000 && dtab_ram[pc - 0xc000]))
                return pc;
        }
        if (pc < 0x8000)
            return pc;
    }
}
