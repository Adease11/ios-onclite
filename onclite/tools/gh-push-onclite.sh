#!/bin/bash
# Clone the user's ios-onclite fork into ~/ios-onclite and add the Redmi 7 work under onclite/.
# Only sources and notes: no partition backups, no live FDT / phone-info (they carry the serial number),
# no build output, nothing of Apple's.
set -e
SRC="$1"			# Windows-side ios-onclite folder, as a /mnt/c path
ME=$(gh api user --jq .login)
ID=$(gh api user --jq .id)
cd ~
[ -d ios-onclite ] || gh repo clone "$ME/ios-onclite" ios-onclite -- --depth 50
cd ios-onclite
git config user.name "$ME"
git config user.email "$ID+$ME@users.noreply.github.com"

mkdir -p onclite
cp "$SRC/board_onclite.h" "$SRC/PORT-onclite.md" onclite/
for t in test0 test1 test2 test3; do
	mkdir -p onclite/$t
	for f in "$SRC/$t"/*; do
		case "$(basename "$f")" in out) ;; *) cp "$f" onclite/$t/ ;; esac
	done
done
mkdir -p onclite/tools
cp "$SRC/tools/inspect-topaz.sh" onclite/tools/
cp "$SRC/test0/split_dtbs.py" onclite/tools/ 2>/dev/null || true
# the tests include ios-sweet's font through ../../dl/ios-sweet-main/shim; in the repo it is ../../shim
sed -i 's|"../../dl/ios-sweet-main/shim/font.h"|"../../shim/font.h"|' onclite/test*/main.c
find onclite -type f \( -name '*.sh' -o -name '*.c' -o -name '*.S' -o -name '*.ld' -o -name '*.md' -o -name '*.h' -o -name '*.py' \) \
	-exec sed -i 's/\r$//' {} +
cat > onclite/.gitignore <<'EOF'
out/
*.img
*.dtb
backup*/
phone-info.txt
EOF
git add onclite
git status --short | head -40
git commit -q -m "onclite: Redmi 7 (SDM632) bring-up notes, board constants and boot tests 0-3

test0-3 run from the recovery partition (LK refuses fastboot boot):
splash framebuffer 24 bpp BGR at 0x90001000, GICv2, boot core Silver
without 16K pages, four Gold cores woken by PSCI CPU_ON with 16K pages." || echo "nothing to commit"
git push -q origin HEAD 2>&1 | tail -2
git log --oneline -1
