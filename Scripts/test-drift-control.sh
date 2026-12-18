#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -f "$out/test"; rmdir "$out"' EXIT
"${CXX:-clang++}" -std=c++20 -O2 -Wall -Wextra -Werror -Wshadow -ISource/JingDrive \
    Tests/DriftControlTests.cpp Source/JingDrive/DriveSim.cpp -o "$out/test"
"$out/test"
