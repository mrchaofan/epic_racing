#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/studio
for mode in JDPatrolTest JDRouteTest; do
  Scripts/play.sh "-$mode" -JDRoadCheck -unattended -NoLoadingScreen -NoScreenMessages -NoSound -stdout -FullStdOutLogOutput >"Saved/QA/studio/$mode.log" 2>&1
  grep -E 'JD capture|JD free drive|JD speeding|JD busted respawn|JD lanes|JD report' "Saved/QA/studio/$mode.log"
  grep -q 'JD guardrail control passed' "Saved/QA/studio/$mode.log"
  grep -q "JD lanes: $(grep -c '^road,' Data/Roads.csv) clear / 0 blocked" "Saved/QA/studio/$mode.log"
done
grep -q 'JD speeding pursuit and stop PASS' Saved/QA/studio/JDPatrolTest.log
grep -q 'JD busted respawn PASS' Saved/QA/studio/JDPatrolTest.log
grep -q 'JD free drive to 798 PASS .*heat 0' Saved/QA/studio/JDRouteTest.log
