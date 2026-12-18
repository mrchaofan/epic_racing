#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
# UAT's archive step can select the pre-staging .app under Binaries.
# Only export the Xcode Stage bundle containing the cooked game.
config=${1:-Development}
case "$config" in
  Development) exe=JingDrive; out=Release ;;
  Shipping) exe=JingDrive-Mac-Shipping; out=Release/Shipping ;;
  *) echo "Unknown build configuration $config" >&2; exit 2 ;;
esac
app="Saved/StagedBuilds/Mac/$exe.app"
name="Capital Racing.app"
target="$out/Mac/$name"
version=$(sed -n 's/^ProjectVersion=//p' Config/DefaultGame.ini)
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
[[ $(plutil -extract CFBundleExecutable raw "$app/Contents/Info.plist") == "$exe" ]]
test -s "$app/Contents/UE/JingDrive/Content/Paks/JingDrive-Mac.pak"
mkdir -p "$out/Mac" Saved/QA
new=$(mktemp -d "$PWD/$out/package.XXXXXX")
trap 'rm -rf "$new"' EXIT
bundle="$new/$name"
/usr/bin/ditto "$app" "$bundle"
plutil -replace CFBundleName -string 'Capital Racing' "$bundle/Contents/Info.plist"
plutil -replace CFBundleShortVersionString -string "$version" "$bundle/Contents/Info.plist"
locale="$bundle/Contents/Resources/zh-Hans.lproj"
mkdir -p "$locale"
cp Build/Mac/Resources/zh-Hans.lproj/InfoPlist.strings "$locale/"

if [[ $config == Shipping ]]; then
  Scripts/sign-shipping.sh "$bundle"
  Scripts/check-shipping.sh "$bundle"
else
  codesign --force --sign - --preserve-metadata=identifier,entitlements,flags,runtime "$bundle"
  codesign --verify "$bundle"
fi
if [[ -d "$target" ]]; then
  mv "$target" "Saved/QA/previous-$config-$(date +%s).app"
fi
mv "$bundle" "$target"
rmdir "$new"
trap - EXIT

if [[ $config == Shipping ]]; then
  # Build from a clean directory so older releases and other local files
  # cannot leak into the download.
  image="Capital-Racing-$version-macOS-arm64.dmg"
  work=$(mktemp -d "$PWD/$out/dmg.XXXXXX")
  trap 'rm -rf "$work"' EXIT
  mkdir "$work/volume"
  /usr/bin/ditto "$target" "$work/volume/$name"
  ln -s /Applications "$work/volume/Applications"
  cp Release/Run.md "$work/volume/Readme.md"
  hdiutil create -quiet -volname "Capital Racing $version" -fs HFS+ -format ULMO \
    -srcfolder "$work/volume" "$work/$image"
  hdiutil verify -quiet "$work/$image"
  mv "$work/$image" "$out/$image"
  (cd "$out" && shasum -a 256 "$image" > "$image.sha256")
  du -sh "$target" "$out/$image"
  exit 0
fi
if [[ -d Release/Mac/JingDrive.app ]]; then
  mv Release/Mac/JingDrive.app "Saved/QA/previous-JingDrive-$(date +%s).app"
fi
sed 's|](../../Docs/|](../Docs/|g' References/Vehicles/Credits.md > Release/Credits.md
cp Content/Type/OFL.txt Release/Barlow-OFL.txt
for doc in Lighting City; do
  # Preserve sibling links when publishing the project guides inside Release.
  sed -E 's|\]\(([[:alnum:]_.-]+\.[a-z]+(#[^)]*)?)\)|](../Docs/\1)|g' "Docs/$doc.md" > "Release/$doc.md"
done
cp References/Asphalt/Credits.md Release/Asphalt.md
