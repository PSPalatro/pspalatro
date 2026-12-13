#!/usr/bin/env bash
set -euo pipefail

if ! command -v unzip >/dev/null 2>&1; then
  echo "Error: unzip is not installed. Install it and rerun."
  exit 1
fi

echo "Searching for .love files..."
found=0
while IFS= read -r -d '' file; do
  found=1
  dir="$(dirname "$file")"
  base="$(basename "$file" .love)"
  outdir="$dir/${base}_unpacked"
  mkdir -p "$outdir"
  echo "Unpacking: $file -> $outdir"
  unzip -oq "$file" -d "$outdir"
done < <(find . -type f -name '*.love' -print0)

if [ "$found" -eq 0 ]; then
  echo "No .love files found."
else
  echo "Done."
fi
