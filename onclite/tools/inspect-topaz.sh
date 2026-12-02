#!/bin/bash
# What ios-topaz (the base of this port) contains, through the GitHub API.
R=MakrSas/ios-topaz
B=topaz
gh api repos/$R --jq '"size_kb=\(.size) license=\(.license.spdx_id) visibility=\(.visibility)"'
echo "WORKFLOWS: $(gh api "repos/$R/contents/.github/workflows?ref=$B" --jq '.[].name' | tr '\n' ' ')"
echo "PATCHES: $(gh api "repos/$R/contents/xnu/patches?ref=$B" --jq 'length')"
echo "SHIM: $(gh api "repos/$R/contents/shim?ref=$B" --jq '.[].name' | tr '\n' ' ')"
echo "TOOLS: $(gh api "repos/$R/contents/tools?ref=$B" --jq '.[].name' | tr '\n' ' ')"
echo "LAST COMMIT: $(gh api "repos/$R/commits?sha=$B&per_page=1" --jq '.[0].commit.committer.date')"
echo "GIC-related patches:"
gh api "repos/$R/contents/xnu/patches?ref=$B" --jq '.[].name' | grep -iE 'gic|smp|psci|cpu|v8|armv8|atomic|lse' | head -30
