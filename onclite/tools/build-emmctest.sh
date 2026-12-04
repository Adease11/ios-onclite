#!/bin/bash
# Kernel of run $1 -> two recovery images with the sweet-init RAM disk root:
#   emmc-calib-boot.img (emmctest=2) and emmc-test-boot.img (emmctest=1); copied to $2.
set -e
RUN=$1; OUTW=$2
ME=$(gh api user --jq .login)
cd ~/ios-onclite
rm -rf xnu/out && mkdir -p xnu/out
gh run download "$RUN" -R "$ME/ios-onclite" -n xnu-kernel -D xnu/out
K=$HOME/ios-onclite/xnu/out/kernel.development.sweet
echo "eMMC strings in the kernel: $(strings $K | grep -c 'ONCLITE eMMC')"
echo "GICv2 strings in the kernel: $(strings $K | grep -c 'onclite GICv2')"
BASE="debug=0xc serial=3 cpus=1 keepsyms=1 -noprogress sweetcpufreq=0 sweettouch=0 sweetkeys=0 sweetusb=0 sweetbattery=0 sweetchg=0 sweetaccel=0"
sed -i 's/\r$//' onclite/shim/build.sh
for t in 2 1; do
	ROOTIMG=$HOME/ios-onclite/onclite/out/init/sweet-init bash onclite/shim/build.sh "$K" "$BASE emmctest=$t" 2>&1 | grep -E 'boot.img|rror' | head -3
	strings onclite/out/payload.bin | grep -m1 -o 'emmctest=[0-9]'
	n=$([ $t = 2 ] && echo emmc-calib-boot.img || echo emmc-test-boot.img)
	cp onclite/out/onclite-xnu-boot.img "$OUTW/$n"
done
ls -l "$OUTW"/emmc-*.img
