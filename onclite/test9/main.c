/*
 * test9 - eMMC from scratch on the Redmi 7, as LK (lk2nd msm8953) does it, READ-ONLY.
 * tests 5-8: LK's target_uninit() leaves the SDCC1 host unusable for us (eMMC asleep, SDHCI mode
 * off; even CMD0 never completes). So redo LK's whole init:
 *   GCC: SDCC1 block reset (BCR), AHB + APPS branches on, APPS RCG = CXO 19.2 MHz
 *   MSM core: vendor func 0xA1C, HC_MODE_EN | FF_CLK_SW_RST_DIS, SDHCI RESET_ALL, power IRQ
 *             status cleared/acked, power IRQ mask = 0xF, vendor caps 1.8 V
 *   SDHCI: bus power 1.8 V + the MSM power-control handshake (poll PWRCTL_STATUS, ack PWRCTL_CTL),
 *          1-bit bus, 400 kHz (19.2 MHz / 48)
 *   eMMC: CMD0, CMD1 (OCR), CMD2, CMD3 (RCA 2), CMD7, CMD13, CMD17 reads of the GPT.
 * No write command (CMD24/25), no erase, no CMD6/SWITCH: no data on the eMMC changes.
 *
 * Result channel without a photo: the stage reached sets how long the screen stays before the reset
 * (DELAY = 5 s + 15 s * stage), measured from the PC as the time until Android is back on adb.
 *   0 clocks   1 power handshake   2 CMD0   3 CMD1   4 CMD2/3/7   5 CMD13/read   6 no GPT   7 GPT OK
 * Build with -DCALIB for the calibration image: 5 s then reset, nothing else.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define FB_STRIDE	(FB_W * 4)
#define SCALE		2
#define COLS		43

#define GCC_SDCC1_BCR	0x01842000UL
#define GCC_SDCC1_CMD	0x01842004UL
#define GCC_SDCC1_CFG	0x01842008UL
#define GCC_SDCC1_APPS	0x01842018UL
#define GCC_SDCC1_AHB	0x0184201cUL

#define CORE		0x07824000UL	/* MSM core ("core_mem" / pwrctl base) */
#define C_HC_MODE	0x78
#define C_PWR_STATUS	0xdc
#define C_PWR_MASK	0xe0
#define C_PWR_CLEAR	0xe4
#define C_PWR_CTL	0xe8

#define SDHC		0x07824900UL
#define R_BLK		0x04
#define R_ARG		0x08
#define R_XFER_CMD	0x0c
#define R_RESP0		0x10
#define R_DATA		0x20
#define R_PRESENT	0x24
#define R_HOSTCTL	0x28	/* host ctl (7:0) | power (15:8) | ... */
#define R_CLOCK		0x2c	/* clock (15:0) | timeout (23:16) | sw reset (31:24) */
#define R_INT		0x30
#define R_INT_EN	0x34
#define R_CAPS		0x40
#define V_FUNC		0x10c
#define V_CAPS0		0x11c

#define RCA		2u

static uint32_t row;
static inline uint32_t rd(uint64_t a) { return *(volatile uint32_t *)a; }
static inline void wr(uint64_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
static inline void wr8(uint64_t a, uint8_t v) { *(volatile uint8_t *)a = v; }
static inline uint8_t rd8(uint64_t a) { return *(volatile uint8_t *)a; }
#define MRS(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
#define TICKS_MS	19200ULL

static void delay_ms(uint64_t ms)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (MRS("cntpct_el0") - t0 < TICKS_MS * ms)
		;
}

static void fb32(void)
{
	for (uint64_t o = 0; o < (uint64_t)FB_STRIDE * FB_H; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;
	wr(0x01a15000UL + 0x24, FB_STRIDE);
	wr(0x01a15000UL + 0x30, 0x000236ffU);
	wr(0x01a15000UL + 0x34, 0x03020001U);
	__asm__ volatile("dsb sy");
	for (int c = 0; c < 3; c++)
		wr(0x01a02000UL + c * 0x200 + 0x18, 1U << 3);
	__asm__ volatile("dsb sy");
}

static void line(const char *s, uint32_t argb)
{
	for (uint32_t col = 0; *s && col < COLS; col++) {
		char c = *s++;
		if (c < 0x20 || c > 0x7e)
			c = '?';
		const unsigned char *gl = font8x16[c - 0x20];
		for (uint32_t gy = 0; gy < 16; gy++)
			for (uint32_t gx = 0; gx < 8; gx++) {
				uint32_t v = (gl[gy] & (0x80 >> gx)) ? argb : 0xff000000u;
				for (uint32_t sy = 0; sy < SCALE; sy++)
					for (uint32_t sx = 0; sx < SCALE; sx++) {
						uint32_t x = 16 + (col * 8 + gx) * SCALE + sx;
						uint32_t y = 16 + (row * 16 + gy) * SCALE + sy;
						if (x < FB_W && y < FB_H)
							*(volatile uint32_t *)(FB_BASE + (uint64_t)y * FB_STRIDE + x * 4) = v;
					}
			}
	}
	row++;
}

#define WHITE	0xffffffffu
#define YELLOW	0xffffff40u
#define GREEN	0xff40ff40u
#define RED	0xffff4040u
#define CYAN	0xff60ffffu

static char *puthex(char *p, uint64_t v, int digits)
{
	for (int k = 0; k < digits; k++) {
		uint32_t d = (v >> (4 * (digits - 1 - k))) & 0xf;
		*p++ = d < 10 ? '0' + d : 'A' + d - 10;
	}
	return p;
}

static char *putstr(char *p, const char *s)
{
	while (*s)
		*p++ = *s++;
	return p;
}

static void kv(const char *label, uint64_t v, int digits, uint32_t color)
{
	char b[64], *p = putstr(b, label);
	*p++ = ' ';
	p = puthex(p, v, digits);
	*p = 0;
	line(b, color);
}

static void step(const char *label, uint32_t e, uint32_t resp)
{
	char b[64], *p = putstr(b, label);
	p = putstr(p, e ? " ECHEC " : " OK ");
	p = puthex(p, e ? e : resp, 8);
	*p = 0;
	line(b, e ? RED : GREEN);
}

static uint32_t send_cmd(uint32_t cmdreg, uint32_t arg, int busy, uint32_t *resp)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (rd(SDHC + R_PRESENT) & 1) {
		if (MRS("cntpct_el0") - t0 > TICKS_MS * 1000)
			return 0xdead0011;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	wr(SDHC + R_ARG, arg);
	wr(SDHC + R_XFER_CMD, cmdreg << 16);
	uint32_t st;
	t0 = MRS("cntpct_el0");
	while (!((st = rd(SDHC + R_INT)) & ((1u << 0) | (1u << 15)))) {
		if (MRS("cntpct_el0") - t0 > TICKS_MS * 1000)
			return 0xdead0012;
	}
	if (st & (1u << 15))
		return st;
	if (resp)
		*resp = rd(SDHC + R_RESP0);
	if (busy) {
		t0 = MRS("cntpct_el0");
		while (!((st = rd(SDHC + R_INT)) & ((1u << 1) | (1u << 15)))) {
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 2000)
				return 0xdead0013;
		}
		if (st & (1u << 15))
			return st;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	return 0;
}

static uint32_t read_block(uint32_t lba, uint32_t *buf)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (rd(SDHC + R_PRESENT) & 3) {
		if (MRS("cntpct_el0") - t0 > TICKS_MS * 1000)
			return 0xdead0001;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	wr(SDHC + R_BLK, (1u << 16) | 512);
	wr(SDHC + R_ARG, lba);
	wr(SDHC + R_XFER_CMD, (0x113au << 16) | 0x12);	/* CMD17, read, block count enable, PIO */
	uint32_t st;
	t0 = MRS("cntpct_el0");
	while (!((st = rd(SDHC + R_INT)) & ((1u << 5) | (1u << 15)))) {
		if (MRS("cntpct_el0") - t0 > TICKS_MS * 2000)
			return 0xdead0002;
	}
	if (st & (1u << 15))
		return st;
	for (int i = 0; i < 128; i++)
		buf[i] = rd(SDHC + R_DATA);
	t0 = MRS("cntpct_el0");
	while (!((st = rd(SDHC + R_INT)) & ((1u << 1) | (1u << 15)))) {
		if (MRS("cntpct_el0") - t0 > TICKS_MS * 1000)
			return 0xdead0003;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	return (st & (1u << 15)) ? st : 0;
}

static void __attribute__((noreturn)) finish(uint32_t stage)
{
	char b[48], *p = putstr(b, "ETAPE ATTEINTE ");
	p = puthex(p, stage, 1);
	p = putstr(p, " - REDEMARRAGE DANS ");
	uint32_t secs = 5 + 15 * stage;
	*p++ = '0' + (char)(secs / 100 % 10);
	*p++ = '0' + (char)(secs / 10 % 10);
	*p++ = '0' + (char)(secs % 10);
	*p++ = 'S';
	*p = 0;
	row++;
	line(b, WHITE);
	delay_ms(1000ULL * secs);
	*(volatile uint32_t *)0x0860065cUL = 0x77665500;
	register uint64_t x0 __asm__("x0") = 0x84000009;	/* PSCI SYSTEM_RESET */
	__asm__ volatile("smc #0" : "+r"(x0) :: "x1", "x2", "x3", "memory");
	*(volatile uint32_t *)0x004ab000UL = 0;
	for (;;)
		__asm__ volatile("wfi");
}

static uint32_t sect[128];

void main(uint64_t dtb)
{
	(void)dtb;
	fb32();
	row = 0;
#ifdef CALIB
	line("TEST9 - ETALONNAGE (5 S)", WHITE);
	row++;
	finish(0);	/* same reset path as the real test (PSCI then PS_HOLD): 5 s */
#endif
	line("TEST9 - INIT eMMC COMPLETE (LECTURE)", WHITE);

	/* ---- stage 0: GCC ---- */
	wr(GCC_SDCC1_BCR, rd(GCC_SDCC1_BCR) | 1u);	/* block reset assert */
	delay_ms(2);
	wr(GCC_SDCC1_BCR, rd(GCC_SDCC1_BCR) & ~1u);	/* deassert */
	delay_ms(2);
	wr(GCC_SDCC1_AHB, rd(GCC_SDCC1_AHB) | 1u);
	wr(GCC_SDCC1_CFG, 0);				/* source CXO, divider bypass: 19.2 MHz */
	wr(GCC_SDCC1_CMD, rd(GCC_SDCC1_CMD) | (1u << 1) | 1u);	/* ROOT_EN + UPDATE */
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (rd(GCC_SDCC1_CMD) & 1u)
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 100)
				break;
	}
	wr(GCC_SDCC1_APPS, rd(GCC_SDCC1_APPS) | 1u);
	{
		uint64_t t0 = MRS("cntpct_el0");
		while ((rd(GCC_SDCC1_APPS) | rd(GCC_SDCC1_AHB)) & (1u << 31))
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 100)
				break;
	}
	kv("APPS/AHB CBCR", ((uint64_t)rd(GCC_SDCC1_APPS) << 32) | rd(GCC_SDCC1_AHB), 16, CYAN);
	kv("RCGR CMD/CFG ", ((uint64_t)rd(GCC_SDCC1_CMD) << 32) | rd(GCC_SDCC1_CFG), 16, CYAN);
	if ((rd(GCC_SDCC1_APPS) | rd(GCC_SDCC1_AHB)) & (1u << 31)) {
		line("HORLOGES SDCC1 TOUJOURS COUPEES", RED);
		finish(0);
	}

	/* ---- stage 1: MSM core + SDHCI reset + power handshake (sdhci_msm_init + sdhci_init) ---- */
	wr(SDHC + V_FUNC, 0xa1c);
	wr(CORE + C_HC_MODE, rd(CORE + C_HC_MODE) | 1u | (1u << 13));
	wr8(SDHC + 0x2f, 1);					/* SDHCI RESET_ALL */
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (rd8(SDHC + 0x2f) & 1)
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 100)
				break;
	}
	{
		uint32_t st = rd(CORE + C_PWR_STATUS);	/* clear + ack whatever RESET_ALL raised */
		wr(CORE + C_PWR_CLEAR, st);
		uint32_t ctl = rd(CORE + C_PWR_CTL);
		if (st & 3)
			ctl |= 1;
		if (st & 0xc)
			ctl |= 4;
		wr(CORE + C_PWR_CTL, ctl);
	}
	wr(CORE + C_PWR_MASK, 0xf);
	wr(SDHC + V_CAPS0, rd(SDHC + R_CAPS) | 0x04000000u);	/* 1.8 V capable (slot 1 = eMMC) */
	kv("CAPS", rd(SDHC + R_CAPS), 8, CYAN);
	/* bus power: 1.8 V (5 << 1), then on (bit 0) */
	wr8(SDHC + 0x29, 5 << 1);
	wr8(SDHC + 0x29, (5 << 1) | 1);
	{
		uint64_t t0 = MRS("cntpct_el0");
		uint32_t st = 0;
		/* any power request from the core: Linux sdhci-msm names bit 0 BUS_OFF and bit 1 BUS_ON,
		 * LK calls bit 0 BUS_ON; both ack bits 0-1 with BUS_SUCCESS and bits 2-3 with IO_SUCCESS */
		while (!((st = rd(CORE + C_PWR_STATUS)) & 0xfu)) {
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 1000)
				break;
		}
		kv("PWR STATUS", st, 8, CYAN);
		wr(CORE + C_PWR_CLEAR, st);
		uint32_t ack = 0;
		if (st & 3)
			ack |= 1;	/* BUS_ON_OFF_SUCC */
		if (st & 0xc)
			ack |= 4;	/* IO_SIG_SUCC */
		wr(CORE + C_PWR_CTL, ack);
		if (!(st & 0xfu))
			line("PAS DE DEMANDE D'ALIMENTATION (ON CONTINUE)", YELLOW);
	}
	delay_ms(10);
	/* 1-bit bus, no high speed; 400 kHz = 19.2 MHz / (2 * 24); max data timeout */
	wr8(SDHC + R_HOSTCTL, rd8(SDHC + R_HOSTCTL) & ~((1u << 1) | (1u << 2) | (1u << 5)));
	wr(SDHC + R_CLOCK, (0xeu << 16) | (24u << 8) | 1u);
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (!(rd(SDHC + R_CLOCK) & 2))
			if (MRS("cntpct_el0") - t0 > TICKS_MS * 100)
				break;
	}
	wr(SDHC + R_CLOCK, rd(SDHC + R_CLOCK) | 4u);
	delay_ms(10);
	wr(SDHC + R_INT_EN, 0xffff00ffu);
	kv("CLOCK/PWR", ((uint64_t)rd(SDHC + R_CLOCK) << 32) | rd(SDHC + R_HOSTCTL), 16, CYAN);
	kv("PRESENT", rd(SDHC + R_PRESENT), 8, CYAN);

	/* ---- stage 2+: card ---- */
	uint32_t r = 0, e;
	e = send_cmd(0x0000, 0, 0, &r);
	step("CMD0", e, 0);
	if (e)
		finish(2);
	delay_ms(2);
	{
		uint64_t t0 = MRS("cntpct_el0");
		do {
			e = send_cmd((1u << 8) | 0x02, 0x40ff8080u, 0, &r);
			if (e || (r & 0x80000000u))
				break;
			delay_ms(5);
		} while (MRS("cntpct_el0") - t0 < TICKS_MS * 2000);
		if (!e && !(r & 0x80000000u))
			e = 0xdead0021;
	}
	step("CMD1 OCR", e, r);
	if (e)
		finish(3);
	e = send_cmd((2u << 8) | 0x08 | 0x01, 0, 0, &r);
	step("CMD2 CID", e, r);
	if (!e) {
		e = send_cmd((3u << 8) | 0x18 | 0x02, RCA << 16, 0, &r);
		step("CMD3 RCA", e, r);
	}
	if (!e) {
		e = send_cmd((7u << 8) | 0x18 | 0x03, RCA << 16, 1, &r);
		step("CMD7 SELECT", e, r);
	}
	if (e)
		finish(4);
	e = send_cmd((13u << 8) | 0x18 | 0x02, RCA << 16, 0, &r);
	step("CMD13 ETAT", e, r);
	if (!e)
		e = read_block(1, sect);
	if (e) {
		kv("LECTURE LBA1", e, 8, RED);
		finish(5);
	}
	const char *sig = (const char *)sect;
	if (!(sig[0] == 'E' && sig[1] == 'F' && sig[2] == 'I' && sig[3] == ' ' &&
	    sig[4] == 'P' && sig[5] == 'A' && sig[6] == 'R' && sig[7] == 'T')) {
		kv("LBA1 MOT0", sect[0], 8, YELLOW);
		finish(6);
	}
	line("GPT: EFI PART -> LECTURE eMMC OK", GREEN);
	uint32_t esz = sect[84 / 4];
	uint64_t ent_lba = ((uint64_t)sect[76 / 4] << 32) | sect[72 / 4];
	uint32_t per = 512 / (esz ? esz : 128);
	for (uint32_t blk = 0; blk < 32; blk++) {
		if (read_block((uint32_t)ent_lba + blk, sect))
			break;
		for (uint32_t i = 0; i < per; i++) {
			const uint8_t *en = (const uint8_t *)sect + i * esz;
			if (en[56] == 'u' && en[58] == 's' && en[60] == 'e' && en[62] == 'r' && en[64] == 'd') {
				const uint32_t *w = (const uint32_t *)en;
				kv("USERDATA DEBUT", ((uint64_t)w[9] << 32) | w[8], 10, GREEN);
				kv("USERDATA FIN  ", ((uint64_t)w[11] << 32) | w[10], 10, GREEN);
				finish(7);
			}
		}
	}
	line("USERDATA NON TROUVEE", YELLOW);
	finish(6);
}
