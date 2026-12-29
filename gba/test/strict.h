/* Watch a GBA program for accesses that mGBA lets pass and a real GBA does not.
 * strict_watch(core) after the last reset, strict_report(core) at the end. */
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/arm/arm.h>
static struct GBA *sg;
static struct ARMMemory sm;                      /* mGBA's own functions */
static long stotal;
static struct { const char *what; long n; uint32_t pc, at; } sbad[] = {
	{"8-bit write to video memory"}, {"save memory not read by the byte"}, {"unaligned read"},
	{"unaligned write"}, {"write to the ROM"}, {"read outside any memory"}, {"sprite memory written while a line is drawn"},
};
static void shit(int k, uint32_t a) { if (!sbad[k].n++) { sbad[k].pc = sg->cpu->gprs[15]; sbad[k].at = a; } }
static void scheck(uint32_t a, int size, int write)
{
	unsigned r = a >> 24;
	stotal++;
	if (a & (size - 1)) shit(write ? 3 : 2, a);
	if (size > 1 && (r == 0xe || r == 0xf)) shit(1, a);
	if (write && size == 1 && r >= 5 && r <= 7) shit(0, a);
	if (write && r >= 8 && r < 0xe) shit(4, a);
	if (!write && (r == 1 || r > 0xf || (r == 0 && a >= 0x4000))) shit(5, a);
	/* only in a blank picture, between frames, or between lines with bit 5 of DISPCNT */
	if (write && r == 7 && !(sg->memory.io[0] & 0x80) && sg->memory.io[3] < 160 && !((sg->memory.io[2] & 2) && (sg->memory.io[0] & 0x20))) shit(6, a);
}
static uint32_t sl32(struct ARMCore *c, uint32_t a, int *w) { scheck(a, 4, 0); return sm.load32(c, a, w); }
static uint32_t sl16(struct ARMCore *c, uint32_t a, int *w) { scheck(a, 2, 0); return sm.load16(c, a, w); }
static uint32_t sl8(struct ARMCore *c, uint32_t a, int *w) { scheck(a, 1, 0); return sm.load8(c, a, w); }
static void ss32(struct ARMCore *c, uint32_t a, int32_t v, int *w) { scheck(a, 4, 1); sm.store32(c, a, v, w); }
static void ss16(struct ARMCore *c, uint32_t a, int16_t v, int *w) { scheck(a, 2, 1); sm.store16(c, a, v, w); }
static void ss8(struct ARMCore *c, uint32_t a, int8_t v, int *w) { scheck(a, 1, 1); sm.store8(c, a, v, w); }
static uint32_t slm(struct ARMCore *c, uint32_t a, int m, enum LSMDirection d, int *w) { scheck(a, 4, 0); return sm.loadMultiple(c, a, m, d, w); }
static uint32_t ssm(struct ARMCore *c, uint32_t a, int m, enum LSMDirection d, int *w) { scheck(a, 4, 1); return sm.storeMultiple(c, a, m, d, w); }
static void strict_watch(struct mCore *k)
{
	struct ARMMemory *m;
	sg = k->board;
	m = &sg->cpu->memory;
	sm = *m;
	m->load32 = sl32; m->load16 = sl16; m->load8 = sl8; m->loadMultiple = slm;
	m->store32 = ss32; m->store16 = ss16; m->store8 = ss8; m->storeMultiple = ssm;
}
static void strict_report(void)
{
	int n = 0;
	printf("%ld memory accesses:", stotal);
	for (unsigned i = 0; i < sizeof sbad / sizeof *sbad; i++)
		if (sbad[i].n) { n++; printf(" %s: %ld times, first by %08x at %08x;", sbad[i].what, sbad[i].n, sbad[i].pc, sbad[i].at); }
	puts(n ? "" : " none that a real GBA forbids");
}
