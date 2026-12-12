#!/bin/bash
# Real compile/link errors of a run's Build step. usage: gh-errors.sh RUN_ID
ME=$(gh api user --jq .login)
gh run view "$1" -R "$ME/ios-onclite" --log 2>/dev/null | awk -F'\t' '$2 == "Build" { sub(/^[0-9T:.-]*Z /, "", $3); print $3 }' > /tmp/build.log
wc -l < /tmp/build.log
grep -nE '(\.c|\.cpp|\.h|\.s):[0-9]+:[0-9]+: (fatal )?error:|Undefined symbols|ld: |\*\*\* \[|make.*Error [0-9]' /tmp/build.log | head -20 | cut -c1-220
echo "---- context of the first compile error"
n=$(grep -nE '(\.c|\.cpp|\.h):[0-9]+:[0-9]+: (fatal )?error:' /tmp/build.log | head -1 | cut -d: -f1)
[ -n "$n" ] && sed -n "$((n)),$((n+8))p" /tmp/build.log | cut -c1-220
