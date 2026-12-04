/*
 * test6 - eMMC wake-up + READ-ONLY probe on the Redmi 7.
 * test5 got no answer (DEAD0002): before jumping to a kernel, LK's target_uninit() puts the
 * eMMC to sleep (CMD7 deselect, CMD5 sleep, RCA 2) and clears the SDHCI mode bit of the MSM
 * core (sdhci_mode_disable: core_mem + 0x78 bit 0). So here, as Linux does at every boot:
 *   1. core_mem 0x07824000 + 0x78 |= HC_MODE_EN (bit 0) | FF_CLK_SW_RST_DIS (bit 13)
 *   2. CMD5 awake (arg RCA<<16, R1b)  -> standby
 *   3. CMD7 select (arg RCA<<16, R1b) -> transfer
 *   4. CMD13 status (R1): card state should be 4 (tran)
 *   5. CMD17 reads of the user area GPT (header LBA 1, entries from LBA 2)
 * No write command (CMD24/25), no erase, no CMD6/SWITCH: no data on the eMMC changes.
 * Display: LK splash switched to 32 bpp as in onclite test4. PSCI SYSTEM_RESET after 60 s.
 */
#include <stdint.h>
#include "../../shim/font.h"

#define FB_BASE		0x90001000UL
#define FB_W		720
#define FB_H		1520
#define FB_STRIDE	(FB_W * 4)
#define SCALE		2
#define COLS		43	/* (720 - 32) / 16 */

#define SDHC		0x07824900UL
#define R_BLK		0x04	/* block size (15:0) | block count (31:16) */
#define R_ARG		0x08
#define R_XFER_CMD	0x0c	/* transfer mode (15:0) | command (31:16): writing it issues the command */
#define R_RESP0		0x10
#define R_DATA		0x20
#define R_PRESENT	0x24
#define R_HOSTCTL	0x28	/* host ctl | power | block gap | wakeup */
#define R_CLOCK		0x2c	/* clock ctl | timeout | sw reset */
#define R_INT		0x30	/* normal (15:0) | error (31:16) status, write 1 to clear */
#define R_INT_EN	0x34
#define R_CAPS		0x40

static uint32_t row;

static inline uint32_t rd(uint64_t a) { return *(volatile uint32_t *)a; }
static inline void wr(uint64_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
#define MRS(reg) ({ uint64_t _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })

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

static void wait_s(uint64_t s)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (MRS("cntpct_el0") - t0 < 19200000ULL * s)
		;
}

/* returns 0 on success, else the interrupt status (errors in bits 31:16) or a code */
static uint32_t read_block(uint32_t lba, uint32_t *buf)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (rd(SDHC + R_PRESENT) & 3) {	/* CMD / DAT inhibit */
		if (MRS("cntpct_el0") - t0 > 19200000ULL)
			return 0xdead0001;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	wr(SDHC + R_BLK, (1u << 16) | 512);
	wr(SDHC + R_ARG, lba);			/* eMMC > 2 GB: sector addressing */
	/* transfer: read (bit 4), block count enable (bit 1), no DMA; CMD17, data, idx+crc check, R1 */
	wr(SDHC + R_XFER_CMD, (0x113au << 16) | 0x12);
	t0 = MRS("cntpct_el0");
	uint32_t st;
	while (!((st = rd(SDHC + R_INT)) & ((1u << 5) | (1u << 15)))) {	/* buffer read ready | error */
		if (MRS("cntpct_el0") - t0 > 19200000ULL)
			return 0xdead0002 | (st & 0xff00);
	}
	if (st & (1u << 15))
		return st;
	for (int i = 0; i < 128; i++)
		buf[i] = rd(SDHC + R_DATA);
	t0 = MRS("cntpct_el0");
	while (!((st = rd(SDHC + R_INT)) & ((1u << 1) | (1u << 15)))) {	/* transfer complete */
		if (MRS("cntpct_el0") - t0 > 19200000ULL)
			return 0xdead0003;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	return (st & (1u << 15)) ? st : 0;
}

#define CORE_HC_MODE	0x07824078UL
#define RCA		2u		/* LK: MMC_RCA */

/* command without data. cmdreg = index<<8 | checks | response type. 0 = ok, else status/code */
static uint32_t send_cmd(uint32_t cmdreg, uint32_t arg, int busy, uint32_t *resp)
{
	uint64_t t0 = MRS("cntpct_el0");
	while (rd(SDHC + R_PRESENT) & 1) {	/* CMD inhibit */
		if (MRS("cntpct_el0") - t0 > 19200000ULL)
			return 0xdead0011;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	wr(SDHC + R_ARG, arg);
	wr(SDHC + R_XFER_CMD, cmdreg << 16);
	uint32_t st;
	t0 = MRS("cntpct_el0");
	while (!((st = rd(SDHC + R_INT)) & ((1u << 0) | (1u << 15)))) {	/* command complete | error */
		if (MRS("cntpct_el0") - t0 > 19200000ULL)
			return 0xdead0012;
	}
	if (st & (1u << 15))
		return st;
	if (resp)
		*resp = rd(SDHC + R_RESP0);
	if (busy) {	/* R1b: transfer complete marks the end of the busy signal */
		t0 = MRS("cntpct_el0");
		while (!((st = rd(SDHC + R_INT)) & ((1u << 1) | (1u << 15)))) {
			if (MRS("cntpct_el0") - t0 > 19200000ULL * 2)
				return 0xdead0013;
		}
		if (st & (1u << 15))
			return st;
	}
	wr(SDHC + R_INT, 0xffffffffu);
	return 0;
}

static void step(const char *label, uint32_t e, uint32_t resp)
{
	char b[64], *p = putstr(b, label);
	p = putstr(p, e ? " ECHEC " : " OK ");
	p = puthex(p, e ? e : resp, 8);
	*p = 0;
	line(b, e ? RED : GREEN);
}

static uint32_t sect[128];

void main(uint64_t dtb)
{
	(void)dtb;
	fb32();
	row = 0;
	line("TEST8 - HORLOGES + INIT eMMC LENTE", WHITE);
	/* GCC (msm8953 iomap.h): SDCC1 apps clock branch / RCG. CBCR bit 31 = CLK_OFF, bit 0 = CLK_ENABLE;
	 * CMD_RCGR bit 31 = ROOT_OFF, bit 1 = ROOT_EN, bit 0 = UPDATE */
	{
		const uint64_t apps = 0x01842018UL, ahb = 0x0184201cUL, cmd = 0x01842004UL, cfg = 0x01842008UL;
		kv("APPS_CBCR av", rd(apps), 8, CYAN);
		kv("AHB_CBCR    ", rd(ahb), 8, CYAN);
		kv("RCGR CMD/CFG", ((uint64_t)rd(cmd) << 32) | rd(cfg), 16, CYAN);
		if (rd(cmd) & (1u << 31)) {
			/* RCG root off: force it on (ROOT_EN) with LK's configuration */
			wr(cmd, rd(cmd) | (1u << 1));
		}
		wr(apps, rd(apps) | 1u);	/* CLK_ENABLE */
		uint64_t t0 = MRS("cntpct_el0");
		while (rd(apps) & (1u << 31)) {
			if (MRS("cntpct_el0") - t0 > 19200000ULL)
				break;
		}
		kv("APPS_CBCR ap", rd(apps), 8, (rd(apps) & (1u << 31)) ? RED : GREEN);
		kv("RCGR CMD ap ", rd(cmd), 8, CYAN);
	}
	kv("HC_MODE avant", rd(CORE_HC_MODE), 8, CYAN);
	kv("PRESENT ", rd(SDHC + R_PRESENT), 8, CYAN);
	kv("HOSTCTL ", rd(SDHC + R_HOSTCTL), 8, CYAN);
	kv("CLOCK   ", rd(SDHC + R_CLOCK), 8, CYAN);
	kv("HOSTCTL2", rd(SDHC + 0x3c), 8, CYAN);

	/* 1. SDHCI mode back on (LK's sdhci_mode_disable cleared bit 0) */
	wr(CORE_HC_MODE, rd(CORE_HC_MODE) | 1u | (1u << 13));
	__asm__ volatile("dsb sy");
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (MRS("cntpct_el0") - t0 < 192000)	/* 10 ms */
			;
	}
	kv("HC_MODE apres", rd(CORE_HC_MODE), 8, CYAN);
	kv("PWRCTL ST/CTL", ((uint64_t)rd(0x078240dcUL) << 32) | rd(0x078240e8UL), 16, CYAN);
	kv("CAPS    ", rd(SDHC + R_CAPS), 8, CYAN);

	/* 2. software reset of the CMD and DAT circuits only (bits 25/26 of 0x2c = 0x2f bits 1/2):
	 *    clears a stuck CMD/DAT inhibit without touching power or the MSM core */
	wr(SDHC + R_CLOCK, (rd(SDHC + R_CLOCK) & 0x00ffffffu) | (6u << 24));
	{
		uint64_t t0 = MRS("cntpct_el0");
		while ((rd(SDHC + R_CLOCK) >> 24) & 6) {
			if (MRS("cntpct_el0") - t0 > 19200000ULL)
				break;
		}
	}
	/* 3. legacy mode: 1-bit bus, no high speed (HOSTCTL bits 1, 2, 5), UHS mode SDR12
	 *    (HOSTCTL2 bits 2:0 = 0; keep 1.8 V signalling bit 3: eMMC I/O stays at 1.8 V),
	 *    slowest clock: 10-bit divider 0x3ff (base / 2046, ~100-200 kHz), max data timeout */
	wr(SDHC + R_HOSTCTL, rd(SDHC + R_HOSTCTL) & ~((1u << 1) | (1u << 2) | (1u << 5)));
	wr(SDHC + 0x3c, rd(SDHC + 0x3c) & ~(7u << 16));	/* HOSTCTL2 is bits 31:16 of 0x3c */
	wr(SDHC + R_CLOCK, (0xeu << 16) | (0xffu << 8) | (3u << 6) | 1u);	/* internal clock on */
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (!(rd(SDHC + R_CLOCK) & 2)) {	/* internal clock stable */
			if (MRS("cntpct_el0") - t0 > 19200000ULL)
				break;
		}
	}
	wr(SDHC + R_CLOCK, rd(SDHC + R_CLOCK) | 4u);	/* SD clock on */
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (MRS("cntpct_el0") - t0 < 192000)	/* 10 ms */
			;
	}
	kv("CLOCK   ", rd(SDHC + R_CLOCK), 8, CYAN);
	kv("HOSTCTL ", rd(SDHC + R_HOSTCTL), 8, CYAN);
	kv("HOSTCTL2", rd(SDHC + 0x3c), 8, CYAN);
	kv("PRESENT ", rd(SDHC + R_PRESENT), 8, CYAN);
	/* latch every normal/error status in R_INT (no CPU interrupt: signal enable untouched) */
	wr(SDHC + R_INT_EN, 0x03ff00ffu);

	uint32_t r = 0, e;
	/* 4. CMD0 GO_IDLE: no response; also returns the card to default timing / 1-bit bus */
	e = send_cmd(0x0000, 0, 0, &r);
	step("CMD0 IDLE", e, 0);
	{
		uint64_t t0 = MRS("cntpct_el0");
		while (MRS("cntpct_el0") - t0 < 192000)
			;
	}
	/* 5. CMD1 SEND_OP_COND until ready: arg sector mode + 1.7-1.95 V + 2.7-3.6 V, R3 (no crc/idx) */
	{
		uint64_t t0 = MRS("cntpct_el0");
		do {
			e = send_cmd((1u << 8) | 0x02, 0x40ff8080u, 0, &r);
			if (e || (r & 0x80000000u))
				break;
		} while (MRS("cntpct_el0") - t0 < 19200000ULL * 2);
		if (!e && !(r & 0x80000000u))
			e = 0xdead0021;
	}
	step("CMD1 OCR", e, r);
	/* 6. CMD2 ALL_SEND_CID: R2 (136-bit, crc check) */
	if (!e) {
		e = send_cmd((2u << 8) | 0x08 | 0x01, 0, 0, &r);
		step("CMD2 CID", e, r);
	}
	/* 7. CMD3 SET_RELATIVE_ADDR = RCA 2 (as LK), R1 */
	if (!e) {
		e = send_cmd((3u << 8) | 0x18 | 0x02, RCA << 16, 0, &r);
		step("CMD3 RCA", e, r);
	}
	/* 8. CMD7 select, R1b */
	if (!e) {
		e = send_cmd((7u << 8) | 0x18 | 0x03, RCA << 16, 1, &r);
		step("CMD7 SELECT", e, r);
	}
	/* 9. CMD13 status, R1 */
	if (!e) {
		e = send_cmd((13u << 8) | 0x18 | 0x02, RCA << 16, 0, &r);
		step("CMD13 ETAT", e, r);
		if (!e) {
			char b[40], *p = putstr(b, "ETAT CARTE ");
			p = puthex(p, (r >> 9) & 0xf, 1);
			p = putstr(p, ((r >> 9) & 0xf) == 4 ? " (TRAN)" : " (PAS TRAN)");
			*p = 0;
			line(b, ((r >> 9) & 0xf) == 4 ? GREEN : YELLOW);
		}
	}
	if (e)
		goto out;

	e = read_block(1, sect);
	if (e) {
		kv("LECTURE LBA1 ECHEC", e, 8, RED);
		goto out;
	}
	const char *sig = (const char *)sect;
	int ok = sig[0] == 'E' && sig[1] == 'F' && sig[2] == 'I' && sig[3] == ' ' &&
	    sig[4] == 'P' && sig[5] == 'A' && sig[6] == 'R' && sig[7] == 'T';
	line(ok ? "GPT: EFI PART  -> LECTURE OK" : "LBA1 LU, PAS DE SIGNATURE GPT", ok ? GREEN : RED);
	if (!ok) {
		kv("MOT0", sect[0], 8, YELLOW);
		kv("MOT1", sect[1], 8, YELLOW);
		goto out;
	}
	uint32_t nent = sect[80 / 4], esz = sect[84 / 4];
	uint64_t ent_lba = ((uint64_t)sect[76 / 4] << 32) | sect[72 / 4];
	uint64_t last = ((uint64_t)sect[52 / 4] << 32) | sect[48 / 4];
	kv("ENTREES", nent, 4, CYAN);
	kv("DERNIER LBA", last, 10, CYAN);
	row++;
	line("NOM              DEBUT       TAILLE", YELLOW);

	uint32_t shown = 0, per = 512 / (esz ? esz : 128);
	for (uint32_t blk = 0; blk < 32 && shown < 70; blk++) {
		if (read_block((uint32_t)ent_lba + blk, sect))
			break;
		for (uint32_t i = 0; i < per && shown < 70; i++) {
			const uint8_t *en = (const uint8_t *)sect + i * esz;
			const uint32_t *w = (const uint32_t *)en;
			if ((w[0] | w[1] | w[2] | w[3]) == 0)
				continue;	/* unused entry */
			uint64_t first = ((uint64_t)w[9] << 32) | w[8];
			uint64_t lastl = ((uint64_t)w[11] << 32) | w[10];
			char b[64], *p = b;
			int n = 0;
			for (int k = 0; k < 36 && en[56 + 2 * k]; k++, n++)
				*p++ = (char)en[56 + 2 * k];
			int is_ud = n == 8 && b[0] == 'u' && b[4] == 'd' && b[7] == 'a';
			while (n++ < 16)
				*p++ = ' ';
			*p++ = ' ';
			p = puthex(p, first, 9);
			*p++ = ' ';
			p = puthex(p, lastl - first + 1, 9);
			*p = 0;
			/* only the partitions that matter on screen: userdata, boot-ish, and the big ones */
			if (is_ud || (lastl - first + 1) > 0x40000 || shown < 6) {
				line(b, is_ud ? GREEN : WHITE);
			}
			shown++;
		}
	}
	kv("PARTITIONS VUES", shown, 4, CYAN);
out:
	row++;
	line("REDEMARRAGE DANS 60 S", WHITE);
	wait_s(60);
	*(volatile uint32_t *)0x0860065cUL = 0x77665500;
	{
		register uint64_t x0 __asm__("x0") = 0x84000009;
		__asm__ volatile("smc #0" : "+r"(x0) :: "x1", "x2", "x3", "memory");
	}
	*(volatile uint32_t *)0x004ab000UL = 0;
	for (;;)
		__asm__ volatile("wfi");
}
