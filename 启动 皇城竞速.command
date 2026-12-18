#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
for app in "$PWD/Release/Shipping/Mac/Capital Racing.app" "$PWD/Release/Mac/Capital Racing.app"; do
    if [[ -f "$app/Contents/Info.plist" ]]; then
        exec /usr/bin/open "$app" --args -windowed -ResX=1280 -ResY=720 -NoSplash
    fi
done
if [[ ! -f Binaries/Mac/libUnrealEditor-JingDrive.dylib ]]; then Scripts/build.sh; fi
exec Scripts/play.sh
