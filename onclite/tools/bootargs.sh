#!/bin/bash
# Show each hardware-driver boot-arg with its default and the line that reads it.
cd ~/xnu-tree/xnu
F=$(ls iokit/Kernel/arm/Sweet* iokit/Kernel/arm/Topaz* bsd/dev/sweet* bsd/dev/topaz* pexpert/arm/*.c 2>/dev/null)
for a in sweethw sweettouch sweetkeys sweetusb sweetbattery sweetchg sweetcpufreq sweetsample sweetbusy modem wifi gpu adsp sweetbl sweetaccel ufsroot; do
	echo "== $a"
	grep -nE "PE_parse_boot_argn\(\"$a\"" $F | cut -c1-170 | head -3
	f=$(grep -lE "PE_parse_boot_argn\(\"$a\"" $F | head -1)
	[ -n "$f" ] && grep -nE "PE_parse_boot_argn\(\"$a\"" -B3 "$f" | grep -E '= *[0-9]+;|static|uint32_t|int ' | cut -c1-150 | head -3
done
