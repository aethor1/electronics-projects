#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

app="build/MP3 Player.app"
version="${1:-$(sed -nE 's/^[[:space:]]*constexpr char kFirmwareVersion\[\][[:space:]]*=[[:space:]]*"([0-9]+\.[0-9]+\.[0-9]+)"[[:space:]]*;.*/\1/p' ../include/PlayerConfig.h)}"
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Could not read the three-part firmware version." >&2
    exit 1
fi
for arch in arm64 x86_64; do
    swift build -c release --arch "$arch"
done
arm_bin="$(swift build -c release --arch arm64 --show-bin-path)/SendToMP3"
intel_bin="$(swift build -c release --arch x86_64 --show-bin-path)/SendToMP3"

rm -rf "$app"
mkdir -p "$app/Contents/MacOS"
lipo -create "$arm_bin" "$intel_bin" -output "$app/Contents/MacOS/SendToMP3"
chmod +x "$app/Contents/MacOS/SendToMP3"
lipo "$app/Contents/MacOS/SendToMP3" -verify_arch arm64 x86_64
cp -R Sources/SendToMP3/Resources "$app/Contents/Resources"
for screen in play add usb; do
    test -s "$app/Contents/Resources/Connect/$screen.png"
done
test -s "$app/Contents/Resources/Artists/Credits.txt"
cp Info.plist "$app/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $version" "$app/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $version" "$app/Contents/Info.plist"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
rm -f "build/MP3-Player.zip" "build/Send-to-MP3-Player.zip" "build/MP3-Player.dmg"
ditto -c -k --keepParent "$app" "build/MP3-Player.zip"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
ditto "$app" "$work/Send to MP3 Player.app"
ditto -c -k --keepParent "$work/Send to MP3 Player.app" "build/Send-to-MP3-Player.zip"
mkdir "$work/disk"
ditto "$app" "$work/disk/MP3 Player.app"
ln -s /Applications "$work/disk/Applications"
for attempt in 1 2 3 4 5; do
    if hdiutil create -volname "Install MP3 Player" -srcfolder "$work/disk" -fs HFS+ -format UDZO -ov "build/MP3-Player.dmg"; then
        break
    fi
    if [[ "$attempt" == 5 ]]; then exit 1; fi
    sleep 5
done
hdiutil verify "build/MP3-Player.dmg"
