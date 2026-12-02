#!/bin/bash
# Hard-coded MMIO in the sweet/topaz drivers that run by default, and the defaults of the other switches.
cd ~/xnu-tree/xnu
for f in bsd/dev/sweet_cpufreq.c bsd/dev/sweet_spmi.c bsd/dev/sweet_touch.c bsd/dev/sweet_keys.c bsd/dev/sweet_usb.c \
	iokit/Kernel/arm/SweetFramebuffer.cpp iokit/Kernel/arm/SweetBattery.cpp iokit/Kernel/arm/SweetPlatformExpert.cpp \
	bsd/dev/sweet_i2c1.c bsd/dev/sweet_rpmh.c; do
	echo "== $f: $(grep -cE 'ml_io_map' $f) ml_io_map"
	grep -noE '0x0?[0-9a-fA-F]{6,8}(UL|ULL|U)?' $f | grep -vE '0x(ff|7f|80000|ffff)' | sort -u -t: -k2 | head -8 | tr '\n' ' '; echo
done
echo "== defaults"
grep -nE 'int enabled|uint32_t enabled|enabled = ' bsd/dev/sweet_touch.c bsd/dev/sweet_keys.c bsd/dev/sweet_usb.c | head
grep -nE 'accelOn|sweetfb_direct|direct = ' iokit/Kernel/arm/SweetFramebuffer.cpp | head -6
