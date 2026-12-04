#!/bin/bash
# How sweet_ufs.c plugs into xnu: functions, device switch, root selection, callers.
cd ~/xnu-tree/xnu
wc -l bsd/dev/sweet_ufs.c
grep -nE '^[a-z_].*\(|bdevsw|cdevsw|devfs_make|IOMedia|rootdev|ufsroot|PE_parse_boot_argn|SecureDTLookupEntry|ml_io_map|"SWEET UFS' bsd/dev/sweet_ufs.c | cut -c1-160 | head -90
echo "== callers / build integration"
grep -rn 'sweet_ufs' --include=*.c --include=*.cpp --include=*.h --include='files*' . | grep -v '^./bsd/dev/sweet_ufs.c' | cut -c1-170 | head -20
