#!/usr/bin/env bash
# pack-pbp-checked.sh — pack a PBP, then refuse one that carries no icon (GH #2634).
#
# The Makefile points PACK_PBP here instead of at `pack-pbp`, so the assertion is made
# by every pack — PSPSDK build.mak's EBOOT.PBP rule as well as this repo's EBOOT_QA.PBP
# and dev recipes — without a second copy of the pack command. `pack-pbp` exits 0 when
# a media slot is NULL, which is how an icon-less EBOOT ships silently; this wrapper
# turns that into a failed build.
#
# Usage is pack-pbp's, unchanged:
#   pack-pbp-checked.sh <out.pbp> <sfo> <icon0> <icon1> <pic0> <pic1> <snd0> <data.psp> <data.psar>
#
# Exit: pack-pbp's own code first (a failed pack is not re-read), then the checker's
#       0 ok / 1 findings / 2 could-not-audit.
set -uo pipefail

if [ "$#" -lt 2 ]; then
    echo "usage: $0 <out.pbp> <sfo> <icon0> <icon1> <pic0> <pic1> <snd0> <data.psp> <data.psar>" >&2
    exit 2
fi

out="$1"
shift

pack-pbp "$out" "$@" || exit $?

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
python3 "$here/../scripts/check-eboot-icon.py" "$out"
rc=$?
if [ "$rc" -ne 0 ]; then
    # A refused pack must not leave the refused artifact behind: `make deploy` copies
    # whatever is at this path, so a kept iconless PBP would be shipped by the next
    # target that runs. The refusal is only a refusal if the bad file is gone (#2634).
    rm -f "$out"
fi
exit "$rc"
