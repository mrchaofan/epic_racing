#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA Captures
mode=JDTest
if [ "${1:-}" = race ]; then mode=JDRaceTest; shift; fi
exec Scripts/play.sh "-$mode" -JDRoadCheck -unattended -NoLoadingScreen -NoScreenMessages -stdout -FullStdOutLogOutput "$@" >"Saved/QA/$mode.log" 2>&1
