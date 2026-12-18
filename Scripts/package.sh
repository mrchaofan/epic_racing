#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
config=Development
if [[ "${1:-}" == --shipping ]]; then
  shift
  config=Shipping
fi
mkdir -p Release
"$engine/Build/BatchFiles/RunUAT.sh" BuildCookRun "-project=$PWD/JingDrive.uproject" -nop4 -unattended -utf8output \
  -platform=Mac -architecture=arm64 "-clientconfig=$config" -build -cook -stage -pak -compressed \
   -nocompileeditor -skipbuildeditor -map=/Engine/Maps/Entry -nodebuginfo "$@"
Scripts/export-app.sh "$config"
