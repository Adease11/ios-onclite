#!/bin/bash
# Start the xnu.yml kernel build on the fork (topaz branch, workflow defaults) and print the run.
set -e
ME=$(gh api user --jq .login)
R="$ME/ios-onclite"
echo "defaults:"; sed -n '/inputs:/,/push:/p' ~/ios-onclite/.github/workflows/xnu.yml | grep -E 'default' | sed 's/^ */  /'
gh workflow run xnu.yml -R "$R" --ref topaz
sleep 10
gh run list -R "$R" --workflow xnu.yml --limit 1 --json databaseId,status,url,createdAt \
	--jq '.[0] | "run=\(.databaseId) status=\(.status) created=\(.createdAt)"'
