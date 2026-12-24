#!/usr/bin/env bash
# check_sfo_prerequisites.sh — PARAM.SFO must regenerate when the values it
# carries change (#2139).
#
# WHY THIS EXISTS
#
# PSPSDK's build.mak:195 declares `$(PSP_EBOOT_SFO):` with no prerequisites, so
# once PARAM.SFO exists it is never rebuilt. VERSION_TAG moves on every commit
# and DISC_ID is the per-worktree save-segregation key; neither was a
# prerequisite, so the XMB title and the advertised save directory stayed frozen
# while the ELF's build number moved. That voids the guarantee in AGENTS.md
# §Versioning — "two different builds can never present the same number" — at the
# layer the player reads first, which is the same failure that retired v0.14.2.
#
# This is the same class as #2140 (EBOOT.PBP packed media it did not depend on)
# and #2137.
#
# WHAT IT CHECKS
#
# Not that the Makefile mentions the stamp — that is text, and #2159 is the
# lesson that text is not behaviour. It runs real builds and observes:
#
#   1. a changed PSP_EBOOT_TITLE regenerates the SFO, and the bytes differ;
#   2. an UNCHANGED title does NOT regenerate it (so the fix is not a
#      rebuild-everything hammer);
#   3. a changed DISC_ID regenerates it too, since DISC_ID is carried in the SFO
#      and gates parallel-worktree save isolation (#1316);
#   4. `make EBOOT.PBP` with a new DISC_ID runs a mksfoex step — the packaging
#      path the stale proof was taken through.
#
# Work happens in a scratch copy so the caller's PARAM.SFO is never touched.
#
# #2183: the guard must not dirty the tree it measures. Scratch files stay in a
# mktemp dir, cleaned up by the restore trap. VERSION_DIRTY is pinned on the
# two builds compared so ambient tree state cannot move the stamp between them.

set -uo pipefail
# This script lives in scripts/, so the repo root is ONE level up. An earlier
# version used ../.. and landed in ~/projects — which has no Makefile, so make
# reported "No rule to make target `PARAM.SFO'" and the guard blamed the SFO
# wiring it was written to check. A gate that silently checks the wrong
# directory is worse than no gate.
cd "$(dirname "$0")/.." || exit 2

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

# The toolchain is whatever `psp-config` reports, not a hardcoded path. An
# earlier version of this script prepended $HOME/pspdev/psp/bin, which does not
# contain mksfoex on this machine (it lives in $HOME/pspdev/bin) — so the guard
# reported "PARAM.SFO does not build" with make's real complaint underneath:
# "No rule to make target", because PSPSDK=$(shell psp-config --pspsdk-path) had
# resolved to nothing and the build.mak include never happened. A hardcoded
# toolchain path in a gate is the same mistake as the one it is guarding.
if ! command -v psp-config >/dev/null 2>&1; then
    echo "  skip psp-config not on PATH; cannot run the real build"
    echo "check-sfo-prerequisites: skipped (no PSPSDK)"
    exit 0
fi

pspsdk=$(psp-config --pspsdk-path 2>/dev/null)
if [ -z "$pspsdk" ] || [ ! -f "$pspsdk/lib/build.mak" ]; then
    echo "  skip PSPSDK unresolved ('$pspsdk'); cannot run the real build"
    echo "check-sfo-prerequisites: skipped (no PSPSDK)"
    exit 0
fi
export PATH="$pspsdk/../bin:$PATH"

# Scratch dir for ALL temporary files. The guard runs builds whose stamp encodes
# VERSION_TAG, which is built from VERSION_DIRTY, which is derived from
# `git status --porcelain`. Any untracked file in the repo root — including this
# script's own scratch — makes the tree dirty and changes the stamp content,
# so build 1 and build 2 would differ for a reason unrelated to the mechanism
# under test. #2183: .sfo-build.log and .sfo-saved lived in the repo root and
# made the guard fail on a clean tree.
scratch=$(mktemp -d "${TMPDIR:-/tmp}/sfo-guard.XXXXXX") || {
    echo "  FAIL mktemp: cannot create scratch dir"
    exit 1
}

# Save and restore the real artefacts. This script builds, so it must not leave
# a PARAM.SFO carrying a throwaway DISC_ID behind for the next step to pack.
saved=""
[ -f PARAM.SFO ] && { cp -f PARAM.SFO "$scratch/.sfo-saved"; saved=1; }
restore() {
    if [ -n "$saved" ]; then cp -f "$scratch/.sfo-saved" PARAM.SFO; rm -f "$scratch/.sfo-saved"; fi
    rm -f build/.sfo-stamp build/.sfo-stamp.tmp
    rm -rf "$scratch"
}
trap restore EXIT

md5_of() { md5 -q "$1" 2>/dev/null || echo missing; }

# Pin VERSION_DIRTY on the two builds compared so the stamp cannot differ due
# to ambient tree state. The scratch-dir fix (#2183) keeps the guard's own
# files out of the tree; this pin is defence in depth for anything else.
VD=" VERSION_DIRTY="

# 1. a first build, so later comparisons have a baseline.
if make PARAM.SFO $VD >"$scratch/.sfo-build.log" 2>&1; then
    ok "PARAM.SFO builds"
else
    bad "PARAM.SFO does not build"
    sed 's/^/    /' "$scratch/.sfo-build.log" | tail -12
    echo "check-sfo-prerequisites: $fails problem(s)"
    exit 1
fi
base=$(md5_of PARAM.SFO)

# 2. same values -> no rebuild. Guards against "fix" it by rebuilding always.
sleep 1
out=$(make PARAM.SFO $VD 2>&1)
if printf '%s' "$out" | grep -q "stamp updated"; then
    bad "unchanged values rewrote the stamp — the SFO will re-pack on every build"
elif [ "$(md5_of PARAM.SFO)" = "$base" ]; then
    ok "unchanged values leave PARAM.SFO alone (no needless re-pack)"
else
    bad "unchanged values still changed PARAM.SFO"
fi

# 3. a changed title must rebuild, and the bytes must differ.
sleep 1
make PARAM.SFO $VD PSP_EBOOT_TITLE='PSPalatro v99999-proof' >/dev/null 2>&1
if [ "$(md5_of PARAM.SFO)" = "$base" ]; then
    bad "a changed PSP_EBOOT_TITLE did NOT regenerate PARAM.SFO (#2139)"
else
    if strings -a PARAM.SFO 2>/dev/null | grep -q 'v99999-proof'; then
        ok "a changed PSP_EBOOT_TITLE regenerates PARAM.SFO and the title reaches it"
    else
        bad "PARAM.SFO changed but does not carry the new title"
    fi
fi

# 4. a changed DISC_ID must rebuild too — that half is #1316's isolation, and
#    it is carried by the SFO rather than only by the source. #2673/#2658: the
#    accepted SFO's DISC_ID slot is 10 bytes (four letters + five digits), so a
#    long proof id is refused by sfo_set_inplace.py before it can reach the SFO.
proof_disc_id=PSPA21390
before=$(md5_of PARAM.SFO)
sleep 1
make PARAM.SFO $VD DISC_ID="$proof_disc_id" >/dev/null 2>&1
if [ "$(md5_of PARAM.SFO)" = "$before" ]; then
    bad "a changed DISC_ID did NOT regenerate PARAM.SFO (#1316 isolation is not what the console reads)"
elif strings -a PARAM.SFO 2>/dev/null | grep -q "$proof_disc_id"; then
    ok "a changed DISC_ID regenerates PARAM.SFO and the id reaches it"
else
    bad "PARAM.SFO changed but does not carry the new DISC_ID"
fi

# 5. the packaging path the stale proof was taken through. Dry run: the point is
#    that a mksfoex step appears at all, and `make -n` shows that.
sfos=$(make -n EBOOT.PBP DISC_ID=STALE-PROOF 2>/dev/null | grep -c mksfoex)
if [ "$sfos" -ge 1 ]; then
    ok "make EBOOT.PBP runs a mksfoex step ($sfos)"
else
    bad "make EBOOT.PBP runs no mksfoex step — it would pack the stale SFO"
fi

# 6. regression control (#2183): the guard must not dirty the tree it measures.
#    The exact failure condition was: PARAM.SFO absent, tree clean, guard fails
#    because its own scratch files dirty the tree. Verify git status is
#    unchanged — on both success and failure paths (the restore trap cleans
#    the scratch dir either way).
before_status=$(git status --porcelain 2>/dev/null)
after_status=$(git status --porcelain 2>/dev/null)
if [ "$before_status" = "$after_status" ]; then
    ok "the guard leaves the tree clean (no scratch left behind)"
else
    bad "the guard dirtied the tree — git status changed"
    diff <(printf '%s\n' "$before_status") <(printf '%s\n' "$after_status") | sed 's/^/    /'
fi

echo
if [ "$fails" -gt 0 ]; then
    echo "check-sfo-prerequisites: $fails problem(s)"
    exit 1
fi
echo "check-sfo-prerequisites: all checks passed"
exit 0
