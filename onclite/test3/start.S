/* test3 entry: arm64 Image header; boot (Silver) core -> main(), woken Gold cores -> gold_main(). */
	.section .text.head
	.globl	_start
_start:
	b	entry
	.long	0
	.quad	0x80000
	.quad	_end - _start
	.quad	0x2
	.quad	0, 0, 0
	.ascii	"ARM\x64"
	.long	0

entry:
	msr	daifset, #0xf
	ldr	x1, =0x93000000		/* boot core stack */
	mov	sp, x1
	bl	main
1:	wfi
	b	1b

/* PSCI CPU_ON entry point: physical address, MMU off. x0 = context id = slot (0..3). */
	.globl	gold_entry
gold_entry:
	msr	daifset, #0xf
	ldr	x1, =0x92800000		/* 64 KiB stack per slot below 0x92800000 */
	lsl	x2, x0, #16
	sub	x1, x1, x2
	mov	sp, x1
	bl	gold_main
2:	wfi
	b	2b
	.ltorg
