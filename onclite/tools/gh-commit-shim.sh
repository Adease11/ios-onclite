#!/bin/bash
# Commit the onclite shim and mkadt --onclite, copy the boot image to Windows for fastboot.
set -e
cd ~/ios-onclite
git add tools/mkadt.py onclite/shim .gitignore
git commit -q -m "onclite: shim (32 bpp splash, Gold CPU hand-off, GICv2 prep) and mkadt --onclite

First XNU boot attempt on the Redmi 7: still the topaz (GICv3) kernel, so it is expected
to stop at interrupt setup; the screen shows how far it gets." || echo "nothing to commit"
git push -q origin HEAD
git log --oneline -1
cp onclite/out/onclite-xnu-boot.img "$1/"
ls -l "$1/onclite-xnu-boot.img"
