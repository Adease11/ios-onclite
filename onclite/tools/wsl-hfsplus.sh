#!/bin/bash
# Build and load hfsplus.ko for the running WSL kernel (6.18.58.1-microsoft-standard-WSL2 has no
# HFS+), from Microsoft's source at the matching tag and the running kernel's own config.
# Run as root. Only affects WSL.
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get install -y -qq build-essential flex bison bc libelf-dev libssl-dev dwarves >/dev/null 2>&1 || true
K=/usr/src/wsl-kernel
if [ ! -d $K ]; then
	git clone -q --depth 1 -b linux-msft-wsl-6.18.58.1 https://github.com/microsoft/WSL2-Linux-Kernel.git $K
fi
cd $K
zcat /proc/config.gz > .config
# hfsplus as a module (and its only dependency, nls)
scripts/config --module CONFIG_HFSPLUS_FS
make olddefconfig >/dev/null
grep -E '^CONFIG_HFSPLUS_FS|^CONFIG_LOCALVERSION=' .config
make -j"$(nproc)" modules_prepare >/dev/null 2>&1
make -j"$(nproc)" M=fs/hfsplus modules 2>&1 | tail -3
modinfo fs/hfsplus/hfsplus.ko | grep -E 'vermagic|depends'
echo "running: $(uname -r)"
mkdir -p /lib/modules/$(uname -r)/extra
cp fs/hfsplus/hfsplus.ko /lib/modules/$(uname -r)/extra/
insmod fs/hfsplus/hfsplus.ko 2>&1 || modprobe hfsplus
grep -i hfs /proc/filesystems
