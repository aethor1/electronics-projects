#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")"
disk="$(mktemp -d)"
hdiutil attach build/MP3-Player.dmg -quiet -nobrowse -readonly -mountpoint "$disk"
trap 'hdiutil detach -quiet -force "$disk"' EXIT
ls -la "$disk"
[[ "$(readlink "$disk/Applications")" == /Applications ]]
codesign --verify --strict "$disk/MP3 Player.app"
diff -r "$disk/MP3 Player.app" "build/unzipped/MP3 Player.app"
