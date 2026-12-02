#!/bin/bash
# Copy the Windows-side onclite work into ~/ios-onclite/onclite and push it.
# usage: gh-sync.sh /mnt/c/.../ios-onclite "commit message"
set -e
SRC="$1"; MSG="$2"
cd ~/ios-onclite
cp "$SRC/board_onclite.h" "$SRC/PORT-onclite.md" onclite/
for d in "$SRC"/test*; do
	t=$(basename "$d"); mkdir -p onclite/$t
	for f in "$d"/*; do case "$(basename "$f")" in out) ;; *) cp "$f" onclite/$t/ ;; esac; done
done
cp "$SRC"/tools/*.sh onclite/tools/ 2>/dev/null || true
sed -i 's|"../../dl/ios-sweet-main/shim/font.h"|"../../shim/font.h"|' onclite/test*/main.c
find onclite -type f \( -name '*.sh' -o -name '*.c' -o -name '*.S' -o -name '*.ld' -o -name '*.md' -o -name '*.h' -o -name '*.py' \) -exec sed -i 's/\r$//' {} +
git add onclite
git commit -q -m "$MSG" && git push -q origin HEAD
git log --oneline -1
