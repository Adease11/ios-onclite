#!/bin/bash
# Regenerate 0991-onclite-emmc.patch (now with the bounded write path), check it, push, build.
set -e
cd ~/xnu-tree/xnu
git add -N bsd/dev/onclite_emmc.c 2>/dev/null || true
P=~/ios-onclite/xnu/patches/0991-onclite-emmc.patch
{
	echo "From: onclite"
	echo "Subject: [PATCH] onclite: eMMC root device for the Redmi 7 (SDM632)"
	echo
	echo "bsd/dev/onclite_emmc.c redoes LK's SDCC1 bring-up (LK puts the eMMC to sleep and turns"
	echo "the SDHCI mode off before it starts a kernel) and exposes one GPT partition (emmcroot=,"
	echo "default userdata) as /dev/emmcroot0, polled PIO. rd=emmcroot0 roots on it. Writes only"
	echo "with emmcrw=1, each one re-checked against the partition bounds before it is issued."
	echo "boot-arg emmctest=1/2: self-test that encodes the bring-up stage in the time before a"
	echo "PS_HOLD reset (read from the PC). Needs the ADT node /onclite-emmc."
	echo "---"
	git diff -- bsd/conf/files iokit/bsddev/IOKitBSDInit.cpp bsd/dev/onclite_emmc.c
} > "$P"
git reset -q bsd/dev/onclite_emmc.c
rm -rf /tmp/base && mkdir -p /tmp/base && git archive HEAD bsd/conf/files iokit/bsddev/IOKitBSDInit.cpp | tar -x -C /tmp/base
(cd /tmp/base && git apply --check "$P") && echo "0991 applies cleanly on the base tree"
grep -c 'write_sectors' "$P"
cd ~/ios-onclite
git add "$P"
git commit -q -m "xnu: onclite eMMC: bounded write path (emmcrw=1) (0991)"
git push -q origin HEAD
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"'
