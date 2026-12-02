#!/bin/bash
# Download a run's kernel, check it has the onclite GICv2 code, build the recovery boot image,
# copy it to Windows. usage: build-image.sh RUN_ID WINDOWS_OUT_DIR
set -e
RUN=$1; OUTW=$2
ME=$(gh api user --jq .login)
cd ~/ios-onclite
rm -rf xnu/out && mkdir -p xnu/out
gh run download "$RUN" -R "$ME/ios-onclite" -n xnu-kernel -D xnu/out
K=$HOME/ios-onclite/xnu/out/kernel.development.sweet
set -o pipefail
ls -l $K
echo "GICv2 symbols / strings in the kernel:"
strings $K | grep -c 'onclite GICv2' || true
grep -c sweet_gic2_ack <(llvm-nm $K 2>/dev/null || aarch64-linux-gnu-nm $K 2>/dev/null || true) || true
bash onclite/shim/build.sh "$K" 2>&1 | tail -3
cp onclite/out/onclite-xnu-boot.img "$OUTW/"
sha1sum onclite/out/onclite-xnu-boot.img
