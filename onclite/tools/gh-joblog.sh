#!/bin/bash
# Tail of the raw job log of a run (works for cancelled runs too). usage: gh-joblog.sh RUN_ID [LINES]
ME=$(gh api user --jq .login)
R="$ME/ios-onclite"
JOB=$(gh api "repos/$R/actions/runs/$1/jobs" --jq '.jobs[0].id')
echo "job $JOB: $(gh api "repos/$R/actions/runs/$1/jobs" --jq '.jobs[0] | "\(.status) \(.conclusion)"')"
gh api "repos/$R/actions/jobs/$JOB/logs" 2>&1 | sed 's/^[0-9T:.-]*Z //' | grep -vE '^\s*$' | tail -"${2:-40}" | cut -c1-200
