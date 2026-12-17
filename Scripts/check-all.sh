#!/bin/bash
# Use one game process at a time for comparable frame times.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/studio
rc=0
for mode in title titlepad titlemouse crashperf crashperfnight smooth smoothnight crash props curb cycle night inputs survey patrol race service west northloop southloop bridge bridgenight bridgeflow traffic tour drive brake highway drift powercircle gripcircle burn dirt; do
    log="Saved/QA/studio/check-$mode.log"
    if Scripts/check-package.sh "$mode" "$@" >"$log" 2>&1; then
        echo "$mode PASS"
    else
        echo "$mode FAIL, see $log"
        rc=1
    fi
done
if [[ "$rc" == 0 ]]; then
    cat Docs/Packaged-JD{TitleTest,TitleTestPad,TitleTestMouse,CrashTest,CrashTestImpact,CrashTestImpactNight,CrashTestProps,CrashTestCurb,LightTest,SurveyNight,Inputs,Survey,Test,ServiceTest,WestLayersTest,NorthLoopTest,SouthLoopTest,BrakeTest,HighSpeedTest,DriftTest,PowerCircleTest,GripCircleTest,BurnTest,DirtTest,PatrolTest,RaceTest,BridgeRaceTest,BridgeRaceTestNight,BridgeTrafficTest,TrafficCheck,RouteTest,RaceTestSmooth,RaceTestSmoothNight}.log > Docs/Packaged.log
fi
exit "$rc"
