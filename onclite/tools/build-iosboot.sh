#!/bin/bash
# Kernel of run $1 -> recovery image that roots iOS on the eMMC userdata partition:
#   ios-emmc-boot.img (rd=emmcroot0, writable), copied to $2.
# Boot-args: ios-topaz's iOS set (README) with the onclite root and the topaz drivers off.
set -e
RUN=$1; OUTW=$2
ME=$(gh api user --jq .login)
cd ~/ios-onclite
rm -rf xnu/out && mkdir -p xnu/out
gh run download "$RUN" -R "$ME/ios-onclite" -n xnu-kernel -D xnu/out
K=$HOME/ios-onclite/xnu/out/kernel.development.sweet
echo "write path in the kernel: $(strings $K | grep -c 'REFUSING write')"
ARGS="debug=0xc serial=3 cpus=1 keepsyms=1 -noprogress"
ARGS="$ARGS sweetcpufreq=0 sweettouch=0 sweetkeys=0 sweetusb=0 sweetbattery=0 sweetchg=0 sweetaccel=0"
ARGS="$ARGS rd=emmcroot0 emmcrw=1 rootrw=1"
ARGS="$ARGS unentitled_ios_sim_launch=1 ignition_level=1 wdt_test=no_user_checkin launchd_unsecure_cache=1 wdt=-1"
# display (0992): the real 720x1520 panel; the kernel console stops at iOS's first frame
ARGS="$ARGS sweetfb_native=1 sweetfb_noconsole=1"
sed -i 's/\r$//' onclite/shim/build.sh
bash onclite/shim/build.sh "$K" "$ARGS" 2>&1 | grep -E 'boot.img|rror' | head -3
strings onclite/out/payload.bin | grep -m1 -o 'rd=emmcroot0 emmcrw=1 rootrw=1'
cp onclite/out/onclite-xnu-boot.img "$OUTW/ios-emmc-boot.img"
ls -l "$OUTW/ios-emmc-boot.img"
