#!/bin/bash
# usage: gh-run.sh status|watch|log RUN_ID
ME=$(gh api user --jq .login)
R="$ME/ios-onclite"
case "$1" in
status)	gh run view "$2" -R "$R" 2>&1 | head -30 ;;
watch)	gh run watch "$2" -R "$R" --exit-status --interval 60 >/dev/null 2>&1; echo "EXIT=$?"
	gh run view "$2" -R "$R" 2>&1 | head -30 ;;
log)	gh run view "$2" -R "$R" --log-failed 2>&1 | grep -E 'error|Error|FAILED|fatal|\*\*\*' | grep -v 'warning' | head -60 ;;
download) mkdir -p ~/ios-onclite/xnu/out && gh run download "$2" -R "$R" -n xnu-kernel -D ~/ios-onclite/xnu/out
	ls -la ~/ios-onclite/xnu/out; file ~/ios-onclite/xnu/out/* | cut -c1-160 ;;
buildtree) rm -rf ~/xnu-tree && mkdir -p ~/xnu-tree && gh run download "$2" -R "$R" -n xnu-buildtree -D ~/xnu-tree
	cd ~/xnu-tree && tar xzf buildtree.tgz && rm buildtree.tgz && ls && du -sh xnu ;;
steps)	gh run view "$2" -R "$R" --json jobs --jq '.jobs[0] | "job: \(.status) started \(.startedAt)", (.steps[] | "  \(.name): \(.status) \(.conclusion)")' ;;
rerun)	gh run cancel "$2" -R "$R" >/dev/null 2>&1 || true; sleep 20
	gh workflow run xnu.yml -R "$R" --ref topaz; sleep 15
	gh run list -R "$R" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"' ;;
cancel-log) gh run cancel "$2" -R "$R" >/dev/null 2>&1 || true; sleep 25
	gh run view "$2" -R "$R" --log 2>/dev/null | grep -E 'Deps' | grep -vE 'Already|Warning: .* is already installed' | tail -40 | cut -c1-200 ;;
artifacts) gh api "repos/$R/actions/runs/$2/artifacts" --jq '.artifacts[] | "\(.name) \(.size_in_bytes)"' ;;
esac
