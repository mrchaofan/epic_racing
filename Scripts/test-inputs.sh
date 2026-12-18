#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA Captures
# Preserve injected key holds if another desktop window gains focus.
Scripts/play.sh -JDInputs -RenderOffscreen -JDRoadCheck -unattended -NoSound -stdout -FullStdOutLogOutput "$@" > Saved/QA/inputs.log 2>&1
grep 'JD input\|JD lanes\|JD guardrail' Saved/QA/inputs.log | tee Docs/Inputs.log
test "$(grep -c 'JD input PASS' Docs/Inputs.log)" -eq 84
! grep -q 'JD input FAIL' Docs/Inputs.log || exit 1
grep -q 'JD input COMPLETE' Docs/Inputs.log
