#!/bin/bash
# Builds test0-boot.img for `fastboot boot` on the Redmi 7 (LK). Run inside WSL.
set -e
cd "$(dirname "$0")"
K=~/onc-kernel

# 1. vendor device tree sources (sparse clone: only DTS + dt-bindings)
if [ ! -d "$K" ]; then
	git clone --depth 1 --filter=blob:none --sparse -b onc-p-oss \
		https://github.com/MiCode/Xiaomi_Kernel_OpenSource.git "$K"
	git -C "$K" sparse-checkout set arch/arm64/boot/dts/qcom include/dt-bindings arch/arm/boot/dts/include \
		scripts/dtc/include-prefixes
fi

# 2. compile the SDM632 base DTBs LK can match on (msm-id 349)
mkdir -p out
for d in sdm632-qrd-sku4 sdm632-qrd sdm632; do
	[ -f "$K/arch/arm64/boot/dts/qcom/$d.dts" ] || continue
	cpp -nostdinc -undef -D__DTS__ -x assembler-with-cpp \
		-I "$K/arch/arm64/boot/dts/qcom" -I "$K/arch/arm64/boot/dts" -I "$K/include" \
		"$K/arch/arm64/boot/dts/qcom/$d.dts" > out/$d.pre.dts
	dtc -q -I dts -O dtb -o out/$d.dtb out/$d.pre.dts && echo "dtb: $d"
done

# 3. the test kernel
aarch64-linux-gnu-gcc -nostdlib -static -Wl,-Ttext=0 -Wl,--build-id=none -o out/test0.elf test0.S
aarch64-linux-gnu-objcopy -O binary out/test0.elf out/Image

# 4. extra copies of the base DTB with other board-ids (fastboot reports "variant: MTP"):
#    MTP=8, QRD=11, with subtypes 0..3, so LK's matcher finds one
rm -f out/var-*.dtb
for bid in 8 11; do for sub in 0 1 2 3; do
	cp out/sdm632.dtb out/var-$bid-$sub.dtb
	fdtput -t i out/var-$bid-$sub.dtb / qcom,board-id $bid $sub
done; done

# 5. Image.gz + appended DTBs, as LK expects (Image.gz-dtb)
gzip -9 -n -c out/Image > out/Image.gz
# LK matches on qcom,msm-id + qcom,pmic-id (no board-id; the board part comes from the dtbo partition).
# The SDM632 + PMI632 base DTB (msm-id 349, pmic-id 65558 37) is taken from the official TWRP image
# for onclite (split_dtbs.py), copied to out/onclite-base.dtb.
[ -f out/onclite-base.dtb ] || cp ~/twrpunpack/dtbs/dtb04.dtb out/onclite-base.dtb
cat out/Image.gz out/onclite-base.dtb > out/Image-dtb
rm -rf out/rd && mkdir -p out/rd && echo test0 > out/rd/test0
(cd out/rd && find . | cpio -o -H newc --quiet | gzip -9 -n) > out/ramdisk.gz
mkbootimg --kernel out/Image-dtb --ramdisk out/ramdisk.gz --base 0x80000000 \
	--kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
	--pagesize 2048 --header_version ${HDR:-1} --os_version 16.1.0 --os_patch_level 2099-12 \
	--cmdline "androidboot.hardware=qcom androidboot.bootdevice=7824900.sdhci" -o out/test0-boot.img
ls -l out/test0-boot.img out/*.dtb
for f in out/*.dtb; do fdtget -t i $f / qcom,msm-id 2>/dev/null | sed "s|^|$f msm-id: |"; fdtget -t i $f / qcom,board-id 2>/dev/null | sed "s|^|$f board-id: |"; done
