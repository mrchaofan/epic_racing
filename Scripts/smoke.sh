#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA
exec Scripts/play.sh -unattended -NoSound -NoLoadingScreen -stdout -FullStdOutLogOutput -ExecCmds="stat fps,quit" >Saved/QA/boot.log 2>&1
