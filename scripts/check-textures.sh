#!/usr/bin/env bash
#
# check-textures.sh — carray drift/orphans, and the UI PNGs against their
# generator. One owner for both halves (#1428), and for what each of them needs
# before it can be judged (#2606).
#
# The two halves have different preconditions:
#
#   * the UI half compares assets/generated/ui/ against what
#     tools/generate_ui_assets.py produces. That art is OURS, so this half runs
#     on every tree, art or no art.
#   * the drift half reads build/generated/, which tools/build_textures.py builds
#     from the manifest's sources. 19 of those are game-derived and absent from a
#     public tree by design, so on that tree this half cannot be judged at all.
#
# As a make prerequisite the drift half did not degrade — it exploded. Make tried
# to build the 19 missing sources through the missing-file pattern rules, in
# parallel, and printed eight interleaved reports of the same absent set: no
# verdict, and the UI half never ran. So the split lives here, where an exit code
# can carry it, and `make verify-assets` composes this script rather than a
# prerequisite list (make flattens every recipe failure to exit 2, which would
# make a drift finding and a could-not-audit the same number).
#
# Exit codes: 0 pass, 1 findings, 2 could-not-audit (the art the drift half reads
# is absent — nothing was judged and nothing was found).
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
GEN="build/generated"
cd "$ROOT" || exit 2

# The art-independent half first: a missing archive must not hide a UI PNG that
# the generator no longer produces.
python3 tools/check_ui_asset_drift.py || exit $?

# One call: it either reports the set present (silently) or prints the absent
# files with the step that supplies them and exits 2. Calling it twice — once as
# a probe, once to report — printed the 20-file list twice.
if ! bash scripts/check-derived-assets.sh --not-judged check-textures --quiet; then
    exit 2
fi

# Generation stays make's job: its rule knows what is stale, and restating the
# command here would be a second copy that can drift. On a fresh checkout this
# creates the comparison target; on a warm tree it is a no-op. A failure here is
# a finding, not a deferral — the art is present, so something real is broken.
if ! make --no-print-directory "$GEN/tex_manifest.c"; then
    echo "check-textures: could not regenerate $GEN — a manifest source or the" >&2
    echo "  converter is broken; this is a finding, not a missing archive." >&2
    exit 1
fi

python3 tools/build_textures.py --verify --gendir "$GEN"
