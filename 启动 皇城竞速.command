#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app="$PWD/Release/Mac/Capital Racing.app"
if [[ -x "$app/Contents/MacOS/JingDrive" ]]; then
    exec /usr/bin/open "$app" --args -windowed -ResX=1280 -ResY=720 -NoSplash
fi
if [[ ! -f Binaries/Mac/libUnrealEditor-JingDrive.dylib ]]; then Scripts/build.sh; fi
exec Scripts/play.sh
