#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/time
log=Saved/QA/time/impact.log
Scripts/play.sh -JDCrashTest -NoScreenMessages -JDRoadCheck -NoSound -unattended -stdout -FullStdOutLogOutput "$@" > "$log" 2>&1
grep -E 'JD (collision|crash|report|service|capture|frame budget)' "$log"
grep -q 'JD crash PASS' "$log"
! grep -Ei 'Failed to compile Material|LogMaterial: (Error|Warning)|Fatal error:|Ensure condition failed' "$log"
