#!/bin/bash
# list msm-id / board-id / model of each DTB given
for f in "$@"; do
	printf '%s msm=[%s] board=[%s] pmic=[%s] model=[%s]\n' "$(basename "$f")" \
		"$(fdtget -t i "$f" / qcom,msm-id 2>/dev/null | tr '\n' ' ')" \
		"$(fdtget -t i "$f" / qcom,board-id 2>/dev/null | tr '\n' ' ')" \
		"$(fdtget -t i "$f" / qcom,pmic-id 2>/dev/null | tr '\n' ' ')" \
		"$(fdtget "$f" / model 2>/dev/null)"
done
