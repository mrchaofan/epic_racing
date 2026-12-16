#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA Captures
Scripts/play.sh -JDInputs -JDRoadCheck -unattended -NoSound -stdout -FullStdOutLogOutput "$@" > Saved/QA/inputs.log 2>&1
grep 'JD input\|JD lanes\|JD guardrail' Saved/QA/inputs.log | tee Docs/Inputs.log
test "$(grep -c 'JD input PASS' Docs/Inputs.log)" -eq 39
grep -q 'JD input COMPLETE' Docs/Inputs.log
