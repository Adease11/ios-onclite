#!/bin/bash
# The iPhone X (D22AP) device tree, out of the IPSW unpacked earlier by HackiOS, for mkadt.py's /product.
# Apple artifact: kept in research/ (git-ignored).
set -e
export PATH="$PATH:$HOME/hakios/xnu-deps/host/bin"
mkdir -p ~/ios-onclite/research/ipsw-x
python3 ~/hakios/xnuloader/im4p.py ~/hakios/sysimage/DeviceTree.d22ap.im4p ~/ios-onclite/research/ipsw-x/d22ap.adt
ls -l ~/ios-onclite/research/ipsw-x/
cd ~/ios-onclite
grep -q '^research/' .gitignore || echo 'research/' >> .gitignore
python3 tools/mkadt.py onclite/out/onclite.adt --onclite --dump 2>&1 | grep -E 'product \{|product-type|product-name|warning|bytes' | head -5
