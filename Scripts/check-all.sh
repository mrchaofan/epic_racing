#!/bin/bash
# Use one game process at a time for comparable frame times.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/studio
rc=0
for mode in crashperf crashperfnight smooth smoothnight crash props cycle night inputs survey patrol race tour drive brake drift burn dirt; do
    log="Saved/QA/studio/check-$mode.log"
    if Scripts/check-package.sh "$mode" "$@" >"$log" 2>&1; then
        echo "$mode PASS"
    else
        echo "$mode FAIL, see $log"
        rc=1
    fi
done
if [[ "$rc" == 0 ]]; then
    cat Docs/Packaged-JD{CrashTest,CrashTestImpact,CrashTestImpactNight,CrashTestProps,LightTest,SurveyNight,Inputs,Survey,Test,BrakeTest,DriftTest,BurnTest,DirtTest,PatrolTest,RaceTest,RouteTest,RaceTestSmooth,RaceTestSmoothNight}.log > Docs/Packaged.log
fi
exit "$rc"
