@ Start-up, and the way from one piece of translated code to the next.
	.syntax unified
	.cpu arm7tdmi
	.arm

	.equ DTAB, 0x80
	.equ ATT, 0x90
	.equ IME, 0x94
	.equ IFL, 0x98
	.equ IE, 0x9c
	.equ REGS, 0xa4

	.section .crt0, "ax"
	.global _start
_start:
	b start
	.space 156              @ the boot logo: tools/header.py
	.ascii "DKCGBC GBA\0\0"
	.ascii "ZDKE01"
	.byte 0x96, 0, 0
	.space 7
	.byte 0, 0
	.hword 0
start:
	mov r0, #0x04000000     @ nothing is as expected yet: see src/reset.c
	str r0, [r0, #0x208]    @ (bit 0 is clear) no interrupts
	mov r0, #0xd2           @ interrupts off in the CPU too
	msr cpsr_c, r0
	ldr sp, =__irq_stack
	mov r0, #0xd3
	msr cpsr_c, r0
	ldr sp, =__svc_stack    @ for the BIOS's own calls
	mov r0, #0xdf
	msr cpsr_c, r0
	ldr sp, =__sys_stack
	ldr r0, =0x04000204
	mov r1, #3              @ slow ROM timing for now
	strh r1, [r0]
	ldr r0, =hardware_reset
	mov lr, pc
	bx r0
	ldr r0, =__iwram_lma
	ldr r1, =__iwram_start
	ldr r2, =__iwram_end
1:	cmp r1, r2
	ldrlo r3, [r0], #4
	strlo r3, [r1], #4
	blo 1b
	ldr r1, =__bss_start
	ldr r2, =__bss_end
	mov r3, #0
2:	cmp r1, r2
	strlo r3, [r1], #4
	blo 2b
	ldr r1, =wram0
	add r2, r1, #0x1400
4:	str r3, [r1], #4
	cmp r1, r2
	blo 4b
	ldr r1, =__sbss_start
	ldr r2, =__sbss_end
3:	cmp r1, r2
	strlo r3, [r1], #4
	blo 3b
	ldr r0, =cart_speed
	mov lr, pc
	bx r0
	mov r0, #0x1f           @ gba_init turns interrupts on when all is ready
	msr cpsr_c, r0
	ldr r0, =gba_init
	mov lr, pc
	bx r0
	ldr r11, =ctx
	mov r4, #0x11           @ a = $11: a Game Boy Color
	mov r5, #0
	mov r6, #0
	mov r7, #0
	mov r8, #0
	mov r9, #0
	ldr r10, =ctx + 0x3fe   @ sp = $FFFE
	mov r0, #0x100
	ldr pc, =gb_dispatch
	.pool

	.section .iwram.text, "ax"
	.arm
	.align 2
	.global gb_ret, gb_dispatch, gb_reti, gb_halt, gb_irq, gb_untranslated
gb_reti:
	mov r0, #1
	str r0, [r11, #IME]
	str r0, [r11, #ATT]
gb_ret:
	ldrb r0, [r10], #1
	ldrb r1, [r10], #1
	orr r0, r0, r1, lsl #8
gb_check:
	ldr r1, [r11, #ATT]
	cmp r1, #0
	bne gb_irq
gb_dispatch:                    @ go on at the Game Boy address r0
	.ifdef TRACE            @ the last 4096 addresses and banks, at $02030000
	ldr r1, =0x02034000
	ldr r2, [r1]
	add r3, r2, #4
	bic r3, r3, #0x4000
	str r3, [r1]
	sub r1, r1, #0x4000
	ldr r3, [r11, #0xf4]
	orr r3, r0, r3, lsl #16
	str r3, [r1, r2]
	.endif
	mov r1, r0, lsr #14
	add r1, r11, r1, lsl #2
	ldr r1, [r1, #DTAB]
	mov r2, r0, lsl #18
	ldr r3, [r1, r2, lsr #16]
	cmp r3, #0
	bxne r3
gb_untranslated:                @ other code in RAM
	mov r1, r0, lsr #12
	ldr r2, [r11, r1, lsl #2]
	cmp r1, #0xc
	bne 1f
	ldrb r1, [r2, r0]!      @ jp nn, as in the interrupt trampolines
	cmp r1, #0xc3
	bne 1f
	ldrb r0, [r2, #1]
	ldrb r1, [r2, #2]
	orr r0, r0, r1, lsl #8
	b gb_dispatch
1:	add r1, r11, #REGS
	stmia r1, {r4-r10}
	bl gb_interpret
	add r1, r11, #REGS
	ldmia r1, {r4-r10}
	b gb_check

gb_irq:                         @ r0 = where to go on
	mov r1, #0
	str r1, [r11, #ATT]
	ldr r1, [r11, #IME]
	cmp r1, #0
	beq gb_dispatch
	ldr r1, [r11, #IFL]
	ldr r2, [r11, #IE]
	ands r1, r1, r2
	beq gb_dispatch
	mov r3, r0, lsr #8
	strb r3, [r10, #-1]!
	strb r0, [r10, #-1]!
	mov r0, #0x40
	mov r2, #1
2:	tst r1, r2
	addeq r0, r0, #8
	moveq r2, r2, lsl #1
	beq 2b
	mov r1, #0
	str r1, [r11, #IME]
	mov r12, #0x04000000    @ the GBA's own interrupts also change IF
	str r1, [r12, #0x208]
	ldr r3, [r11, #IFL]
	bic r3, r3, r2
	str r3, [r11, #IFL]
	mov r1, #1
	str r1, [r12, #0x208]
	b gb_dispatch

@ The BIOS's IntrWait: it returns at once if an interrupt came since the last
@ time (irq in src/gb.c sets the BIOS's flags), so none is missed between the
@ test here and the halt. Halt with IME off would do on hardware, but some
@ emulators (VisualBoyAdvance, Mednafen) never wake up from that.
gb_halt:                        @ r0 = where to go on
	ldr r1, [r11, #IFL]
	ldr r2, [r11, #IE]
	tst r1, r2
	bne gb_irq
	stmfd sp!, {r0, r11, r12}
	mov r0, #0
	mov r1, #7
	swi 0x040000
	ldmfd sp!, {r0, r11, r12}
	b gb_halt

	.pool

	.text
	.arm
	.global gb_daa, gb_sp_to_host, gb_host_to_sp, gb_store_sp, gb_stop
gb_daa:                         @ r0 = a, r1 = carry -> r0 = a | carry << 8
	ldr r2, [r11, #0xc8]
	ldr r3, [r11, #0xcc]
	cmp r2, #0
	bne 1f
	cmp r1, #0
	cmpeq r0, #0x99
	movls r1, #0
	movhi r1, #1
	and r2, r0, #15
	cmp r3, #0
	bne 2f
	cmp r2, #9
	bls 3f
2:	add r0, r0, #6
3:	cmp r1, #0
	addne r0, r0, #0x60
	b 4f
1:	cmp r3, #0
	subne r0, r0, #6
	cmp r1, #0
	subne r0, r0, #0x60
4:	and r0, r0, #255
	orr r0, r0, r1, lsl #8
	bx lr

gb_sp_to_host:                  @ r0 = Game Boy sp -> pointer
	cmp r0, #0xfe00
	addhs r1, r11, #0x200
	subhs r1, r1, #0xfe00
	addhs r0, r1, r0
	bxhs lr
	sub r0, r0, #0xc000
	cmp r0, #0x1000
	sublo r1, r11, #0x1000
	addlo r0, r1, r0
	bxlo lr
	ldr r1, [r11, #0xa0]
	sub r0, r0, #0x1000
	add r0, r1, r0
	bx lr

gb_host_to_sp:                  @ r0 = pointer -> Game Boy sp
	sub r0, r0, r11
	adds r0, r0, #0x1000
	bmi 5f
	cmp r0, #0x1200
	addlo r0, r0, #0xc000
	addhs r0, r0, #0xe000   @ $1200 -> $FE00
	addhs r0, r0, #0x0c00
	bx lr
5:	ldr r1, [r11, #0xa0]
	sub r0, r0, #0x1000
	add r0, r0, r11
	sub r0, r0, r1
	add r0, r0, #0xd000
	bx lr

gb_store_sp:                    @ [r0] = sp, r1 = pointer
	stmfd sp!, {r0, lr}
	mov r0, r1
	bl gb_host_to_sp
	ldmfd sp!, {r1, lr}
	mov r2, r1, lsr #12
	add r2, r11, r2, lsl #2
	ldr r2, [r2]            @ the table for reading: the one for writing has no $F000 (this is for RAM only)
	strb r0, [r2, r1]!
	mov r0, r0, lsr #8
	strb r0, [r2, #1]
	bx lr

gb_stop:
	ldrb r0, [r11, #0xfa]
	tst r0, #1
	eorne r0, r0, #0x81
	strb r0, [r11, #0xfa]
	bx lr

	.section .rodata
	.align 2
	.global rom
rom:
	.incbin ROMFILE
