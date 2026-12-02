/*
 * onclite (Redmi 7, SDM632) boot shim: LK starts us from the recovery partition
 * (LK refuses `fastboot boot`) on the Silver CPU 0x000, EL1, MMU off, x0 = DTB.
 *
 *  1. switch LK's splash to 32 bpp (MDP pipe RGB0, onclite test4) for the console and XNU;
 *  2. the Silver cores have no 16K granule (test2): wake Gold CPU 0x100 with PSCI CPU_ON
 *     (test3) and park Silver, as ios-topaz does;
 *  3. on Gold: minimal GICv2 setup (distributor + this CPU's interface), then act as iBoot
 *     (loader.c: payload from the LK ramdisk, ADT + boot_args, jump to XNU).
 * Any unexpected exception paints a blue panic screen, then resets.
 */
#include <stdint.h>
#include "console.h"
#include "loader.h"

#define IMEM_RESTART_REASON	0x0860065cUL	/* qcom,msm-imem@8600000 restart_reason@65c */
#define RESTART_BOOTLOADER	0x77665500U
#define PSHOLD			0x004ab000UL

/* MDSS MDP (msm8953-mdss.dtsi) and the values proven by onclite test4 */
#define MDP_RGB0		0x01a15000UL
#define SSPP_YSTRIDE0		0x24
#define SSPP_FORMAT		0x30
#define SSPP_UNPACK		0x34
#define MDP_CTL_FLUSH(n)	(0x01a02000UL + (n) * 0x200 + 0x18)
#define FB32_FORMAT		0x000236ffU
#define FB32_UNPACK		0x03020001U

/* QGIC2 (GICv2) */
#define GICD_BASE		0x0b000000UL
#define GICC_BASE		0x0b002000UL
#define GICD_CTLR		0x000
#define GICD_ISENABLER0		0x100
#define GICD_IPRIORITYR		0x400
#define GICC_CTLR		0x000
#define GICC_PMR		0x004
#define GICC_BPR		0x008
#define VTIMER_INTID		20	/* DT <1 4 ...>: PPI 4 */
#define PTIMER_INTID		19	/* DT <1 3 ...>: PPI 3 */
#define SGI_INTID		1

#define PSCI_CPU_ON		0xc4000003UL
#define PSCI_SYSTEM_RESET	0x84000009UL

#define rsr(r) ({ uint64_t _v; __asm__ volatile("mrs %0, " r : "=r"(_v)); _v; })

static inline uint32_t rd32(uintptr_t a) { return *(volatile uint32_t *)a; }
static inline void wr32(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
static inline void wr8(uintptr_t a, uint8_t v) { *(volatile uint8_t *)a = v; }

extern char secondary_entry[];

static const char *stage;	/* set at runtime: no absolute pointers in data */
static volatile uint64_t gold_dtb;

static uint64_t smc(uint64_t fn, uint64_t a1, uint64_t a2, uint64_t a3)
{
	register uint64_t x0 __asm__("x0") = fn;
	register uint64_t x1 __asm__("x1") = a1;
	register uint64_t x2 __asm__("x2") = a2;
	register uint64_t x3 __asm__("x3") = a3;
	__asm__ volatile("smc #0"
			 : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3)
			 :
			 : "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11",
			   "x12", "x13", "x14", "x15", "x16", "x17", "memory");
	return x0;
}

static void delay_ms(unsigned ms)
{
	uint64_t end = rsr("cntpct_el0") + 19200 * (uint64_t)ms;
	while (rsr("cntpct_el0") < end)
		;
}

static void __attribute__((noreturn)) reset(unsigned after_s)
{
	con_skip();
	con_str("RESET", after_s > 20 ? "in 60s" : "in 20s");
	delay_ms(after_s * 1000);
	wr32(IMEM_RESTART_REASON, RESTART_BOOTLOADER);
	__asm__ volatile("dsb sy" ::: "memory");
	smc(PSCI_SYSTEM_RESET, 0, 0, 0);
	wr32(PSHOLD, 0);
	for (;;)
		__asm__ volatile("wfe");
}

void exc_handler(uint64_t slot, uint64_t *regs)
{
	con_clear(BLUE);
	switch (slot & 3) {
	case 0: con_str("PANIC", "SYNC"); break;
	case 1: con_str("PANIC", "IRQ"); break;
	case 2: con_str("PANIC", "FIQ"); break;
	default: con_str("PANIC", "SERROR"); break;
	}
	con_hex2("SLOT", "n=", slot, "cpu=", rsr("mpidr_el1"));
	con_str("STAGE", stage);
	con_hex("ESR", rsr("esr_el1"));
	con_hex("ELR", rsr("elr_el1"));
	con_hex("FAR", rsr("far_el1"));
	con_hex("X0", regs[0]);
	con_hex("X30", regs[29]);
	reset(60);
}

/* LK's splash: 24 bpp -> a8r8g8b8 on the same buffer (onclite test4) */
static void fb_to_32bpp(void)
{
	for (uint64_t o = 0; o < (uint64_t)FB_STRIDE * FB_H; o += 8)
		*(volatile uint64_t *)(FB_BASE + o) = 0;
	wr32(MDP_RGB0 + SSPP_YSTRIDE0, FB_STRIDE);
	wr32(MDP_RGB0 + SSPP_FORMAT, FB32_FORMAT);
	wr32(MDP_RGB0 + SSPP_UNPACK, FB32_UNPACK);
	__asm__ volatile("dsb sy" ::: "memory");
	for (int c = 0; c < 3; c++)
		wr32(MDP_CTL_FLUSH(c), 1U << 3);	/* RGB0 */
	__asm__ volatile("dsb sy" ::: "memory");
}

/*
 * GICv2, run on the CPU that will boot XNU: distributor on (Non-secure view: bit 0 = EnableGrp1),
 * this CPU's banked SGI/PPI priorities, its CPU interface on with a permissive priority mask.
 * The kernel's own GICv2 code (from the Galaxy S7 port) redoes this; the shim makes sure the
 * state is sane before the jump.
 */
static void gic2_prepare(void)
{
	stage = "gicv2";
	uint32_t dctlr = rd32(GICD_BASE + GICD_CTLR);
	wr32(GICD_BASE + GICD_CTLR, dctlr | 1);
	for (int id = 0; id < 32; id++)
		wr8(GICD_BASE + GICD_IPRIORITYR + id, 0xa0);
	wr32(GICD_BASE + GICD_ISENABLER0, (1U << VTIMER_INTID) | (1U << PTIMER_INTID) | (1U << SGI_INTID));
	wr32(GICC_BASE + GICC_PMR, 0xf0);
	wr32(GICC_BASE + GICC_BPR, 0);
	wr32(GICC_BASE + GICC_CTLR, rd32(GICC_BASE + GICC_CTLR) | 1);
	con_hex2("GICD", "ctlr=", rd32(GICD_BASE + GICD_CTLR), "en0=", rd32(GICD_BASE + GICD_ISENABLER0));
	con_hex2("GICC", "ctlr=", rd32(GICC_BASE + GICC_CTLR), "pmr=", rd32(GICC_BASE + GICC_PMR));
}

static void __attribute__((noreturn)) gold_main(uint64_t dtb)
{
	uint64_t mmfr0 = rsr("id_aa64mmfr0_el1");

	stage = "gold";
	con_hex2("GOLD", "midr=", (uint32_t)rsr("midr_el1"), "mpidr=", (uint32_t)rsr("mpidr_el1"));
	con_hex2("MMFR0", "lo=", (uint32_t)mmfr0, "tg16=", (mmfr0 >> 20) & 0xf);
	if (((mmfr0 >> 20) & 0xf) == 0) {
		con_str("GOLD", "no 16K granule");
		reset(60);
	}
	gic2_prepare();
	con_skip();
	stage = "loader";
	con_str("LOADER", loader_boot(dtb));
	reset(60);
}

void secondary_main(uint64_t idx)
{
	(void)idx;
	if (gold_dtb)
		gold_main(gold_dtb);
	for (;;)
		__asm__ volatile("wfe");
}

void shim_main(uint64_t dtb)
{
	stage = "fb";
	fb_to_32bpp();
	con_clear(BLACK);
	con_str("SHIM", "onclite (Redmi 7): xnu loader");
	uint64_t mmfr0 = rsr("id_aa64mmfr0_el1");
	con_hex2("SILVER", "midr=", (uint32_t)rsr("midr_el1"), "tg16=", (mmfr0 >> 20) & 0xf);
	con_hex("DTB", dtb);

	stage = "cpu_on";
	gold_dtb = dtb;
	__asm__ volatile("dsb sy" ::: "memory");
	int64_t r = (int64_t)smc(PSCI_CPU_ON, 0x100, (uintptr_t)secondary_entry, 4);
	if (r == 0) {
		for (;;)	/* parked with DAIF masked (start.S) */
			__asm__ volatile("wfi");
	}
	gold_dtb = 0;
	con_hex("CPU_ON", (uint64_t)r);
	reset(60);
}
