/*
 * test3 - wake the four Gold cores (MPIDR 0x100..0x103) with PSCI CPU_ON and ask each:
 * its MIDR, its ID_AA64MMFR0 (16K pages?) and its exception level.
 * Each Gold core writes a mailbox in free RAM (0x92f00000); the boot core prints the results.
 * Framebuffer: LK splash, 24 bpp, 2160 bytes/line, byte order B,G,R (test2).
 * MMU and caches off on every core (Device memory), so the mailbox is coherent.
 * Nothing is written to storage. ~45 s on screen, then PSCI SYSTEM_RESET.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define FB_STRIDE	2160
#define MBOX		0x92f00000UL
#define MAGIC		0x474f4c44UL	/* 'GOLD' */
#define SCALE		3
#define COLS		28

struct mbox { volatile uint64_t magic, midr, mpidr, mmfr0, el, isar0; };

extern char gold_entry[];

static void px(uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x >= FB_W || y >= FB_H)
		return;
	volatile uint8_t *p = (volatile uint8_t *)(FB_BASE + (uint64_t)y * FB_STRIDE + x * 3);
	p[0] = b; p[1] = g; p[2] = r;	/* BGR */
}

static uint32_t row;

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

static void put_hex(char *p, uint64_t v, int digits)
{
	for (int k = 0; k < digits; k++) {
		uint32_t d = (v >> (4 * (digits - 1 - k))) & 0xf;
		p[k] = d < 10 ? '0' + d : 'A' + d - 10;
	}
}

#define MRS(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })

static int64_t psci(uint64_t fn, uint64_t a1, uint64_t a2, uint64_t a3)
{
	register uint64_t x0 __asm__("x0") = fn;
	register uint64_t x1 __asm__("x1") = a1;
	register uint64_t x2 __asm__("x2") = a2;
	register uint64_t x3 __asm__("x3") = a3;
	__asm__ volatile("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) :: "memory");
	return (int64_t)x0;
}

/* runs on each woken Gold core, x0 = slot */
void gold_main(uint64_t slot)
{
	struct mbox *m = (struct mbox *)(MBOX + slot * 0x100);
	m->midr = MRS("midr_el1");
	m->mpidr = MRS("mpidr_el1");
	m->mmfr0 = MRS("id_aa64mmfr0_el1");
	m->isar0 = MRS("id_aa64isar0_el1");
	m->el = (MRS("CurrentEL") >> 2) & 3;
	__asm__ volatile("dsb sy");
	m->magic = MAGIC;
	__asm__ volatile("dsb sy; sev");
	for (;;)
		__asm__ volatile("wfi");
}

static void wait_ticks(uint64_t n)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (MRS("cntpct_el0") - t0 < n)
		;
}

void main(uint64_t dtb)
{
	(void)dtb;
	for (uint64_t o = 0; o < (uint64_t)FB_H * FB_STRIDE; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;
	for (uint64_t o = 0; o < 0x400; o += 8)
		*(volatile uint64_t *)(MBOX + o) = 0;

	row = 0;
	line("REDMI 7 - TEST3 GOLD", 0xff, 0xff, 0xff);
	{
		char b[] = "PSCI VERSION ????????";
		put_hex(b + 13, (uint64_t)psci(0x84000000, 0, 0, 0), 8);
		line(b, 0xff, 0xff, 0xff);
	}
	row++;

	int gold16 = 0, alive = 0;
	for (uint64_t slot = 0; slot < 4; slot++) {
		uint64_t target = 0x100 + slot;
		int64_t r = psci(0xc4000003, target, (uint64_t)gold_entry, slot);	/* CPU_ON (64-bit) */
		struct mbox *m = (struct mbox *)(MBOX + slot * 0x100);
		uint64_t t0 = MRS("cntpct_el0");
		while (m->magic != MAGIC && MRS("cntpct_el0") - t0 < 19200000ULL)	/* 1 s */
			;
		char b[COLS + 1];
		for (int i = 0; i < COLS; i++) b[i] = ' ';
		b[COLS] = 0;
		b[0] = 'C'; b[1] = 'P'; b[2] = 'U'; put_hex(b + 4, target, 3);
		if (m->magic != MAGIC) {
			const char *s = "PAS DE REPONSE";
			for (int i = 0; s[i]; i++) b[9 + i] = s[i];
			line(b, 0xff, 0x40, 0x40);
			b[0] = ' '; b[1] = 'P'; b[2] = 'S'; b[3] = 'C'; b[4] = 'I';
			for (int i = 5; i < COLS; i++) b[i] = ' ';
			put_hex(b + 6, (uint64_t)r, 16);
			line(b, 0xff, 0x40, 0x40);
			continue;
		}
		alive++;
		int has16 = ((m->mmfr0 >> 20) & 0xf) == 1;
		gold16 += has16;
		/* CPU100 EL1 16K OUI */
		const char *v = has16 ? "16K OUI" : "16K NON";
		b[9] = 'E'; b[10] = 'L'; b[11] = '0' + (char)m->el;
		for (int i = 0; v[i]; i++) b[14 + i] = v[i];
		line(b, has16 ? 0x40 : 0xff, has16 ? 0xff : 0x40, 0x40);
		char c[COLS + 1];
		for (int i = 0; i < COLS; i++) c[i] = ' ';
		c[COLS] = 0;
		c[1] = 'M'; c[2] = 'I'; c[3] = 'D'; c[4] = 'R';
		put_hex(c + 6, m->midr, 8);
		c[15] = 'M'; c[16] = 'M'; c[17] = '0';
		put_hex(c + 19, m->mmfr0, 6);
		line(c, 0x40, 0xff, 0xff);
	}
	row++;
	{
		char b[] = "GOLD REVEILLES: ?  16K: ?";
		b[16] = '0' + (char)alive;
		b[24] = '0' + (char)gold16;
		line(b, 0xff, 0xff, 0xff);
	}
	row++;
	line("REDEMARRAGE DANS 45 S", 0xff, 0xff, 0xff);
	__asm__ volatile("dsb sy");
	wait_ticks(19200000ULL * 45);

	*(volatile uint32_t *)0x0860065cUL = 0x77665500;
	psci(0x84000009, 0, 0, 0);	/* SYSTEM_RESET */
	*(volatile uint32_t *)0x004ab000UL = 0;
	for (;;)
		__asm__ volatile("wfi");
}
