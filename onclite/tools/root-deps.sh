#!/bin/bash
# Tools for tools/mkiosroot.sh in WSL: hfsprogs, rsync, FUSE 3 and apfs-fuse (built from source).
# Run as root.
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get install -y -qq hfsprogs rsync fuse3 libfuse3-dev cmake g++ zlib1g-dev libbz2-dev libattr1-dev \
	android-sdk-libsparse-utils >/dev/null 2>&1 || apt-get install -y -qq hfsprogs rsync fuse3 libfuse3-dev cmake g++ zlib1g-dev libbz2-dev libattr1-dev
which mkfs.hfsplus fsck.hfsplus rsync img2simg 2>&1 | sed 's/^/  /'
ls -l /dev/fuse
if ! command -v apfs-fuse >/dev/null; then
	rm -rf /tmp/apfs-fuse && git clone -q --recursive https://github.com/sgan81/apfs-fuse.git /tmp/apfs-fuse
	cd /tmp/apfs-fuse && mkdir -p build && cd build && cmake .. -DUSE_FUSE3=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/dev/null && make -j"$(nproc)" 2>&1 | tail -2
	install -m 755 apfs-fuse apfsutil /usr/local/bin/
fi
command -v apfs-fuse && apfs-fuse 2>&1 | head -2
