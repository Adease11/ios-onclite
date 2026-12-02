/*
 * test1 - text on the LK splash framebuffer of the Redmi 7, three guesses of its layout.
 *
 * LK's framebuffer format is not known yet (Linux's fb0 is 32 bpp / 2944 bytes per line,
 * but LK may use RGB888). The same lines are drawn three times, each band assuming one layout,
 * in byte ranges that do not overlap. The band that is readable gives the layout:
 *   band A: 24 bpp, 2160 bytes per line   (top)
 *   band B: 32 bpp, 2880 bytes per line   (middle)
 *   band C: 32 bpp, 2944 bytes per line   (bottom)
 * Each band also has three color bars, drawn as bytes (FF,00,00) (00,FF,00) (00,00,FF):
 * the colors seen tell the byte order (RGB or BGR).
 *
 * MMU is off: all accesses are Device memory, so byte stores only (no unaligned access).
 * Nothing is written to storage. After ~25 s: PSCI SYSTEM_RESET.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_SIZE		0x013ff000UL
#define FB_W		720
#define FB_H		1520

struct fb { uint32_t bpp, stride, y0; };

static inline void put_px(const struct fb *f, uint32_t x, uint32_t y, uint8_t b0, uint8_t b1, uint8_t b2)
{
	uint64_t off = (uint64_t)(f->y0 + y) * f->stride + (uint64_t)x * (f->bpp / 8);
	if (off + 4 > FB_SIZE)
		return;
	volatile uint8_t *p = (volatile uint8_t *)(FB_BASE + off);
	p[0] = b0; p[1] = b1; p[2] = b2;
	if (f->bpp == 32)
		p[3] = 0xff;
}

#define SCALE 3
static void put_char(const struct fb *f, uint32_t col, uint32_t row, char ch)
{
	if (ch < 0x20 || ch > 0x7e)
		ch = '?';
	const unsigned char *g = font8x16[ch - 0x20];
	for (uint32_t gy = 0; gy < 16; gy++)
		for (uint32_t gx = 0; gx < 8; gx++) {
			uint8_t v = (g[gy] & (0x80 >> gx)) ? 0xff : 0x00;
			for (uint32_t sy = 0; sy < SCALE; sy++)
				for (uint32_t sx = 0; sx < SCALE; sx++)
					put_px(f, 16 + (col * 8 + gx) * SCALE + sx, 8 + (row * 16 + gy) * SCALE + sy, v, v, v);
		}
}

static void put_str(const struct fb *f, uint32_t row, const char *s)
{
	for (uint32_t c = 0; *s && c < 28; c++)
		put_char(f, c, row, *s++);
}

static void hex(char *out, uint64_t v)
{
	for (int i = 0; i < 16; i++) {
		uint32_t d = (v >> (60 - 4 * i)) & 0xf;
		out[i] = d < 10 ? '0' + d : 'A' + d - 10;
	}
	out[16] = 0;
}

static void bars(const struct fb *f, uint32_t y)
{
	for (uint32_t yy = y; yy < y + 60; yy++)
		for (uint32_t x = 16; x < 700; x++) {
			if (x < 240)      put_px(f, x, yy, 0xff, 0x00, 0x00);
			else if (x < 470) put_px(f, x, yy, 0x00, 0xff, 0x00);
			else              put_px(f, x, yy, 0x00, 0x00, 0xff);
		}
}

static void band(const struct fb *f, const char *name, uint64_t midr, uint64_t el, uint64_t dtb)
{
	char h[17];
	put_str(f, 0, name);
	put_str(f, 1, "HELLO FROM REDMI 7");
	hex(h, midr); put_str(f, 2, "MIDR"); put_str(f, 3, h);
	hex(h, el);   put_str(f, 4, "CURRENTEL"); put_str(f, 5, h);
	hex(h, dtb);  put_str(f, 6, "DTB"); put_str(f, 7, h);
	bars(f, 8 + 8 * 16 * SCALE + 8);
}

void main(uint64_t dtb)
{
	uint64_t midr, el;
	__asm__ volatile("mrs %0, midr_el1" : "=r"(midr));
	__asm__ volatile("mrs %0, CurrentEL" : "=r"(el));

	/* black background over the whole splash region (format independent) */
	for (uint64_t o = 0; o < FB_SIZE; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;

	/* three bands, non-overlapping in bytes (see header) */
	struct fb a = { 24, 2160, 0 };
	struct fb b = { 32, 2880, 500 };
	struct fb c = { 32, 2944, 1000 };
	band(&a, "A 24BPP 2160", midr, el, dtb);
	band(&b, "B 32BPP 2880", midr, el, dtb);
	band(&c, "C 32BPP 2944", midr, el, dtb);
	__asm__ volatile("dsb sy");

	/* ~25 s, then reset */
	uint64_t t0, t;
	__asm__ volatile("mrs %0, cntpct_el0" : "=r"(t0));
	do { __asm__ volatile("mrs %0, cntpct_el0" : "=r"(t)); } while (t - t0 < 19200000ULL * 25);

	*(volatile uint32_t *)0x0860065cUL = 0x77665500;	/* IMEM restart reason: bootloader */
	register uint64_t x0 __asm__("x0") = 0x84000009;	/* PSCI SYSTEM_RESET */
	__asm__ volatile("smc #0" : "+r"(x0) :: "x1", "x2", "x3", "memory");
	*(volatile uint32_t *)0x004ab000UL = 0;		/* PS_HOLD fallback */
	for (;;)
		__asm__ volatile("wfi");
}
