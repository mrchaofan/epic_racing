#!/bin/bash
# Non-interactive release checks. Replay-based tests use the Development build.
set -euo pipefail
cd "$(dirname "$0")/.."
app=${1:-"Release/Shipping/Mac/Capital Racing.app"}
exe="$app/Contents/MacOS/JingDrive-Mac-Shipping"
content="$app/Contents/UE/JingDrive/Content"
version=$(sed -n 's/^ProjectVersion=//p' Config/DefaultGame.ini)
[[ $(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist") == "$version" ]]
[[ $(plutil -extract CFBundleExecutable raw "$app/Contents/Info.plist") == "${exe##*/}" ]]
test -x "$exe"
codesign --verify --deep --strict "$app"
for file in JingDrive-Mac.{pak,ucas,utoc} global.{ucas,utoc}; do
  test -s "$content/Paks/$file"
done
cmp Content/Movies/CapitalRacing.mp4 "$content/Movies/CapitalRacing.mp4"
test -s "$app/Contents/Resources/Licenses/Vehicles.md"
test -s "$app/Contents/Resources/Licenses/Barlow-OFL.txt"
python3 - "$app" "$exe" <<'PY'
from pathlib import Path
import mmap, plistlib, re, subprocess, sys

app, exe = map(Path, sys.argv[1:])
def output(*args):
    return subprocess.check_output(args)

entitlements = plistlib.loads(output('codesign', '-d', '--entitlements', '-', '--xml', app))
if entitlements.get('com.apple.security.get-task-allow') or not entitlements.get('com.apple.security.app-sandbox'):
    sys.exit('Unexpected sandbox or debugger entitlements')
for path in app.rglob('*'):
    if path.suffix.lower() in {'.dsym', '.debug', '.pdb', '.log', '.map', '.sym', '.trace', '.utrace'}:
        sys.exit(f'Debug artifact in bundle: {path}')
    if path == exe or path.suffix == '.dylib':
        if output('lipo', '-archs', path).strip() != b'arm64':
            sys.exit(f'Unexpected architecture: {path}')
        if b'__DWARF' in output('otool', '-l', path):
            sys.exit(f'Debug sections found in {path}')
        if path != exe:
            subprocess.run(['codesign', '--verify', '--strict', path], check=True)
locals_count = int(re.search(rb'nlocalsym\s+(\d+)', output('otool', '-l', exe))[1])
# Apple strip can leave a single N_OPT placeholder in a stripped Mach-O.
if locals_count and (locals_count != 1 or b'OPT radr://5614542' not in output('nm', '-ap', exe).splitlines()[0]):
    sys.exit('Local symbols found in the main executable')
with exe.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
    for text in ('JDInputs', 'JDTitleTest', 'JDRoadCheck', 'JingDrive_QA_Input', 'JDDonutTest',
                 'time_s,x_m,y_m,v_kmh', 'ESC 单轮制动', 'JDNoStreetProbe', 'JDProcedural'):
        if any(data.find(text.encode(enc)) >= 0 for enc in ('utf-8', 'utf-16le', 'utf-32le')):
            sys.exit(f'Development string found: {text}')
PY
echo "Verified Capital Racing $version (macOS arm64 Shipping)"
