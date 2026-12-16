#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -f "$out/clock"; rmdir "$out"' EXIT
clang++ -std=c++20 -Wall -Wextra -Werror -O2 -ISource/JingDrive Tests/ClockTests.cpp -o "$out/clock"
"$out/clock" | tee Docs/ClockCheck.txt
