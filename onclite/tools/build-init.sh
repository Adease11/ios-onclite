#!/bin/bash
# sweet-init (first userspace program, PID 1 from a mockfs RAM disk) + boot image with rd=md0.
# usage: build-init.sh WINDOWS_OUT_DIR
set -e
cd ~/ios-onclite
mkdir -p onclite/out/init
clang -target arm64-apple-ios16.0 -c tools/sweet-init.S -o onclite/out/init/sweet-init.o
python3 tools/mkinit.py onclite/out/init/sweet-init.o onclite/out/init/sweet-init
file onclite/out/init/sweet-init
sed -i 's/\r$//' onclite/shim/build.sh
ROOTIMG=$HOME/ios-onclite/onclite/out/init/sweet-init bash onclite/shim/build.sh "$HOME/ios-onclite/xnu/out/kernel.development.sweet" 2>&1 | grep -E 'ramdisk|cmdline|boot.img|Error|error' | head -6
strings onclite/out/payload.bin | grep -m1 'rd=md0' | cut -c1-200
cp onclite/out/onclite-xnu-boot.img "$1/onclite-init-boot.img"
sha1sum onclite/out/onclite-xnu-boot.img
git add onclite/shim/build.sh && git commit -qm "onclite: ROOTIMG= RAM disk root (rd=md0) in the boot image" && git push -q origin HEAD && git log --oneline -1
