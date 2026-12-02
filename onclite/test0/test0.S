/*
 * test0 - first "own code runs" test for the Redmi 7 (onclite).
 * Started by LK as an arm64 Linux Image (MMU off, x0 = DTB).
 * 1. fills the LK splash framebuffer with white (works for 16/24/32 bpp),
 * 2. waits ~6 s on the generic timer,
 * 3. sets IMEM restart_reason = "bootloader" and resets through PSCI SYSTEM_RESET,
 *    falling back to PS_HOLD. The phone should come back in fastboot by itself.
 * Nothing is written to storage.
 */
#define FB_BASE		0x90001000
#define FB_SIZE		0x013ff000
#define IMEM_RR		0x0860065c
#define RR_BOOTLOADER	0x77665500
#define PSHOLD		0x004ab000
#define DELAY_TICKS	(19200000 * 6)

	.section .text
	.globl	_start
_start:
	b	entry			/* code0 */
	.long	0			/* code1 */
	.quad	0x80000			/* text_offset */
	.quad	_end - _start		/* image_size */
	.quad	0x2			/* flags: LE, 4K pages, placed anywhere-ish */
	.quad	0, 0, 0			/* res2..res4 */
	.ascii	"ARM\x64"		/* magic */
	.long	0			/* res5 */

entry:
	msr	daifset, #0xf
	/* fill the framebuffer with 0xff bytes */
	ldr	x1, =FB_BASE
	ldr	x2, =FB_SIZE
	add	x2, x1, x2
	mov	x3, #-1
1:	stp	x3, x3, [x1], #16
	cmp	x1, x2
	b.lo	1b
	dsb	sy

	/* wait */
	mrs	x4, cntpct_el0
	ldr	x5, =DELAY_TICKS
	add	x5, x4, x5
2:	mrs	x4, cntpct_el0
	cmp	x4, x5
	b.lo	2b

	/* reboot into fastboot */
	ldr	x1, =IMEM_RR
	ldr	w2, =RR_BOOTLOADER
	str	w2, [x1]
	dsb	sy
	ldr	x0, =0x84000009		/* PSCI SYSTEM_RESET */
	smc	#0
	ldr	x1, =PSHOLD		/* fallback */
	str	wzr, [x1]
	dsb	sy
3:	wfi
	b	3b

	.ltorg
	.balign	16
_end:
