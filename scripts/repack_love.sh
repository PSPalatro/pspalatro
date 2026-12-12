#!/usr/bin/env bash
set -euo pipefail

if ! command -v zip >/dev/null 2>&1; then
  echo "Error: zip is not installed. Install it and rerun."
  exit 1
fi

echo "Searching for '*_unpacked' directories..."
found=0
while IFS= read -r -d '' dir; do
  found=1
  parent="$(dirname "$dir")"
  base="$(basename "$dir")"
  base="${base%_unpacked}"
  outfile="$parent/${base}.love"
  echo "Repacking: $dir -> $outfile"
  (cd "$dir" && zip -r -q "../${base}.love" .)
done < <(find . -type d -name '*_unpacked' -print0)

if [ "$found" -eq 0 ]; then
  echo "No *_unpacked directories found."
else
  echo "Done."
fi
