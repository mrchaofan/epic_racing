#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
# The 5.9 archive step on this Mac picked the pre-staging .app under Binaries.
# Use the signed, resource-bearing application produced by Xcode at stage time.
app="Saved/StagedBuilds/Mac/JingDrive.app"
test -f "$app/Contents/UE/JingDrive/Content/Paks/JingDrive-Mac.pak" || find "$app/Contents/UE/JingDrive/Content/Paks" -name '*.pak' | grep -q .
mkdir -p Release/Mac Saved/QA
name="Capital Racing.app"
target="Release/Mac/$name"
new="$(mktemp -d "$PWD/Release/Mac/package.XXXXXX")"
/usr/bin/ditto "$app" "$new/$name"
/usr/libexec/PlistBuddy -c 'Set :CFBundleName Capital Racing' "$new/$name/Contents/Info.plist"
locale="$new/$name/Contents/Resources/zh-Hans.lproj"
mkdir -p "$locale"
cp Build/Mac/Resources/zh-Hans.lproj/InfoPlist.strings "$locale/"
# Xcode writes the internal target name into CFBundleName. Sign the branded
# copy with the original identifier and sandbox entitlements after changing it.
/usr/bin/codesign --force --sign - --preserve-metadata=identifier,entitlements,flags,runtime "$new/$name"
/usr/bin/codesign --verify "$new/$name"
if [[ -d "$target" ]]; then
  mv "$target" "$new/previous.app"
fi
mv "$new/$name" "$target"
if [[ -d "$new/previous.app" ]]; then
  mv "$new/previous.app" "Saved/QA/previous-$(date +%s).app"
fi
if [[ -d Release/Mac/JingDrive.app ]]; then
  mv Release/Mac/JingDrive.app "Saved/QA/previous-JingDrive-$(date +%s).app"
fi
rmdir "$new"
sed 's|](../../Docs/|](../Docs/|g' References/Vehicles/Credits.md > Release/Credits.md
cp Content/Type/OFL.txt Release/Barlow-OFL.txt
for doc in Lighting City; do
  # Preserve sibling links when publishing the project guides inside Release.
  sed -E 's|\]\(([[:alnum:]_.-]+\.[a-z]+(#[^)]*)?)\)|](../Docs/\1)|g' "Docs/$doc.md" > "Release/$doc.md"
done
cp References/Asphalt/Credits.md Release/Asphalt.md
