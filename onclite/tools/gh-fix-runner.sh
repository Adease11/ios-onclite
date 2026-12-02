#!/bin/bash
# macos-14 runners are gone: build on macos-15-intel (Xcode 16) and add the iig fix from the
# Galaxy S7 port (wardevsa/ios-a5xelte, herolte, 0083-xcode27-iig-kernel-content.patch).
set -e
cd ~/ios-onclite
W=.github/workflows/xnu.yml
echo "--- how patches are applied:"
grep -nE 'patches/|git apply|patch -p' $W | head -8
echo "--- last patches:"; ls xnu/patches | tail -3
P=xnu/patches/0300-onclite-xcode16-iig-kernel-content.patch
curl -fsSL https://raw.githubusercontent.com/wardevsa/ios-a5xelte/herolte/xnu/patches/0083-xcode27-iig-kernel-content.patch -o $P
echo "--- patch $P touches:"; grep '^+++ ' $P
sed -i 's/^\(\s*\)runs-on: macos-14$/\1runs-on: macos-15-intel/' $W
# prefer an Xcode 15.x when the image has one, else the oldest
sed -i 's|^\(\s*\)XC=\$(ls -d /Applications/Xcode_\*\.app \| sort -V \| head -1)$|\1XC=$(ls -d /Applications/Xcode_15*.app 2>/dev/null \| sort -V \| tail -1)\n\1[ -n "$XC" ] \|\| XC=$(ls -d /Applications/Xcode_*.app \| sort -V \| head -1)|' $W
grep -nE 'runs-on|XC=' $W
git add $W $P
git commit -q -m "ci: build on macos-15-intel; add Xcode 16 iig IORPC.kernelContent fix

macos-14 is no longer offered ('macos-14-arm64-us-default' is not supported).
Patch taken from the Galaxy S7 port (wardevsa/ios-a5xelte, herolte, 0083)."
git push -q origin HEAD
git log --oneline -1
