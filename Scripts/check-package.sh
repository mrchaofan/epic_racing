#!/bin/bash
# Each mode validates only shots emitted by the current launch. A clean sprint
# is a valid finish, the speeding case covers pursuit and arrest independently.
set -euo pipefail
cd "$(dirname "$0")/.."
app="Release/Mac/Capital Racing.app"
mkdir -p Saved/QA Captures/Packaged
/usr/bin/codesign --verify "$app"
exe="$app/Contents/MacOS/JingDrive"
variant=""
flags=(-NoScreenMessages)
case "${1:-inputs}" in
    crash) mode=JDCrashTest ;;
    crashperf) mode=JDCrashTest; variant=Impact; flags+=(-JDNoShots -JDHour=14.35 -JDLockTime) ;;
    crashperfnight) mode=JDCrashTest; variant=ImpactNight; flags+=(-JDNoShots -JDHour=22 -JDLockTime) ;;
    props) mode=JDCrashTest; variant=Props; flags+=(-JDPropTest -JDNoShots) ;;
    curb) mode=JDCrashTest; variant=Curb; flags+=(-JDCurbTest -JDNoShots) ;;
    # Losing window focus flushes held keys in UE. Keep the replay's
    # viewport offscreen so a desktop focus change cannot release W or S.
    inputs) mode=JDInputs; flags+=(-RenderOffscreen) ;;
    title) mode=JDTitleTest; flags+=(-RenderOffscreen) ;;
    titlepad) mode=JDTitleTest; variant=Pad; flags+=(-JDTitlePad -RenderOffscreen) ;;
    titlemouse) mode=JDTitleTest; variant=Mouse; flags+=(-JDTitleMouse -RenderOffscreen) ;;
    powercircle) mode=JDPowerCircleTest ;;
    keycircle) mode=JDKeyCircleTest ;;
    gripcircle) mode=JDGripCircleTest ;;
    race) mode=JDRaceTest ;;
    service) mode=JDServiceTest; flags+=(-RenderOffscreen) ;;
    west) mode=JDWestLayersTest ;;
    northloop) mode=JDNorthLoopTest ;;
    southloop) mode=JDSouthLoopTest ;;
    bridge) mode=JDBridgeRaceTest ;;
    bridgenight) mode=JDBridgeRaceTest; variant=Night; flags+=(-JDHour=22 -JDLockTime) ;;
    bridgeflow) mode=JDBridgeTrafficTest ;;
    patrol) mode=JDPatrolTest ;;
    traffic) mode=JDTrafficCheck ;;
    tour) mode=JDRouteTest ;;
    survey) mode=JDSurvey ;;
    drive) mode=JDTest ;;
    cycle) mode=JDLightTest ;;
    night) mode=JDSurvey; variant=Night; flags+=(-JDHour=22 -JDLockTime) ;;
    smooth) mode=JDRaceTest; variant=Smooth; flags+=(-JDNoShots -JDHour=14.35 -JDLockTime) ;;
    smoothnight) mode=JDRaceTest; variant=SmoothNight; flags+=(-JDNoShots -JDHour=22 -JDLockTime) ;;
    brake) mode=JDBrakeTest ;;
    highway) mode=JDHighSpeedTest ;;
    corner) mode=JDCornerTest; flags+=(-RenderOffscreen) ;;
    drift) mode=JDDriftTest ;;
    donut) mode=JDDonutTest ;;
    donutsport) mode=JDDonutTest; variant=Sport; flags+=(-JDSportTCTest) ;;
    burn) mode=JDBurnTest ;;
    dirt) mode=JDDirtTest ;;
    *) echo "Use title, titlepad, titlemouse, powercircle, keycircle, gripcircle, crash, crashperf, crashperfnight, props, curb, inputs, race, bridge, bridgenight, bridgeflow, northloop, southloop, west, service, patrol, traffic, tour, survey, drive, brake, highway, corner, drift, donut, donutsport, burn, dirt, cycle, night, smooth or smoothnight" >&2; exit 2 ;;
esac
if [[ $# -gt 0 ]]; then shift; fi
log="Saved/QA/packaged-$mode$variant.log"
dest="${JD_CAPTURE_DEST:-Captures/Packaged}"
mkdir -p "$dest"
if [[ -n "$variant" ]]; then dest="$dest/$variant"; mkdir -p "$dest"; fi
stamp=$(mktemp)
trap 'rm -f "$stamp"' EXIT
# Bound the run even if the engine stops advancing its simulation clock.
/usr/bin/perl -e 'alarm shift; exec @ARGV or die $!;' 600 "$exe" \
    -windowed -ResX=1280 -ResY=720 "-$mode" "${flags[@]}" -JDRoadCheck -NoSplash \
    -unattended -stdout -FullStdOutLogOutput "$@" > "$log" 2>&1
grep -E 'JD (title|circle|respawn|loop|west|service|wreck|post-solve|camera clearance|slow frame|frame budget|street reflection|dent|collision|fixture|curb|repair|service|crash|traffic|bridge|elevated bridge|busted respawn|return to meet)|JD solar|JD time |JD city lighting|JD headlamps|JD low beams|JD lanes|JD guardrail|JD input|JD NA reverse|JD report|JD free drive|JD speeding|JD 0-100|JD 100-0|JD handling|QA generated|JingDrive READY|JD capture|LogExit: Exiting.' "$log" | tee "Docs/Packaged-$mode$variant.log"
grep -q 'JD solar clock .*sky 1 | parameters 1' "$log"
grep -q 'JD low beams car 0, masked 1, projector 1' "$log"
grep -q 'JD city lighting:' "$log"
grep -q 'JD fixture controls passed' "$log"
grep -q 'JD guardrail control passed' "$log"
expected=$(grep -c '^road,' Data/Roads.csv)
grep -q "JD lanes: $expected clear / 0 blocked" "$log"
src="$HOME/Library/Containers/com.YourCompany.JingDrive/Data/Library/Application Support/Epic/JingDrive/Saved/Captures"
if grep -Ei "JingDrive procedural fallback|Failed to compile Material|Failed to load.*(JD|Patrol|/Game/Art/)|Failed to find.*(JD|Patrol|/Game/Art/)|Fatal error:|Ensure condition failed" "$log"; then
  exit 1
fi
# The traffic validation loads the active pool. The default replays load the six fixed commuters.
expected_cars=21
if [[ "$mode" == JDTitleTest || "$mode" == JDTrafficCheck || "$mode" == JDBridgeTrafficTest || " ${flags[*]} $* " == *' -JDLocalTraffic '* ]]; then expected_cars=31; fi
test "$(grep -c 'material sections, batched body' "$log")" -eq "$expected_cars"
test "$(grep -cE 'Art/Patrol\.jdmesh, [0-9]+ material sections, batched body' "$log")" -eq 3
function collect_verified_captures(){
    for shot in "$@"; do
        test -s "$src/$shot" && test "$src/$shot" -nt "$stamp" || { echo "Missing new capture $shot"; exit 1; }
        cp "$src/$shot" "$dest/"
    done
}
if [[ "$mode" == JDPatrolTest || "$mode" == JDServiceTest ]]; then
    grep -q 'JD respawn image Wrecked.png 1672 x 941' "$log"
    grep -q 'JD respawn image Busted.png 1672 x 941' "$log"
    grep -q 'JD respawn resume | world paused 1 | real 5\.' "$log"
fi
case "$mode" in
    JDCrashTest)
        if [[ "$variant" == Props ]]; then
            grep -q 'JD fixture lamp PASS' "$log"
            grep -q 'JD fixture tree PASS' "$log"
            grep -q 'JD fixture barrier PASS' "$log"
            grep -q 'JD fixture city rail PASS' "$log"
            grep -q 'JD fixture mountain rail PASS' "$log"
            grep -q 'JD fixture lookout rail PASS' "$log"
            grep -q 'JD fixture practice rail PASS' "$log"
            grep -q 'JD fixture flight PASS' "$log"
            test "$(grep -c 'JD collision .* | fixture |' "$log")" -eq 7
            ! grep -Eq 'JD fixture .* FAIL|JD dent |JD capture ' "$log" || exit 1
            exit 0
        fi
        if [[ "$variant" == Curb ]]; then
            grep -q 'JD curb crawl PASS' "$log"
            grep -q 'JD curb descent PASS' "$log"
            grep -q 'JD curb PASS' "$log"
            exit 0
        fi
        grep -q 'JD camera clearance PASS' "$log"
        grep -q 'JD crash patrol health notice PASS' "$log"
        grep -q 'JD crash PASS' "$log"
        grep -q 'JD dent hull=0 .*moved=[1-9]' "$log"
        grep -q 'JD dent hull=12 .*moved=[1-9]' "$log"
        grep -q 'JD repair hull=0 restored=[1-9]' "$log"
        grep -q 'JD collision .*wall' "$log"
        if [[ -z "$variant" ]]; then
            collect_verified_captures {Collision,DamageHUD,DamageHUDExpired,Dent,Repaired,Barrier}.png
        else
            ! grep -q 'JD capture ' "$log" || exit 1
        fi
        collect_verified_captures Crash.txt ;;
    JDLightTest)
        grep -q 'JD time PASS' "$log"
        collect_verified_captures {SunDrive,Sunset,Twilight,NightDrive,NightFront,NightRear,NightBeam,NightMotion,Dawn,Noon}.png ;;
    JDInputs)
        test "$(grep -c 'JD input PASS' "$log")" -eq 84
        ! grep -q 'JD input FAIL' "$log" || exit 1
        grep -q 'JD input COMPLETE' "$log"
        grep -q 'JD NA reverse gear -1' "$log"
        for i in {0..11}; do
            printf -v n "%02d" "$i"
            collect_verified_captures {Fleet,Front,Side}"$n".png
        done
        collect_verified_captures Miata{Lens,Brake,Reverse}.png Look{Left,Diagonal}.png DriverAssists.png PauseMenu.png ;;
    JDTitleTest)
        grep -q 'JD title open 1 | poster 1 | logo 1 | prompt 1' "$log"
        grep -q 'JD title playback PASS' "$log"
        grep -q 'JD title continue PASS' "$log"
        collect_verified_captures Title{Early,Later,Loop,City}.png ;;
    JDPowerCircleTest|JDGripCircleTest|JDKeyCircleTest)
        prefix=PowerCircle
        if [[ "$mode" == JDGripCircleTest ]]; then prefix=GripCircle; fi
        if [[ "$mode" == JDKeyCircleTest ]]; then
            prefix=KeyCircle
            grep -q 'JD circle KeyCircle PASS | TC 1 ESC 0 ABS 1 .*impacts 0' "$log"
        fi
        grep -q "JD circle $prefix PASS" "$log"
        collect_verified_captures "$prefix"{Drive,Slide,Line}.png ;;
    JDCornerTest)
        grep -q 'JD handling Corner PASS' "$log"
        collect_verified_captures CornerSlide.png CornerExit.png ;;
    JDHighSpeedTest)
        grep -q 'JD handling launch PASS' "$log"
        grep -q 'JD handling highway PASS' "$log"
        collect_verified_captures HighSpeed.png ;;
    JDBrakeTest|JDDriftTest|JDDonutTest|JDBurnTest|JDDirtTest)
        grep -q 'JD handling .* PASS' "$log"
        case "$mode" in
            JDBrakeTest) collect_verified_captures BrakeMarks.png ;;
            JDDriftTest) collect_verified_captures PowerSlide.png DriftTracks.png ;;
            JDDonutTest) collect_verified_captures Donut.png ;;
            JDBurnTest) collect_verified_captures Burnout.png ;;
            JDDirtTest) collect_verified_captures Dirt.png ;;
        esac ;;
    JDRaceTest)
        grep -q 'passed 9/9 | result 1' "$log"
        if [[ -z "$variant" ]]; then
            collect_verified_captures {Countdown,Sprint,WangjingRoad,Finish}.png Sprint.{csv,txt}
        else
            ! grep -q 'JD capture ' "$log" || exit 1
            collect_verified_captures Smooth.{csv,txt}
        fi ;;
    JDServiceTest)
        grep -q 'JD service meet PASS' "$log"
        grep -q 'JD service roadside PASS' "$log"
        grep -q 'JD respawn held confirm PASS' "$log"
        grep -q 'JD wreck respawn PASS' "$log"
        grep -q 'JD service check PASS' "$log"
        test "$(grep -c 'JD service crossing' "$log")" -eq 2
        collect_verified_captures {ServiceMap,MeetRepair,ServiceGate,RoadsideRepair,WreckedEarly,Wrecked,WreckReturn}.png ;;
    JDWestLayersTest)
        grep -q 'JD west underpass PASS' "$log"
        grep -q 'JD west ascent PASS' "$log"
        grep -q 'JD west descent PASS' "$log"
        collect_verified_captures {Underpass,WestAscent,WestDescent}.png ;;
    JDNorthLoopTest|JDSouthLoopTest)
        prefix=North
        if [[ "$mode" == JDSouthLoopTest ]]; then prefix=South; fi
        grep -q "JD loop entry PASS | $prefix" "$log"
        grep -q "JD loop lap PASS | $prefix" "$log"
        grep -q "JD loop finish PASS | $prefix" "$log"
        grep -q 'QA generated inputs .*impacts 0 .*result 1' "$log"
        collect_verified_captures "$prefix"{Map,Entry,Bend,Deck,Lap,Finish}.png "${prefix}Loop".{csv,txt} ;;
    JDBridgeRaceTest)
        grep -q 'JD elevated bridge visuals:' "$log"
        if [[ "$expected_cars" == 21 ]]; then grep -q 'JD bridge replay | civilian traffic off' "$log"; fi
        grep -q 'JD bridge entry PASS' "$log"
        grep -q 'JD bridge race PASS' "$log"
        grep -q 'JD bridge exit PASS' "$log"
        grep -q 'QA generated inputs .*impacts 0 .*result 1' "$log"
        collect_verified_captures Bridge{Map,Approach,Entry,Countdown,Sprint,Bend,Finish}.png BridgeRace.{csv,txt} ;;
    JDBridgeTrafficTest)
        grep -q 'JD bridge traffic PASS' "$log"
        collect_verified_captures BridgeTraffic.png ;;
    JDRouteTest)
        grep -q 'JD free drive to 798 PASS .*heat 0' "$log"
        collect_verified_captures ArtMap.png CafeArrival.png ArtTour.{csv,txt} ;;
    JDPatrolTest)
        grep -q 'JD speeding pursuit and stop PASS' "$log"
        grep -q 'JD busted respawn PASS' "$log"
        collect_verified_captures {Pursuit,Siren,BustedEarly,Busted,BustedRespawn}.png PatrolTest.{csv,txt} ;;
    JDTrafficCheck)
        grep -q 'JD traffic contact PASS | slot 19' "$log" ;;
    JDSurvey)
        collect_verified_captures {Street,Headlight,TailLight,Registration,Rim,Patrol,Wangjing,Campus,Soho,North,South,CityEdge,ArtPark,Cafe,Factory,Train,PatrolSide,Arts,Wall,Foothills,Ridge,MountainBend,RetailCourt,BridgePanorama,WestInterchange,HutongDeck,HutongGate,HutongTurn,HutongCrossing,HutongLane,HutongRoofs}.png ;;
    JDTest)
        collect_verified_captures {Arrival,E46,Nose,District,GarageBefore,GarageAfter,Map,Drive,Telemetry,Reverse}.png Drive.{csv,txt} ;;
esac
