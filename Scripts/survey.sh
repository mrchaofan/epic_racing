#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA/studio Captures
exec Scripts/play.sh -JDSurvey -JDRoadCheck -NoSound -unattended -NoLoadingScreen -NoScreenMessages -stdout -FullStdOutLogOutput "$@" >Saved/QA/studio/survey.log 2>&1
