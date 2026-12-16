#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tool="$(mktemp -t jdtyres)"
trap 'rm -f "$tool"' EXIT
clang++ -std=c++20 -O2 -ISource/JingDrive Tests/TyreEffectsTests.cpp Source/JingDrive/{DriveSim,Roads}.cpp -o "$tool"
"$tool" | tee Docs/TyreCheck.txt
