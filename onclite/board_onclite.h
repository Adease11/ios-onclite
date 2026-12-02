/*
 * board_onclite.h - Redmi 7 (onclite / onc, SDM632, msm8953 family) constants for an ios-sweet based port.
 *
 * Source: MiCode/Xiaomi_Kernel_OpenSource, branch onc-p-oss,
 *         arch/arm64/boot/dts/qcom/msm8953.dtsi, sdm632.dtsi, sdm632-cpu.dtsi
 * NOT yet confirmed on the device: every value must be checked against the LIVE FDT
 * (and `fastboot getvar all`) before use.
 */
#ifndef BOARD_ONCLITE_H
#define BOARD_ONCLITE_H

/* ---- Bootloader: Qualcomm LK (aboot), not ABL/UEFI. Supports `fastboot boot` when unlocked. ---- */

/* ---- Interrupt controller: QGIC2 = GICv2 (sweet, ginkgo: GICv3) ----
 * ios-sweet's shim and XNU patches drive a GICv3 (system registers, redistributors).
 * GICv2 is memory-mapped (distributor + CPU interface): new interrupt code is needed.
 * The Galaxy S7 (Exynos 8890, GIC-400 = GICv2) community port is the place to borrow from. */
#define GICD_BASE		0x0b000000UL
#define GICD_SIZE		0x1000UL
#define GICC_BASE		0x0b002000UL	/* CPU interface (no GICR on v2) */
#define GICC_SIZE		0x1000UL

/* ---- Generic timer ---- */
#define TIMER_FREQ_HZ		19200000UL
/* interrupts = <1 2>, <1 3>, <1 4>, <1 1>: sec-phys, ns-phys, virt, hyp (GICv2 PPI numbering) */
#define TIMER_PPI_SEC_PHYS	2
#define TIMER_PPI_PHYS		3
#define TIMER_PPI_VIRT		4
#define TIMER_PPI_HYP		1

/* ---- CPUs: 4x Kryo 250 Silver (A53) + 4x Kryo 250 Gold (A73), ARMv8.0 ----
 * A53 has no 16K translation granule: 4K-page XNU (Redmi Note 12 / ios-topaz approach),
 * plus emulation of the v8.1/8.2 instructions iOS 16 uses. */
#define NR_CPUS			8
static const unsigned long onclite_mpidr[NR_CPUS] = {
	0x000, 0x001, 0x002, 0x003,
	0x100, 0x101, 0x102, 0x103,
};

/* ---- Reboot to bootloader ---- */
#define IMEM_BASE		0x08600000UL
#define IMEM_RESTART_REASON	(IMEM_BASE + 0x65c)
#define RESTART_BOOTLOADER	0x77665500U
#define PSHOLD			0x004ab000UL

/* ---- Display: LK continuous splash ----
 * Redmi 7: 720x1520 IPS. Panel mode (video/command) VERIFY: a command-mode panel needs the
 * display controller poked to refresh (see hackiosx porting guide, step 2). */
#define FB_BASE			0x90001000UL
#define FB_SIZE			0x013ff000UL
#define FB_WIDTH		720
#define FB_HEIGHT		1520
/* CONFIRMED 2026-12-02 by test1 (band A readable): LK splash is 24 bpp, 2160 bytes per line
 * (720 * 3, no padding). Byte order B,G,R (test2 photo: bytes ff,50,50 showed blue).
 * Video-mode panel: direct writes show.
 *
 * test2 (photo, boot core): EL1; MIDR 0x51AF8014 (Kryo 250 Silver, same MIDR as ios-topaz's Silver);
 * MPIDR 0x80000000 (boots on CPU 0x000); MMFR0 0x1122 (TGran16 = 0: NO 16K pages, 4K yes, PA 40 bit);
 * MMFR1 0 (no PAN); ISAR0 0x11120 (no LSE atomics; AES+PMULL, SHA1, SHA2, CRC32);
 * PFR0 0x2222 (FP16 no, no GIC sysregs); CNTFRQ 0x124F800 = 19.2 MHz.
 * GICD_IIDR 0x1070, GICD_TYPER 0x4EA (352 IRQs, 8 CPUs, SecurityExtn), GICC_IIDR 0x20070 (GICv2).
 *
 * test3 (photo): PSCI 1.0 (0x00010000). PSCI CPU_ON (64-bit, 0xC4000003) wakes all four Gold cores
 * 0x100..0x103 at our entry point, in EL1. Gold: MIDR 0x51AF8002 (Kryo 250 Gold), MMFR0 0x101122:
 * TGran16 = 1 -> 16K PAGES SUPPORTED on all four Gold cores.
 * => same plan as ios-topaz: run XNU (16K pages) on the four Gold cores only, park the Silver boot core. */
#define XNU_CPUS		4
#define XNU_BOOT_MPIDR		0x100
#define FB_BPP			24
#define FB_STRIDE		2160

/* test4 (photos, 2026-12-02): LK scans the splash with MDP pipe RGB0 (MDSS 0x01a00000 + 0x15000):
 *   SRC0_ADDR 0x90001000, SRC_SIZE 0x05f002d0 (720x1520), YSTRIDE0 0x870 (2160),
 *   SRC_FORMAT 0x0002243f, UNPACK 0x00020001; VIG0/RGB1/DMA0 unused; CTL0..2 FLUSH read 0.
 * Switching it to 32 bpp WORKS (text sharp, red/green/blue right):
 *   SRC_FORMAT 0x000236ff, UNPACK 0x03020001, YSTRIDE0 0xb40 (2880), then CTL_FLUSH bit 3 (RGB0).
 * Memory layout after the switch: bytes B,G,R,X = a8r8g8b8 little endian, what XNU's fbcon expects. */
#define MDP_BASE		0x01a00000UL
#define MDP_SSPP_RGB0		(MDP_BASE + 0x15000)
#define MDP_CTL_FLUSH(n)	(MDP_BASE + 0x2000 + (n) * 0x200 + 0x18)
#define MDP_FLUSH_RGB0		(1u << 3)
#define FB32_FORMAT		0x000236ffu
#define FB32_UNPACK		0x03020001u
#define FB32_STRIDE		(720 * 4)

/* ---- Storage: eMMC, SDHCI (sdhci-msm v4, older than ginkgo's v5) ---- */
#define SDHC1_HC_BASE		0x07824900UL
#define SDHC1_CORE_BASE		0x07824000UL
#define SDHC1_CMDQ_BASE		0x07824e00UL
#define SDHC1_IRQ_SPI		123
#define SDHC1_PWR_IRQ_SPI	138

/* ---- PMIC: PMI632/PM8953 over SPMI ---- */
#define SPMI_CORE		0x0200f000UL
#define SPMI_CHNLS		0x02400000UL
#define SPMI_OBSRVR		0x02c00000UL
#define SPMI_INTR		0x03800000UL
#define SPMI_CNFG		0x0200a000UL
#define SPMI_IRQ_SPI		190
/* Regulators: RPM (qcom,rpm-smd), not RPMh. */

/* ---- Touch: on BLSP QUP I2C (old QUP block, not GENI) ----
 * i2c_3 @ 0x078b7000 is the usual touch bus on msm8953 boards; controller chip VERIFY
 * (vendor DTS lists FocalTech; Redmi 7 ships several suppliers). */
#define TOUCH_I2C_BASE		0x078b7000UL	/* VERIFY */

/* ---- Memory (CONFIRMED on the device, /proc/iomem under TWRP, 3 GB model) ----
 * System RAM: 0x40000000-0x849fffff, 0x86800000-0x86bfffff, 0x8f100000-0xffffffff.
 * Splash 0x90001000+0x13ff000, ramoops 0x91400000+0x400000 (cmdline).
 * Largest clean window: 0x92000000 .. 0x100000000 (1.75 GB). */
#define RAM_WINDOW_BASE		0x92000000UL
#define RAM_WINDOW_SIZE		0x6e000000UL

/* ---- Facts read on the device (2026-12-02) ----
 * LK: fastboot boot is REFUSED (even official TWRP) -> test images go to the recovery partition.
 * LK selects dtb by qcom,msm-id 349 + qcom,pmic-id <65558 37>; dtb_idx=12, dtbo_idx=14.
 * Panel: "CSOT otm1901a video mode dsi panel" (mdss_dsi_truly_otm1901a_720p_video), 720x1520,
 *        Linux fb0 32 bpp, stride 2944 bytes (736 px), double-buffered 720x3040.
 * Touch: Goodix GT1x at i2c-3 addr 0x14 (an FT/FocalTech node at 0x38 is also probed on other units).
 * CPU: MIDR part 0x800 (Kryo 250 Gold, A73-class) x4 + 0x801 (Kryo 250 Silver, A53-class) x4, variant 0xa.
 * eMMC: 61071360 sectors (31.3 GB). */

#endif
