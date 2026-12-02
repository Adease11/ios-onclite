#!/bin/bash
# Apply the iig fix after every topaz patch (they go up to 0950), push, start the build.
set -e
cd ~/ios-onclite
if [ -f xnu/patches/0300-onclite-xcode16-iig-kernel-content.patch ]; then
	git mv xnu/patches/0300-onclite-xcode16-iig-kernel-content.patch xnu/patches/0999-onclite-xcode16-iig-kernel-content.patch
	git commit -q -m "xnu: apply the iig kernelContent fix last (0999)"
	git push -q origin HEAD
fi
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status \
	--jq '.[0] | "run=\(.databaseId) status=\(.status)"'
