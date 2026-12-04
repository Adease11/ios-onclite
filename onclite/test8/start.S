/* test1 entry: arm64 Image header, stack in the free RAM window, then C. x0 = DTB from LK. */
	.section .text.head
	.globl	_start
_start:
	b	entry
	.long	0
	.quad	0x80000			/* text_offset */
	.quad	_end - _start		/* image_size */
	.quad	0x2
	.quad	0, 0, 0
	.ascii	"ARM\x64"
	.long	0

entry:
	msr	daifset, #0xf
	ldr	x1, =0x93000000		/* stack top, inside 0x92000000.. (free RAM, see board_onclite.h) */
	mov	sp, x1
	bl	main
1:	wfi
	b	1b
	.ltorg
