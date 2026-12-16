#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/time Captures
log=Saved/QA/time/driver.log
Scripts/play.sh -JDLightTest -JDRoadCheck -NoSound -unattended -NoScreenMessages -stdout -FullStdOutLogOutput > "$log" 2>&1
grep -E 'JD time |JD capture|JD solar|JD lanes|JD low beams|JD night' "$log"
grep -q 'JD time PASS' "$log"
! grep -Ei 'Failed to compile Material|LogMaterial: (Error|Warning)|Fatal error:' "$log"
