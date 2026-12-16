#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tool="$(mktemp -t jdcarart)"
trap 'rm -f "$tool"' EXIT
clang++ -std=c++20 -O2 -ISource/JingDrive Scripts/audit-carart.cpp Source/JingDrive/DriveSim.cpp -o "$tool"
"$tool" "$@"
