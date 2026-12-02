#!/bin/bash
# Check the push, show how xnu.yml is triggered, enable Actions on the fork.
set -e
ME=$(gh api user --jq .login)
R="$ME/ios-onclite"
echo "remote head: $(gh api "repos/$R/commits/topaz" --jq '.sha[0:7] + " " + (.commit.message | split("\n")[0])')"
echo "--- xnu.yml triggers / inputs / runner:"
cd ~/ios-onclite
sed -n '1,40p' .github/workflows/xnu.yml | grep -nE 'on:|workflow_dispatch|push:|inputs:|runs-on|branches|paths|^\s+[a-z_]+:$' | head -30
echo "--- actions permissions before:"
gh api "repos/$R/actions/permissions" --jq '"enabled=\(.enabled) allowed=\(.allowed_actions // "-")"'
gh api -X PUT "repos/$R/actions/permissions" -F enabled=true -f allowed_actions=all >/dev/null
echo "--- after:"
gh api "repos/$R/actions/permissions" --jq '"enabled=\(.enabled) allowed=\(.allowed_actions // "-")"'
gh workflow list -R "$R" 2>&1 | head
