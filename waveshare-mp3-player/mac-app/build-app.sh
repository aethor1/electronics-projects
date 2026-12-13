#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

app="build/Send to MP3 Player.app"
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
lipo -verify_arch arm64 x86_64 "$app/Contents/MacOS/SendToMP3"
cp Info.plist "$app/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $version" "$app/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $version" "$app/Contents/Info.plist"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
rm -f "build/Send-to-MP3-Player.zip"
ditto -c -k --keepParent "$app" "build/Send-to-MP3-Player.zip"
