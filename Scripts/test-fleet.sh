#!/bin/bash
# Compile the shared geometric envelope audit once for the entire garage.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -f "$work/audit" "$work/clearance"; rmdir "$work"' EXIT
clang++ -std=c++20 -O2 -ISource/JingDrive Scripts/audit-carart.cpp Source/JingDrive/DriveSim.cpp -o "$work/audit"
"$work/audit" 0 | tee Docs/CarArtCheck.txt
for car in {1..11}; do "$work/audit" "$car"; done | tee "$work/clearance"
cp "$work/clearance" Docs/Dynamics-fleet-clearance.txt
