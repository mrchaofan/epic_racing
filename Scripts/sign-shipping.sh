#!/bin/bash
# Operate only on the temporary branded copy. Keep the Stage build intact.
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
bundle=${1:?Expected a staged copy of Capital Racing.app}
[[ "$bundle" == "$PWD"/Release/Shipping/package.*/"Capital Racing.app" ]]
exe="$bundle/Contents/MacOS/JingDrive-Mac-Shipping"
test -x "$exe"
licenses="$bundle/Contents/Resources/Licenses"
mkdir -p "$licenses"
sed -E 's|\[([^]]+)\]\(\.\./\.\./Docs/[^)]+\)|\1|g' References/Vehicles/Credits.md > "$licenses/Vehicles.md"
cp References/Asphalt/Credits.md "$licenses/Asphalt.md"
cp Content/Type/OFL.txt "$licenses/Barlow-OFL.txt"
cp "$engine/Source/ThirdParty/Licenses/"{libOgg_v1.3.5.LICENSE.txt,libvorbis_v1.3.7.LICENSE.txt,oneTBB_LICENSE.txt,Vulkan_License.txt,Vulkan_SDK_Mac.license,ROBOTO_License.txt,Noto_License.txt,Freetype2.14.1_License.TXT,Harfbuzz_v12.2.0.license,ICU_v78.1.license,libPNG_v1.6.44_Mac.license,zlib_v1.3_Mac.license,libjpeg-turbo_License.txt,LZ4_License.txt,Opus_v1.5.LICENSE,MetalCPP_vmetal-cpp_macOS15.2_iOS18.2.license} "$licenses/"
cat > "$licenses/UnrealEngine.txt" <<EOF
Capital Racing uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.
Unreal® Engine, Copyright 1998 – $(date +%Y), Epic Games, Inc. All rights reserved.
EOF

# Retain the application sandbox and discard Xcode's debugger entitlement.
entitlements="$(dirname "$bundle")/entitlements.plist"
codesign -d --entitlements - --xml "$bundle" > "$entitlements"
if plutil -extract com\\.apple\\.security\\.get-task-allow raw "$entitlements" >/dev/null 2>&1; then
    /usr/libexec/PlistBuddy -c "Delete :com.apple.security.get-task-allow" "$entitlements"
fi

# The game only targets arm64, but Unreal also stages Intel library slices.
while IFS= read -r -d '' lib; do
  if [[ $(lipo -archs "$lib") != arm64 ]]; then
    lipo "$lib" -thin arm64 -output "$lib.thin"
    mv "$lib.thin" "$lib"
  fi
  xcrun strip -S -x "$lib"
  codesign --force --sign - "$lib"
done < <(find "$bundle/Contents" -type f -name '*.dylib' -print0)
xcrun strip -S -x "$exe"
codesign --force --sign - --entitlements "$entitlements" "$bundle"
rm "$entitlements"
