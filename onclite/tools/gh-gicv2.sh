#!/bin/bash
# Turn the GICv2 edits in ~/xnu-tree/xnu into xnu/patches/0990-onclite-gicv2.patch, push, build.
set -e
cd ~/xnu-tree/xnu
echo "--- patch header style of an existing patch:"
head -12 ~/ios-onclite/xnu/patches/0081-topaz-armv8.0-no-lse-no-pan.patch | grep -E '^(diff|---|\+\+\+|From|Subject)' | head -4
P=~/ios-onclite/xnu/patches/0990-onclite-gicv2.patch
{
	echo "From: onclite"
	echo "Subject: [PATCH] onclite: GICv2 (QGIC2) interrupt path for the Redmi 7 (SDM632)"
	echo
	echo "Selected at boot when /arm-io/gic is compatible \"arm,gic-400\" (mkadt.py --onclite):"
	echo "memory-mapped GICD/GICC instead of GICv3 redistributors and ICC_* system registers."
	echo "pe_init_fiq() sets up each CPU's banked SGI/PPI state and CPU interface; sleh_irq()"
	echo "acks/EOIs through GICC_IAR/EOIR; SweetCPU::signalCPU() sends SGIs through GICD_SGIR."
	echo "GICv3 targets (sweet, topaz) are unchanged. Based on the Galaxy S7 port's GICv2 code"
	echo "(wardevsa/ios-a5xelte, herolte, 0086-a5xelte-gicv2-platform)."
	echo "---"
	git diff -- pexpert/arm/pe_fiq.c osfmk/arm64/sleh.c iokit/Kernel/arm/SweetCPU.cpp
} > "$P"
git diff --stat
# sanity: the patch must apply on the unmodified tree
git stash -q
git apply --check "$P" && echo "patch applies cleanly on the patched base"
git stash pop -q
cd ~/ios-onclite
git add "$P"
git commit -q -m "xnu: onclite GICv2 interrupt path (0990)"
git push -q origin HEAD
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"'
