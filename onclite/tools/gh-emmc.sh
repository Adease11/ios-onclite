#!/bin/bash
# onclite_emmc.c + IOKitBSDInit hook -> xnu/patches/0991-onclite-emmc.patch; mkadt node; push; build.
set -e
cd ~/xnu-tree/xnu
git add -N bsd/dev/onclite_emmc.c 2>/dev/null || true
P=~/ios-onclite/xnu/patches/0991-onclite-emmc.patch
{
	echo "From: onclite"
	echo "Subject: [PATCH] onclite: read-only eMMC root device for the Redmi 7 (SDM632)"
	echo
	echo "bsd/dev/onclite_emmc.c redoes LK's SDCC1 bring-up (LK puts the eMMC to sleep and turns"
	echo "the SDHCI mode off before it starts a kernel) and exposes one GPT partition (emmcroot=,"
	echo "default userdata) as /dev/emmcroot0, polled PIO, read-only. rd=emmcroot0 roots on it."
	echo "boot-arg emmctest=1/2: self-test that encodes the bring-up stage in the time before a"
	echo "PS_HOLD reset (read from the PC, no screen photo needed). Needs the ADT node /onclite-emmc."
	echo "---"
	git diff -- bsd/conf/files iokit/bsddev/IOKitBSDInit.cpp bsd/dev/onclite_emmc.c
} > "$P"
git diff --stat -- bsd/conf/files iokit/bsddev/IOKitBSDInit.cpp bsd/dev/onclite_emmc.c
cd ~/ios-onclite
sed -i 's/\r$//' tools/mkadt.py
python3 tools/mkadt.py /tmp/t.adt --onclite --dump 2>&1 | grep -A3 'onclite-emmc' | head -4
git add "$P" tools/mkadt.py
git commit -q -m "xnu: onclite read-only eMMC root device + emmctest self-test (0991); ADT /onclite-emmc"
git push -q origin HEAD
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"'
