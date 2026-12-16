#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
exec "$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/JingDrive.uproject" -run=pythonscript "-script=${1:-$PWD/Scripts/carart-materials.py}" -NullRHI -NoSound -unattended -NoSplash -stdout -FullStdOutLogOutput "-abslog=$PWD/Saved/QA/carartmat.log"
