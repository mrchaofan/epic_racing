#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Saved/QA Captures
if [[ "${1-}" == "--packaged" ]]; then
    app="Release/Mac/Capital Racing.app"
    /usr/bin/codesign --verify "$app"
    source_dir="$HOME/Library/Containers/com.YourCompany.JingDrive/Data/Library/Application Support/Epic/JingDrive/Saved/QA/Frames"
    game=("$app/Contents/MacOS/JingDrive" -windowed -ResX=1280 -ResY=720 -NoSplash)
else
    source_dir=Saved/QA/Frames
    game=(Scripts/play.sh)
fi
name=JingDrive
if [[ "${2-}" == "--night" ]]; then
    game+=(-JDHour=22)
    name=JingDriveNight
fi
mkdir -p "$source_dir"
tmp="$(mktemp -d "$PWD/Saved/QA/film.XXXXXX")"
trap 'rm -f "$tmp/now" "$tmp/JingDrive.mp4"; rmdir "$tmp"' EXIT
touch "$tmp/now"
"${game[@]}" -JDRaceTest -JDClip -NoScreenMessages -unattended -NoSound -stdout -FullStdOutLogOutput > Saved/QA/film.log 2>&1
for i in {0..449}; do
    printf -v frame '%s/JD%04d.png' "$source_dir" "$i"
    [[ -s "$frame" && "$frame" -nt "$tmp/now" ]] || { echo "Missing new frame $frame" >&2; exit 1; }
done
ffmpeg -hide_banner -loglevel error -y -framerate 30 -start_number 0 -i "$source_dir/JD%04d.png" -frames:v 450 -c:v libx264 -crf 17 -pix_fmt yuv420p -movflags +faststart "$tmp/JingDrive.mp4"
mv "$tmp/JingDrive.mp4" "Captures/$name.mp4"
