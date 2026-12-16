#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Milestones
COPYFILE_DISABLE=1 tar --exclude=__pycache__ -czf "Milestones/$1.tar.gz" JingDrive.uproject Config Content Data Docs Scripts Source Tests .gitignore References Captures README.md Build Release/Run.md "启动 皇城竞速.command"
