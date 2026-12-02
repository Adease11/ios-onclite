#!/bin/bash
# Which sweet/topaz drivers exist in the patched xnu, which MMIO they hard-code and which boot-args gate them.
cd ~/xnu-tree/xnu
echo "== driver files"
ls iokit/Kernel/arm/ | grep -iE 'sweet|topaz' | tr '\n' ' '; echo
ls bsd/dev | grep -iE 'sweet|topaz' | tr '\n' ' '; echo
F=$(ls iokit/Kernel/arm/Sweet* iokit/Kernel/arm/Topaz* bsd/dev/sweet* bsd/dev/topaz* osfmk/arm64/sweet* osfmk/arm64/topaz* pexpert/arm/*sweet* pexpert/arm/*topaz* 2>/dev/null)
echo "== boot-args"
grep -ohE 'PE_parse_boot_argn\("[a-z_0-9-]+"' $F | sed 's/PE_parse_boot_argn("//; s/"$//' | sort | uniq | tr '\n' ' '; echo
echo "== hard-coded physical addresses (0x0..0x1fffffff, 7+ hex digits)"
grep -nE '0x0?[0-9a-fA-F]{7}UL?L?\b' $F | grep -viE 'mask|flag|magic|0xffff|0x7fff' | cut -c1-150 | head -50
echo "== serial"
grep -rln 'serial_init\b' osfmk pexpert | head; grep -n 'serial' pexpert/arm/pe_serial.c 2>/dev/null | grep -iE 'sweet|topaz|geni|qup|0x' | head -10
