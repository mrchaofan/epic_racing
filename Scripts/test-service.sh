#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -f "$out/test"; rmdir "$out"' EXIT
"${CXX:-clang++}" -std=c++20 -Wall -Wextra -Werror -Wshadow -O2 -ISource/JingDrive \
    Tests/ServiceTests.cpp Source/JingDrive/{Roads,Street,LocalTraffic}.cpp -o "$out/test"
"$out/test"
