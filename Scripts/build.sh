#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
exec "$engine/Build/BatchFiles/Mac/Build.sh" JingDriveEditor Mac Development "-Project=$PWD/JingDrive.uproject" -WaitMutex -MaxParallelActions=5 "$@"
