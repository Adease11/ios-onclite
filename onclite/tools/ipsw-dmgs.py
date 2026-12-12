#!/usr/bin/env python3
"""Print the OS / SystemOS / AppOS disk image names of an IPSW (BuildManifest.plist), for iPhone10,3.
usage: ipsw-dmgs.py IPSW"""
import plistlib, sys, zipfile

z = zipfile.ZipFile(sys.argv[1])
m = plistlib.loads(z.read('BuildManifest.plist'))
for bi in m['BuildIdentities']:
    info = bi.get('Info', {})
    if info.get('DeviceClass', '').lower() != 'd22ap':
        continue
    if 'Erase' not in info.get('RestoreBehavior', ''):
        continue
    man = bi['Manifest']
    want = {'OS': 'OS', 'Cryptex1,SystemOS': 'SystemOS', 'Cryptex1,AppOS': 'AppOS'}
    for k, label in want.items():
        if k in man:
            print(label, man[k]['Info']['Path'])
    break
