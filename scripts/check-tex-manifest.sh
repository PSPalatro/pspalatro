#!/usr/bin/env bash
# Manifest-coverage check (#779): every generated .c file must be
# #included by tex_manifest.c, or listed in EXCLUDED below.
#
# Guards against orphaned tex_*.c carrays sneaking back in — a regenerated
# manifest can silently re-add a deleted file, re-wasting ~1.85 MiB of
# EBOOT data + latent RAM (see #778 for the original 12-file cleanup).
# PSP-47 (#1072): carrays are generated at build time into build/generated/
# (not committed); pass the dir as $1 (default build/generated).
set -u
cd "$(dirname "$0")/.."
GEN_DIR="${1:-build/generated}"

# Intentional exclusions — files in $GEN_DIR that legitimately live outside
# the manifest. Add a new name here (with a comment) if you ever deliberately
# keep a .c out of tex_manifest.c.
EXCLUDED="tex_manifest.c"

fail=0
for f in "$GEN_DIR"/*.c; do
    [ -e "$f" ] || continue
    name="$(basename "$f")"
    case " $EXCLUDED " in *" $name "*) continue ;; esac
    if ! grep -q "#include \"$name\"" "$GEN_DIR/tex_manifest.c"; then
        echo "ERROR: $f not referenced by tex_manifest.c (orphan — see #779)" >&2
        fail=1
    fi
done
exit "$fail"
