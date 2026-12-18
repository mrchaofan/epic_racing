#!/bin/bash
# Heavy off-axis and centred vehicle hits, using the same sweep as test-carart.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -f "$work/audit" "$work/log"; rmdir "$work"' EXIT
"${CXX:-clang++}" -std=c++20 -O3 -ISource/JingDrive Scripts/audit-carart.cpp Source/JingDrive/DriveSim.cpp -o "$work/audit"
echo "Full chassis steering range, Ackermann to parallel, suspension +/-7.2 cm, normal delta-v 25 m/s"
for id in {0..11} patrol; do
    key=Car$id; model=$id
    if [[ $id == patrol ]]; then key=Patrol; model=9; fi
    for spot in '1 0' '.91 .71' '.7 -.95' '-.91 .71' '-1 0'; do
        read -r x y <<< "$spot"
        if ! "$work/audit" "$model" "Content/Art/$key.jdmesh" "$x" "$y" 25 > "$work/log"; then
            cat "$work/log"
            exit 1
        fi
        if [[ "$spot" == '1 0' ]]; then grep -F 'rack +/-' "$work/log"; fi
        printf '%-7s %5s %5s  ' "$key" "$x" "$y"
        grep '^Envelope' "$work/log"
    done
done
