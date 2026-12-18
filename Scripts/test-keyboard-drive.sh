#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'unlink "$out/test" 2>/dev/null || true; rmdir "$out"' EXIT
"${CXX:-clang++}" -std=c++20 -O2 -Wall -Wextra -Werror -Wshadow -ISource/JingDrive \
    Tests/KeyboardDriveTests.cpp Source/JingDrive/DriveSim.cpp -o "$out/test"
"$out/test"
