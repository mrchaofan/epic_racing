#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/studio
for mode in JDBrakeTest JDDriftTest JDBurnTest JDDirtTest; do
  log="Saved/QA/studio/$mode.log"
  Scripts/play.sh "-$mode" -JDRoadCheck -NoSound -unattended -NoScreenMessages -stdout -FullStdOutLogOutput >"$log" 2>&1
  grep -E 'JD 0-100|JD 100-0|JD handling|JD capture|JD lanes' "$log"
done
for mode in JDBrakeTest JDDriftTest JDBurnTest JDDirtTest; do
  grep -q 'JD handling .* PASS' "Saved/QA/studio/$mode.log"
done
