#!/bin/bash
# Commit the workflow change and start a build.
set -e
cd ~/ios-onclite
sed -i 's/\r$//' .github/workflows/xnu.yml
python3 -c 'import yaml; yaml.safe_load(open(".github/workflows/xnu.yml")); print("yaml ok")'
git add .github/workflows/xnu.yml
git commit -qm 'ci: gum/ccache from their releases, bash built from source (no Intel bottles in Homebrew since Sep 2026)' || true
git push -q origin HEAD
git log --oneline -1
ME=$(gh api user --jq .login)
gh workflow run xnu.yml -R "$ME/ios-onclite" --ref topaz
sleep 15
gh run list -R "$ME/ios-onclite" --workflow xnu.yml --limit 1 --json databaseId,status --jq '.[0] | "run=\(.databaseId) status=\(.status)"'
