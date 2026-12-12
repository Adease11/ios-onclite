#!/bin/bash
# Log lines of one step of a run. usage: gh-steplog.sh RUN_ID STEP_NAME [LINES]
ME=$(gh api user --jq .login)
gh run view "$1" -R "$ME/ios-onclite" --log 2>/dev/null | awk -F'\t' -v s="$2" '$2 == s { sub(/^[0-9T:.-]*Z /, "", $3); print $3 }' |
	grep -vE '^\s*(HOMEBREW_|$)' | head -"${3:-60}" | cut -c1-180
