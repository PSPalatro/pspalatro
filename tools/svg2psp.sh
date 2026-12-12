#!/bin/bash
# SVG-to-PSP texture converter
# Usage: bash tools/svg2psp.sh <input.svg> [width] [height]
# Output: assets/generated/svg-out/<input_basename>.png

set -euo pipefail

SVG_FILE="$1"
# Extract intrinsic SVG dimensions as default when no explicit size passed
if [ -z "${2:-}" ] && [ -f "$SVG_FILE" ]; then
    SVG_W=$(grep -o 'width="[0-9]*"' "$SVG_FILE" | head -1 | sed 's/width="//;s/"//')
    SVG_H=$(grep -o 'height="[0-9]*"' "$SVG_FILE" | head -1 | sed 's/height="//;s/"//')
    VB_W=$(grep -o 'viewBox="[0-9 ]*"' "$SVG_FILE" | head -1 | sed 's/viewBox="//;s/"//' | awk '{print $3}')
    VB_H=$(grep -o 'viewBox="[0-9 ]*"' "$SVG_FILE" | head -1 | sed 's/viewBox="//;s/"//' | awk '{print $4}')
    WIDTH="${SVG_W:-64}"
    HEIGHT="${SVG_H:-64}"
    # Gate: canvas must not exceed the artwork's viewBox — otherwise the
    # overhang carries stale pixels from a previous render (issue #1938).
    if [ -n "$VB_W" ] && [ -n "$VB_H" ] && { [ "$WIDTH" -gt "$VB_W" ] || [ "$HEIGHT" -gt "$VB_H" ]; }; then
        echo "ERROR: $SVG_FILE canvas (${WIDTH}x${HEIGHT}) exceeds viewBox (${VB_W}x${VB_H})" >&2
        exit 1
    fi
else
    WIDTH="${2:-64}"
    HEIGHT="${3:-64}"
fi

if [ -z "$SVG_FILE" ] || [ ! -f "$SVG_FILE" ]; then
    echo "Usage: $0 <input.svg> [width] [height]"
    echo "Converts SVG to a PSP-compatible PNG texture."
    exit 1
fi

BASENAME=$(basename "$SVG_FILE" .svg)
OUT_DIR="assets/generated/svg-out"
OUTPUT="$OUT_DIR/${BASENAME}.png"

mkdir -p "$OUT_DIR"

if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w "$WIDTH" -h "$HEIGHT" --background-color none "$SVG_FILE" -o "$OUTPUT"
    echo "Generated $OUTPUT (${WIDTH}x${HEIGHT})"
elif command -v convert >/dev/null 2>&1; then
    # ImageMagick fallback
    convert -background none -resize "${WIDTH}x${HEIGHT}" "$SVG_FILE" "$OUTPUT"
    echo "Generated $OUTPUT (${WIDTH}x${HEIGHT}) [ImageMagick fallback]"
else
    echo "ERROR: No SVG converter found."
    echo "Install: brew install librsvg  (macOS)"
    echo "Or:      apt-get install librsvg2-bin  (Linux)"
    exit 1
fi
