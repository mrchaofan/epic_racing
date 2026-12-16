#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
mkdir -p Release
"$engine/Build/BatchFiles/RunUAT.sh" BuildCookRun "-project=$PWD/JingDrive.uproject" -nop4 -unattended -utf8output \
  -platform=Mac -architecture=arm64 -clientconfig=Development -build -cook -stage -pak \
   -nocompileeditor -skipbuildeditor -map=/Engine/Maps/Entry -nodebuginfo "$@"
Scripts/export-app.sh
