#!/bin/bash
# SweetFramebuffer onclite path -> xnu/patches/0992-onclite-display.patch; mkadt disp0 back; push; build.
set -e
cd ~/xnu-tree/xnu
P=~/ios-onclite/xnu/patches/0992-onclite-display.patch
{
	echo "From: onclite"
	echo "Subject: [PATCH] onclite: AppleCLCD on the Redmi 7 MDP5 (pipe RGB0), no topaz display hardware"
	echo
	echo "SweetFramebuffer pokes the topaz MDP (VIG0 0x5e05000, CTL0 0x5e02000), DSI (0x5e94000),"
	echo "INTF_1 (0x5e6b000) and starts the Adreno code unconditionally; on the SDM632 those addresses"
	echo "reset the SoC. With \"xiaomi,onclite\" in the root compatible, scan out through the msm8953"
	echo "MDP5 pipe RGB0 (0x01a15000, already a8r8g8b8 from the shim) latched by CTL0 (0x01a02000)"
	echo "flush 0x20008, and leave DSI/INTF/Adreno alone. Same flip/compose paths as topaz."
	echo "---"
	git diff -- iokit/Kernel/arm/SweetFramebuffer.cpp
} > "$P"
git diff --stat -- iokit/Kernel/arm/SweetFramebuffer.cpp
rm -rf /tmp/base && mkdir -p /tmp/base && git archive HEAD iokit/Kernel/arm/SweetFramebuffer.cpp | tar -x -C /tmp/base
(cd /tmp/base && git apply --check "$P") && echo "0992 applies cleanly on the base tree"
cd ~/ios-onclite
sed -i 's/\r$//' tools/mkadt.py
python3 tools/mkadt.py /tmp/t.adt --onclite --dump 2>&1 | grep -A6 'disp0' | grep -E 'canvas|disp0'
git add "$P" tools/mkadt.py
git commit -q -m "xnu: onclite AppleCLCD on MDP5 RGB0 (0992): flush CTL0-2 with the RGB0 bit (as test4)" || true
git push -q origin HEAD
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"'
