#!/bin/bash
# Fork ios-topaz into the user's account as ios-onclite (public), then show what exists.
set -e
ME=$(gh api user --jq .login)
if ! gh repo view "$ME/ios-onclite" >/dev/null 2>&1; then
	gh repo fork MakrSas/ios-topaz --fork-name ios-onclite --default-branch-only --clone=false
	sleep 8
fi
gh repo view "$ME/ios-onclite" --json name,visibility,defaultBranchRef,isFork \
	--jq '"\(.name) \(.visibility) branch=\(.defaultBranchRef.name) fork=\(.isFork)"'
