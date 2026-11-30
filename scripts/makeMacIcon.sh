#!/usr/bin/env bash
#-----------------------------------------------------------------------------------------------------------------------
# Mac Icon
#
# Renders resources/padish.svg into resources/macos/padish.icns. Needs Inkscape; iconutil comes with macOS.
#-----------------------------------------------------------------------------------------------------------------------

set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

iconset="$work/padish.iconset"
mkdir "$iconset"

# iconutil wants each size at 1x and 2x, named this way.
for size in 16 32 128 256 512
do
    double=$((size * 2))
    inkscape "$root/resources/padish.svg" --export-type=png --export-filename="$iconset/icon_${size}x${size}.png" \
        -w "$size" -h "$size"
    inkscape "$root/resources/padish.svg" --export-type=png --export-filename="$iconset/icon_${size}x${size}@2x.png" \
        -w "$double" -h "$double"
done

iconutil -c icns "$iconset" -o "$root/resources/macos/padish.icns"

#-----------------------------------------------------------------------------------------------------------------------
