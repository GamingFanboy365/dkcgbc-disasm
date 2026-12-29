OUTPUT_ARCH(arm)
ENTRY(_start)
/* The BIOS keeps 0x03007fa0-0x03007fff. Its calls use the first stack, as set by
 * itself at power-on; interrupts the second, and all else the third, which ends where the Game Boy's memory does. */
__svc_stack = 0x03007fe0;
__irq_stack = 0x03007fa0;
__sys_stack = 0x03007c80;
MEMORY {
	rom (rx) : ORIGIN = 0x08000000, LENGTH = 32M
	iwram (rwx) : ORIGIN = 0x03000000, LENGTH = 0x7e00
	ewram (rw) : ORIGIN = 0x02000000, LENGTH = 256K
}
SECTIONS {
	.text : { KEEP(*(.crt0)) *(.text .text.*) *(.glue_7 .glue_7t .vfp11_veneer .v4_bx) *(.rodata .rodata.*) . = ALIGN(4); } > rom
	__iwram_lma = LOADADDR(.iwram);
	.iwram : { __iwram_start = .; *(.iwram.text) *(.iwram.data) *(.data .data.*) . = ALIGN(4); __iwram_end = .; } > iwram AT> rom
	.bss (NOLOAD) : { . = ALIGN(4); __bss_start = .;
		*(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; } > iwram
	/* the Game Boy's $C000-$CFFF with ctx right after it, at a fixed place for debugging */
	.gb 0x03006000 (NOLOAD) : { wram0 = .; . += 0x1000; ctx = .; . += 0x400; } > iwram
	.sbss (NOLOAD) : { __sbss_start = .; *(.sbss) . = ALIGN(4); __sbss_end = .; } > ewram
	rom_end = __iwram_lma + SIZEOF(.iwram);
	/DISCARD/ : { *(.comment) *(.ARM.attributes) *(.ARM.exidx*) }
}
ASSERT(__bss_end <= 0x03006000, "variables in IWRAM run into the Game Boy's memory")
ASSERT(ADDR(.gb) + SIZEOF(.gb) + 0x600 <= __sys_stack, "less than 1.5 KB of IWRAM left for the stack")
ASSERT(__sbss_end <= 0x02040000, "EWRAM is full")
