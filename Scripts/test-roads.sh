#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
testbin=$(mktemp -d)
trap 'rm -rf "$testbin"' EXIT
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/JingDrive Source/JingDrive/Roads.cpp Tests/RoadCheck.cpp -o "$testbin/test"
"$testbin/test" Data/Roads.csv | tee Docs/CityCheck.txt
python3 Scripts/roads-map.py
if [[ "$(uname -s)" == Darwin ]]; then
    sips -s format png Docs/CityMap.svg --out Docs/CityMap.png >/dev/null
fi
