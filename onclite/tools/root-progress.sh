#!/bin/bash
# Progress of build-root.sh: log tail, copied size vs source size.
date +%T
tail -4 /home/adem/iosroot/build.log
m=$(mount | grep -o '/tmp/tmp[^ ]*/root' | head -1)
if [ -n "$m" ]; then
	echo "copied so far: $(df -h --output=used "$m" | tail -1)"
fi
for s in os sysos appos; do
	d=$(mount | grep -o "/tmp/tmp[^ ]*/$s" | head -1)
	[ -n "$d" ] && echo "source $s: $(df -h --output=used "$d" 2>/dev/null | tail -1)"
done
pgrep -a rsync | head -1 | cut -c1-100
ls -l /home/adem/iosroot/*.simg 2>/dev/null
