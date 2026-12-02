/*
 * test4 - switch the LK splash from 24 bpp to 32 bpp (what XNU's framebuffer console and
 * ios-sweet's loader expect: a8r8g8b8, little endian = bytes B,G,R,A).
 *
 * MDSS MDP at 0x01a00000 (msm8953-mdss.dtsi): SSPP VIG0 +0x5000, RGB0 +0x15000, RGB1 +0x17000,
 * DMA0 +0x25000; CTL0..2 +0x2000/+0x2200/+0x2400.
 * SSPP registers: SRC_SIZE 0x00, SRC0_ADDR 0x14, SRC_YSTRIDE0 0x24, SRC_FORMAT 0x30,
 * SRC_UNPACK_PATTERN 0x34. CTL_FLUSH 0x18 (VIG0 bit0, RGB0 bit3, RGB1 bit4, DMA0 bit11).
 *
 * Phase 1 (24 bpp, 15 s): dump the pipes and the CTLs.
 * Phase 2: on the pipe that scans 0x90001000, keep the byte order and add a 4th byte:
 *   SRC_FORMAT bpp field [10:9] 2->3, unpack count [13:12] 2->3, alpha bpc [7:6] = 3 (alpha off),
 *   UNPACK element 3 = 3 (alpha), YSTRIDE0 = 720*4; flush every CTL with that pipe's bit.
 *   Then draw in 32 bpp. Readable text in phase 2 = 32 bpp works.
 * Nothing is written to storage. Then PSCI SYSTEM_RESET.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define MDP		0x01a00000UL
#define SCALE		3
#define COLS		28

static uint32_t bpp = 3, stride = FB_W * 3, row;

static inline uint32_t rd(uint64_t a) { return *(volatile uint32_t *)a; }
static inline void wr(uint64_t a, uint32_t v) { *(volatile uint32_t *)a = v; }

static void px(uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x >= FB_W || y >= FB_H)
		return;
	volatile uint8_t *p = (volatile uint8_t *)(FB_BASE + (uint64_t)y * stride + x * bpp);
	p[0] = b; p[1] = g; p[2] = r;
	if (bpp == 4)
		p[3] = 0xff;
}

static void line(const char *s, uint8_t r, uint8_t g, uint8_t b)
{
	for (uint32_t col = 0; *s && col < COLS; col++) {
		char c = *s++;
		if (c < 0x20 || c > 0x7e)
			c = '?';
		const unsigned char *gl = font8x16[c - 0x20];
		for (uint32_t gy = 0; gy < 16; gy++)
			for (uint32_t gx = 0; gx < 8; gx++) {
				int on = gl[gy] & (0x80 >> gx);
				for (uint32_t sy = 0; sy < SCALE; sy++)
					for (uint32_t sx = 0; sx < SCALE; sx++)
						px(16 + (col * 8 + gx) * SCALE + sx, 16 + (row * 16 + gy) * SCALE + sy,
						   on ? r : 0, on ? g : 0, on ? b : 0);
			}
	}
	row++;
}

static void hexline(const char *label, uint32_t v)
{
	char b[COLS + 1];
	uint32_t i = 0;
	while (*label && i < 12)
		b[i++] = *label++;
	while (i < 12)
		b[i++] = ' ';
	for (int k = 0; k < 8; k++) {
		uint32_t d = (v >> (28 - 4 * k)) & 0xf;
		b[i++] = d < 10 ? '0' + d : 'A' + d - 10;
	}
	b[i] = 0;
	line(b, 0x60, 0xff, 0xff);
}

static void clear(void)
{
	for (uint64_t o = 0; o < (uint64_t)FB_W * FB_H * 4; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;
	row = 0;
}

#define MRS(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
static void wait_s(uint64_t s)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (MRS("cntpct_el0") - t0 < 19200000ULL * s)
		;
}

void main(uint64_t dtb)
{
	(void)dtb;
	/* pipe offsets, names and CTL flush bits, built at runtime (no pointer tables in data) */
	uint64_t off[4];
	uint32_t bit[4];
	off[0] = 0x5000;  bit[0] = 1u << 0;	/* VIG0 */
	off[1] = 0x15000; bit[1] = 1u << 3;	/* RGB0 */
	off[2] = 0x17000; bit[2] = 1u << 4;	/* RGB1 */
	off[3] = 0x25000; bit[3] = 1u << 11;	/* DMA0 */
	char name[5] = "P0  ";

	clear();
	line("TEST4 - ECRAN 24 BITS", 0xff, 0xff, 0xff);
	int found = -1;
	for (int i = 0; i < 4; i++) {
		uint64_t s = MDP + off[i];
		uint32_t addr = rd(s + 0x14);
		name[1] = '0' + (char)i;
		line(name, 0xff, 0xff, 0x60);
		hexline(" ADDR", addr);
		hexline(" FORMAT", rd(s + 0x30));
		hexline(" UNPACK", rd(s + 0x34));
		hexline(" STRIDE", rd(s + 0x24));
		hexline(" SIZE", rd(s + 0x00));
		if (addr == (uint32_t)FB_BASE && found < 0)
			found = i;
	}
	for (int c = 0; c < 3; c++) {
		char n[] = "CTL0 FLUSH";
		n[3] = '0' + (char)c;
		hexline(n, rd(MDP + 0x2000 + c * 0x200 + 0x18));
	}
	if (found < 0) {
		line("AUCUN PIPE SUR 90001000", 0xff, 0x40, 0x40);
		wait_s(40);
		goto out;
	}
	{
		char b[] = "PIPE ECRAN: P?";
		b[13] = '0' + (char)found;
		line(b, 0x40, 0xff, 0x40);
	}
	line("BASCULE 32 BITS DANS 15S", 0xff, 0xff, 0xff);
	wait_s(15);

	{
		uint64_t s = MDP + off[found];
		uint32_t fmt = rd(s + 0x30), unpack = rd(s + 0x34);
		uint32_t nfmt = (fmt & ~((3u << 9) | (3u << 12) | (3u << 6) | (1u << 8))) | (3u << 9) | (3u << 12) | (3u << 6);
		uint32_t nunpack = (unpack & 0x00ffffffu) | (3u << 24);

		/* black in the new layout first, then switch the pipe */
		bpp = 4;
		stride = FB_W * 4;
		clear();
		wr(s + 0x24, FB_W * 4);
		wr(s + 0x30, nfmt);
		wr(s + 0x34, nunpack);
		__asm__ volatile("dsb sy");
		for (int c = 0; c < 3; c++)
			wr(MDP + 0x2000 + c * 0x200 + 0x18, bit[found]);
		__asm__ volatile("dsb sy");

		line("TEST4 - ECRAN 32 BITS", 0xff, 0xff, 0xff);
		line("SI CE TEXTE EST NET:", 0x40, 0xff, 0x40);
		line("32 BITS OK", 0x40, 0xff, 0x40);
		row++;
		hexline("OLD FORMAT", fmt);
		hexline("NEW FORMAT", nfmt);
		hexline("OLD UNPACK", unpack);
		hexline("NEW UNPACK", nunpack);
		hexline("READ FMT", rd(s + 0x30));
		hexline("READ STRIDE", rd(s + 0x24));
		row++;
		line("ROUGE", 0xff, 0x00, 0x00);
		line("VERT", 0x00, 0xff, 0x00);
		line("BLEU", 0x00, 0x00, 0xff);
		row++;
		line("REDEMARRAGE DANS 40 S", 0xff, 0xff, 0xff);
		wait_s(40);
	}
out:
	*(volatile uint32_t *)0x0860065cUL = 0x77665500;
	{
		register uint64_t x0 __asm__("x0") = 0x84000009;
		__asm__ volatile("smc #0" : "+r"(x0) :: "x1", "x2", "x3", "memory");
	}
	*(volatile uint32_t *)0x004ab000UL = 0;
	for (;;)
		__asm__ volatile("wfi");
}
