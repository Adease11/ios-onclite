#!/bin/bash
# iOS 16.7.16 (20H392) iPhone X root for the Redmi 7 userdata partition. Run as root in WSL.
# Apple's files stay in ~adem/iosroot (never in git).
set -euo pipefail
H=/home/adem
W=$H/iosroot
IPSW=$H/ipsw/iPhone10,3_16.7.16_20H392_Restore.ipsw
R=$H/ios-onclite
mkdir -p $W && cd $W
for d in 087-86698-044.dmg 087-86593-047.dmg 087-86715-047.dmg; do
	[ -f $d ] || unzip -o -q "$IPSW" $d
done
ls -l *.dmg
IMG=$W/ios16-root.img
if [ ! -f $IMG ]; then
	echo "== mkiosroot $(date +%T)"
	bash $R/tools/mkiosroot.sh 087-86698-044.dmg 087-86593-047.dmg 087-86715-047.dmg $IMG 16G 2>&1 | tail -15
fi
echo "== fsck $(date +%T)"
fsck.hfsplus -fy $IMG 2>&1 | tail -3 || true
echo "== tweaks $(date +%T)"
mkdir -p /mnt/iosroot
mount -t hfsplus -o loop,force $IMG /mnt/iosroot
python3 $R/tools/sweet-root-tweaks.py /mnt/iosroot 2>&1 | tail -25
df -h /mnt/iosroot | tail -1
umount /mnt/iosroot
echo "== sparse $(date +%T)"
img2simg $IMG $W/ios16-root.simg
ls -l $IMG $W/ios16-root.simg
sha256sum $W/ios16-root.simg
echo "== done $(date +%T)"
