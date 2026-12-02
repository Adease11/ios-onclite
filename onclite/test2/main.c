/*
 * test2 - what the Redmi 7's boot CPU can do, for choosing the XNU build.
 * Prints plain verdicts on the LK splash framebuffer (24 bpp, 2160 bytes per line, RGB):
 *   EL, 16K pages, LSE atomics, PAN, FP16, CRC32, the GIC version and its ID,
 *   plus the raw ID registers.
 * MMU off (Device memory): byte stores only. Nothing is written to storage.
 * Stays on screen ~40 s, then PSCI SYSTEM_RESET.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define FB_STRIDE	2160
#define GICD_BASE	0x0b000000UL
#define GICC_BASE	0x0b002000UL

#define SCALE		3
#define COLS		28	/* (720 - 2*16) / 24 */

static void px(uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x >= FB_W || y >= FB_H)
		return;
	volatile uint8_t *p = (volatile uint8_t *)(FB_BASE + (uint64_t)y * FB_STRIDE + x * 3);
	p[0] = r; p[1] = g; p[2] = b;
}

static void ch(uint32_t col, uint32_t row, char c, uint8_t r, uint8_t g, uint8_t b)
{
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

static uint32_t row;

static void line(const char *s, uint8_t r, uint8_t g, uint8_t b)
{
	for (uint32_t c = 0; *s && c < COLS; c++)
		ch(c, row, *s++, r, g, b);
	row++;
}

static void white(const char *s) { line(s, 0xff, 0xff, 0xff); }

static void verdict(const char *label, int yes)
{
	char buf[COLS + 1];
	uint32_t i = 0;
	while (*label && i < COLS - 4)
		buf[i++] = *label++;
	while (i < COLS - 4)
		buf[i++] = ' ';
	const char *v = yes ? " OUI" : " NON";
	for (int k = 0; k < 4; k++)
		buf[i++] = v[k];
	buf[i] = 0;
	if (yes)
		line(buf, 0x40, 0xff, 0x40);
	else
		line(buf, 0xff, 0x50, 0x50);
}

static void hexline(const char *label, uint64_t v)
{
	char buf[COLS + 1];
	uint32_t i = 0;
	while (*label && i < 10)
		buf[i++] = *label++;
	while (i < 10)
		buf[i++] = ' ';
	for (int k = 0; k < 16; k++) {
		uint32_t d = (v >> (60 - 4 * k)) & 0xf;
		buf[i++] = d < 10 ? '0' + d : 'A' + d - 10;
	}
	buf[i] = 0;
	line(buf, 0xff, 0xff, 0x60);
}

#define MRS(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })

void main(uint64_t dtb)
{
	(void)dtb;
	uint64_t midr = MRS("midr_el1"), mpidr = MRS("mpidr_el1"), el = (MRS("CurrentEL") >> 2) & 3;
	uint64_t mmfr0 = MRS("id_aa64mmfr0_el1"), mmfr1 = MRS("id_aa64mmfr1_el1");
	uint64_t isar0 = MRS("id_aa64isar0_el1"), pfr0 = MRS("id_aa64pfr0_el1");
	uint64_t cntfrq = MRS("cntfrq_el0");

	/* clear the splash to black */
	for (uint64_t o = 0; o < (uint64_t)FB_H * FB_STRIDE; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;

	row = 0;
	white("REDMI 7 - TEST2 CPU");
	row++;
	{
		char e[] = "EXCEPTION LEVEL: EL?";
		e[19] = '0' + (char)el;
		line(e, el == 1 ? 0x40 : 0xff, 0xff, 0x40);
	}
	verdict("PAGES 16K", ((mmfr0 >> 20) & 0xf) == 1);
	verdict("PAGES 4K", ((mmfr0 >> 28) & 0xf) == 0);
	verdict("ATOMIQUES LSE", ((isar0 >> 20) & 0xf) >= 2);
	verdict("PAN (V8.1)", ((mmfr1 >> 20) & 0xf) >= 1);
	verdict("CRC32", ((isar0 >> 16) & 0xf) >= 1);
	verdict("AES", ((isar0 >> 4) & 0xf) >= 1);
	verdict("FP16 (V8.2)", ((pfr0 >> 16) & 0xf) == 1);
	verdict("GIC SYSREG (V3)", ((pfr0 >> 24) & 0xf) >= 1);
	{
		/* the GICv2 distributor: GICD_IIDR at +0x8, GICD_TYPER at +0x4. Only read on EL1/EL2. */
		uint32_t iidr = *(volatile uint32_t *)(GICD_BASE + 0x8);
		uint32_t typer = *(volatile uint32_t *)(GICD_BASE + 0x4);
		uint32_t giccid = *(volatile uint32_t *)(GICC_BASE + 0xfc);	/* GICC_IIDR */
		verdict("GICD REPOND", iidr != 0 && iidr != 0xffffffff);
		row++;
		hexline("GICD_IIDR", iidr);
		hexline("GICD_TYPER", typer);
		hexline("GICC_IIDR", giccid);
	}
	hexline("MIDR", midr);
	hexline("MPIDR", mpidr);
	hexline("MMFR0", mmfr0);
	hexline("MMFR1", mmfr1);
	hexline("ISAR0", isar0);
	hexline("PFR0", pfr0);
	hexline("CNTFRQ", cntfrq);
	row++;
	white("REDEMARRAGE DANS 40 S");
	__asm__ volatile("dsb sy");

	uint64_t t0 = MRS("cntpct_el0"), t;
	do { t = MRS("cntpct_el0"); } while (t - t0 < 19200000ULL * 40);

	*(volatile uint32_t *)0x0860065cUL = 0x77665500;
	register uint64_t x0 __asm__("x0") = 0x84000009;	/* PSCI SYSTEM_RESET */
	__asm__ volatile("smc #0" : "+r"(x0) :: "x1", "x2", "x3", "memory");
	*(volatile uint32_t *)0x004ab000UL = 0;
	for (;;)
		__asm__ volatile("wfi");
}
