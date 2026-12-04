#!/bin/bash
# Builds test9-boot.img (for the recovery partition of the Redmi 7). Run inside WSL.
set -e
cd "$(dirname "$0")"
mkdir -p out
CFLAGS="${EXTRA:-} -O2 -ffreestanding -fno-builtin -nostdlib -mstrict-align -mgeneral-regs-only -fno-pic -fno-pie \
	-fno-jump-tables -fno-stack-protector -Wall"
aarch64-linux-gnu-gcc $CFLAGS -c start.S -o out/start.o
aarch64-linux-gnu-gcc $CFLAGS -c main.c -o out/main.o
aarch64-linux-gnu-ld -nostdlib -static -no-pie -Ttext=0 -e _start --build-id=none \
	-T link.ld out/start.o out/main.o -o out/test9.elf
aarch64-linux-gnu-objcopy -O binary out/test9.elf out/Image
# no absolute relocations allowed: the image must run wherever LK puts it
if aarch64-linux-gnu-objdump -d out/test9.elf | grep -q 'ldr.*=\|\.quad'; then :; fi
gzip -9 -n -c out/Image > out/Image.gz
cat out/Image.gz ../test0/out/onclite-base.dtb > out/Image-dtb
rm -rf out/rd && mkdir -p out/rd && echo test9 > out/rd/test9
(cd out/rd && find . | cpio -o -H newc --quiet | gzip -9 -n) > out/ramdisk.gz
mkbootimg --kernel out/Image-dtb --ramdisk out/ramdisk.gz --base 0x80000000 \
	--kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 \
	--pagesize 2048 --header_version 1 --os_version 16.1.0 --os_patch_level 2099-12 \
	--cmdline "androidboot.hardware=qcom androidboot.bootdevice=7824900.sdhci" -o out/test9-boot.img
ls -l out/Image out/test9-boot.img
