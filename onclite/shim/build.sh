#!/bin/bash
# onclite (Redmi 7) shim + XNU payload -> boot image for the RECOVERY partition (LK refuses
# `fastboot boot`). Format proven by onclite tests 0-4: boot header v1, Image.gz + the LK base
# DTB (SDM632 + PMI632, msm-id 349 / pmic-id 65558 37), os_patch_level 2099-12.
#
# usage: onclite/shim/build.sh [KERNEL] [CMDLINE]
#   KERNEL   default xnu/out/kernel.development.sweet (gh run download ... -n xnu-kernel -D xnu/out)
#   needs    onclite/out/onclite-base.dtb (from the official TWRP onclite image: onclite/tools/split_dtbs.py,
#            dtb04 = SDM632 + PMI632; kept out of git)
set -euo pipefail
cd "$(dirname "$0")"
ROOT=$(cd ../.. && pwd)
OUT=$ROOT/onclite/out
SH=$ROOT/shim
KERNEL=${1:-$ROOT/xnu/out/kernel.development.sweet}
# The sweet/topaz drivers below default to on and hit topaz MMIO (cpufreq 0xf523000, touch QUP
# 0x4a88000, keys SPMI 0x1c40000, USB 0xa600000, gauge/charger over SPMI): off on the Redmi 7 until
# each has an onclite path.
CMDLINE=${2:-"debug=0xc serial=3 cpus=1 keepsyms=1 -noprogress sweetcpufreq=0 sweettouch=0 sweetkeys=0 sweetusb=0 sweetbattery=0 sweetchg=0 sweetaccel=0"}
DTB=$OUT/onclite-base.dtb
mkdir -p "$OUT/shim"
[ -f "$DTB" ] || { echo "missing $DTB" >&2; exit 1; }

CC=aarch64-linux-gnu-gcc
CFLAGS="-O2 -ffreestanding -nostdlib -fno-pic -mgeneral-regs-only -mstrict-align -fno-stack-protector -Wall -Wextra"
# start.S/console.c/fdt.c/loader.c/font.h are ios-sweet/topaz's; console.h and shim.c are onclite's.
# Gather them in one directory so every "console.h" include resolves to onclite's.
S=$OUT/shim/src
rm -rf "$S" && mkdir -p "$S"
cp $SH/start.S $SH/console.c $SH/fdt.c $SH/fdt.h $SH/loader.c $SH/loader.h $SH/font.h "$S/"
cp console.h shim.c "$S/"
# text_offset 0x80000, as the onclite tests that LK started
sed -i 's|^\t.quad\t0\t\t\t/\* text_offset \*/|\t.quad\t0x80000\t\t\t/* text_offset */|' "$S/start.S"
grep -q '0x80000' "$S/start.S" || { echo "start.S text_offset not patched" >&2; exit 1; }
for f in start.S shim.c console.c fdt.c loader.c; do
	$CC $CFLAGS -I"$S" -c "$S/$f" -o "$OUT/shim/${f%.*}.o"
done
O="$OUT/shim/start.o $OUT/shim/shim.o $OUT/shim/console.o $OUT/shim/fdt.o $OUT/shim/loader.o"
abs=$(aarch64-linux-gnu-readelf -r $OUT/shim/shim.o $OUT/shim/console.o $OUT/shim/fdt.o $OUT/shim/loader.o | grep -c ABS64 || true)
[ "$abs" = 0 ] || { echo "error: $abs absolute relocations in C objects" >&2; exit 1; }
$CC $CFLAGS -static -T $SH/shim.ld -Wl,--build-id=none -Wl,--no-warn-rwx-segments -Wl,-N $O -o "$OUT/shim/shim.elf"
aarch64-linux-gnu-objcopy -O binary "$OUT/shim/shim.elf" "$OUT/shim/Image"
size=$((16#$(aarch64-linux-gnu-nm "$OUT/shim/shim.elf" | awk '$3=="_end"{print $1}')))
truncate -s "$size" "$OUT/shim/Image"	# .bss and stacks exist as zeroed bytes

# ADT + payload (kernel with resolved fixups, ADT, cmdline); LK hands it to us as the "ramdisk"
python3 "$ROOT/tools/mkadt.py" "$OUT/onclite.adt" --onclite
# ROOTIMG=FILE: a RAM disk root for md0 (mockfs serves a lone Mach-O as /sbin/launchd, e.g. sweet-init;
# an HFS+ image is mounted as such). Boot with rd=md0 (added here).
if [ -n "${ROOTIMG:-}" ]; then
	python3 "$ROOT/tools/mkpayload.py" "$KERNEL" "$OUT/onclite.adt" "$OUT/payload.bin" \
		--cmdline "$CMDLINE rd=md0" --ramdisk "$ROOTIMG"
else
	python3 "$ROOT/tools/mkpayload.py" "$KERNEL" "$OUT/onclite.adt" "$OUT/payload.bin" --cmdline "$CMDLINE"
fi

gzip -9 -n -c "$OUT/shim/Image" > "$OUT/shim/Image.gz"
cat "$OUT/shim/Image.gz" "$DTB" > "$OUT/shim/Image-dtb"
mkbootimg --kernel "$OUT/shim/Image-dtb" --ramdisk "$OUT/payload.bin" --base 0x80000000 \
	--kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
	--pagesize 2048 --header_version 1 --os_version 16.1.0 --os_patch_level 2099-12 \
	--cmdline "androidboot.hardware=qcom androidboot.bootdevice=7824900.sdhci" \
	-o "$OUT/onclite-xnu-boot.img"
ls -l "$OUT/shim/Image" "$OUT/payload.bin" "$OUT/onclite-xnu-boot.img"
