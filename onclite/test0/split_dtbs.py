#!/usr/bin/env python3
"""Split the DTBs appended after a gzip kernel (Image.gz-dtb) into separate files.
usage: split_dtbs.py KERNEL OUTDIR"""
import struct, sys, os

data = open(sys.argv[1], 'rb').read()
out = sys.argv[2]
os.makedirs(out, exist_ok=True)
magic = b'\xd0\x0d\xfe\xed'
i, n = 0, 0
while True:
    i = data.find(magic, i)
    if i < 0:
        break
    size = struct.unpack('>I', data[i + 4:i + 8])[0]
    if 0x40 < size < 0x400000 and i + size <= len(data):
        path = os.path.join(out, 'dtb%02d.dtb' % n)
        open(path, 'wb').write(data[i:i + size])
        print(path, hex(i), size)
        n += 1
        i += size
    else:
        i += 4
print('dtbs:', n)
