#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA
clang++ -std=c++20 -O2 -ISource/JingDrive Tests/StreetTests.cpp Source/JingDrive/{Roads,Street,LocalTraffic,DriveSim}.cpp -o Saved/QA/StreetTests
Saved/QA/StreetTests | tee Docs/StreetCheck.txt
