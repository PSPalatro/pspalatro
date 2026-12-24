#!/usr/bin/env bash
# check-disc-id-isolation.sh — the per-worktree DISC_ID rule must actually isolate save
# data, and must fail loudly when it stops doing so (#1316, #1302).
#
# Why this exists. DISC_ID has two consumers: `SFOFLAGS -s DISC_ID=` puts it in PARAM.SFO,
# and `-DDISC_ID=` makes src/save.h derive SAVE_PATH from it. Before the #1315
# reconciliation src/save.c hardcoded "ms0:/PSP/SAVEDATA/PSPALATRO/", so main's
# per-worktree DISC_ID was dead on the save path and parallel worktrees collided — and
# nothing detected it. These assertions are the thing that would have.
#
# It evaluates the Makefile's own derivation through `DISC_BRANCH=`, so it needs no
# worktrees, no emulator and no build. Exit 0 when every assertion holds, 1 otherwise
# (fail-closed — it is wired into pre-merge-check.sh step 0e).

set -uo pipefail

cd "$(dirname "$0")/.."
PROJECT_DIR="$(pwd)"

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

# #2161: this used to shell out to make ONCE PER BRANCH.
#
#     id_for() { make -s --no-print-directory disc-id DISC_BRANCH="$1"; }
#
# Each call re-read and re-evaluated the whole Makefile (including the
# `DISC_BRANCH ?= $(shell git rev-parse ...)` derivation) to recompute a
# six-character slug: ~3.3 s per invocation. The script then enumerates every
# branch in the repo, so the cost is 3.3 s x N — with 426 branches that is
# ~23 minutes for one step of one gate, which is why pre-merge-check reports
# `starting` indefinitely and looks hung. It is not hung; it is working, one
# make at a time.
#
# The derivation is PURE STRING HANDLING. _DISC_SLUG (Makefile:489) is an awk
# program over the branch name with no dependency on make state, and the shared
# lines are a literal list. So it is computed in-process here instead, once per
# branch, with no subprocess at all.
#
# The awk program below is copied VERBATIM from the Makefile. If that derivation
# changes, this must change with it — scripts/check_disc_slug_parity.sh asserts
# they still agree, on every branch in the repo, so the copy cannot rot
# silently.
#
# The shared lines are read from the Makefile's own _SHARED_DISC_BRANCHES rather
# than listed here, so a new shared line is picked up automatically.
id_of() {  # <branch> -> DISC_ID (#2656: four letters + five digits)
  printf '%s' "$1" | cksum | awk '{ printf "PSPA%05d", $1 % 100000 }'
}

_SHARED_ID=PSPA00001

# Read the shared-line list ONCE, at load time. Calling make inside id_for() —
# even for this cheap target — reintroduces exactly the cost #2161 is about:
# one make per branch, so 441 branches still cost minutes. It looks like a
# fix because the target is smaller, but the count is what matters.
#
# The empty case is guarded, because silently treating `main` as an ordinary
# branch would turn the guard into the collision it exists to catch.
_SHARED_BRANCHES="$(make -s --no-print-directory print-shared-disc-branches 2>/dev/null)"
if [ -z "$_SHARED_BRANCHES" ]; then
  printf '  FAIL could not read _SHARED_DISC_BRANCHES from the Makefile\n'
  printf '       (make print-shared-disc-branches returned nothing — refusing to\n'
  printf '        guess, because guessing here is what a DISC_ID collision looks like)\n'
  exit 1
fi

id_for() {  # <branch> -> DISC_ID
  local b=$1
  case " $_SHARED_BRANCHES " in
    *" $b "*) printf '%s\n' "$_SHARED_ID" ;;
    *) id_of "$b" ;;
  esac
}

expect() {  # <branch> <want>
  local got; got="$(id_for "$1")"
  if [ "$got" = "$2" ]; then ok "$(printf '%-46s -> %s' "$1" "$got")"
  else bad "$(printf '%-46s -> %s (want %s)' "$1" "$got" "$2")"; fi
}

echo "=== DISC_ID isolation guard — save data must segregate per worktree ==="

# 1. The shared lines keep the bare ID; they are not meant to be isolated from each other.
for b in main developer project-isolation/psp-self-contained; do expect "$b" PSPA00001; done

# 2. Concurrent branches resolve apart — including the two families that used to collide.
#    #1302: `hermes/hermes-<hex>` all shared the 9-char prefix. #2203: the trailing-token
#    fix for that was itself lossy — `rescue/211X-*-wip` all resolved to one ID, because
#    the distinguishing digit sits past the cap and the token is shared. The tail is now
#    taken from the stripped NAME, so these pins are the new derivation's outputs.
expect issue/1316-disc-id-guard PSPA32508
expect issue/1399-deploy-archive-warning PSPA24365
expect issue/1302-disc-id-collision PSPA61425
expect hermes/hermes-0982fb66 PSPA88848
expect hermes/hermes-a884c9fa PSPA44748
expect issue/1273-generic-coverage PSPA14860
expect issue/1273-generic-coverage-dev PSPA62747

# 3. Format stays filesystem-safe: PSPALATRO, or PSPALATRO-<slug<=9>, or
#    PSPALATRO-<slug<=9>-<last 6 alphanumerics of the stripped name>. Length is
#    deliberately not asserted: the auto-derived IDs already exceed the SDK's 9-char
#    convention (19 chars in shipped EBOOTs — PARAM.SFO carries them intact), and whether
#    a real PSP accepts a SAVEDATA directory name that long is untested; that question
#    belongs to the hardware bench (#1063, #1270), not to a guess here.
for b in "Feature/Weird__Name.123" "issue/9999-a-very-long-branch-name-indeed" "UPPER" "release/stable"; do
  id="$(id_for "$b")"
  # #2656: the XMB refuses anything but a PSP disc id: four letters + five digits.
  # PPSSPP does not check, which is why this went unnoticed for months.
  if printf '%s' "$id" | grep -qE '^PSPA[0-9]{5}$'; then
    ok "$(printf 'format %-42s -> %s' "$b" "$id")"
  else
    bad "$(printf 'format %-42s -> %s (want PSPA<five digits>)' "$b" "$id")"
  fi
done

# 4. An explicit override still wins outright.
got="$(make -s --no-print-directory disc-id DISC_ID=PSPALATRO-dev 2>/dev/null)"
if [ "$got" = "PSPALATRO-dev" ]; then ok "override wins (DISC_ID=PSPALATRO-dev)"
else bad "override ignored (got '$got', want PSPALATRO-dev)"; fi

# 5. Both consumers carry the derived value, not just the variable — and #2673 changed HOW the
#    SFO gets it. `-s DISC_ID=...` made mksfoex write that key first, which reorders the SFO's key
#    table, and the console refuses any layout but mksfoex's default one (#2670). So the invariant
#    inverted: the id must NOT reach mksfoex as a flag, and the build must patch it in place.
wiring="$(make -s --no-print-directory disc-id-wiring DISC_BRANCH=issue/1316-disc-id-guard 2>/dev/null | tr '\n' ' ')"
if printf '%s' "$wiring" | grep -q -- '-s DISC_ID='; then
  bad "SFOFLAGS carries -s DISC_ID= — that reorders the SFO and the console refuses it (#2670)"
else
  ok "SFOFLAGS does not reorder the SFO (no -s DISC_ID=)"
fi
if grep -q 'sfo_set_inplace.py' Makefile; then
  ok "the SFO rule patches DISC_ID in place (sfo_set_inplace.py)"
else
  bad "no in-place patch step: PARAM.SFO would keep mksfoex's default id"
fi
if grep -q 'findstring -d MEMSIZE=' Makefile; then
  ok "the build refuses an SFOFLAGS without -d MEMSIZE (#2658)"
else
  bad "no MEMSIZE guard: a command-line SFOFLAGS= would silently build a 32 MB partition"
fi
if printf '%s' "$wiring" | grep -q -- '-DDISC_ID=.*PSPA32508'; then
  ok "compile line carries -DDISC_ID=PSPALATRO-issue1316-dguard"
else
  bad "CFLAGS does not carry the derived DISC_ID (save path would not segregate)"
fi

# 5a. #2658: an explicit DISC_ID= override is the only supported channel; it must reach the
#     compile flags, the SFO patch input, and the object-rebuild stamp (so changing it recompiles).
wiring_override="$(make -s --no-print-directory disc-id-wiring DISC_ID=PSPA42424 2>/dev/null | tr '\n' ' ')"
if printf '%s' "$wiring_override" | grep -q -- '-DDISC_ID=.*PSPA42424'; then
  ok "DISC_ID= override reaches -DDISC_ID"
else
  bad "DISC_ID= override does not reach -DDISC_ID (save path would miss it)"
fi
if printf '%s' "$wiring_override" | grep -q 'SFO_WANTED=.*PSPA42424'; then
  ok "DISC_ID= override reaches SFO_WANTED (PARAM.SFO rebuild input)"
else
  bad "DISC_ID= override does not reach SFO_WANTED (PARAM.SFO could stay stale)"
fi
if printf '%s' "$wiring_override" | grep -q 'STAMP_CFLAGS=.*-DDISC_ID=.*PSPA42424'; then
  ok "DISC_ID= override reaches STAMP_CFLAGS (changed id recompiles main.o)"
else
  bad "DISC_ID= override does not reach STAMP_CFLAGS (ELF could keep the old save path)"
fi
if printf '%s' "$wiring_override" | grep -q -- '-s DISC_ID='; then
  bad "DISC_ID= override still leaks -s DISC_ID= into SFOFLAGS (#2670)"
else
  ok "DISC_ID= override keeps SFOFLAGS free of -s DISC_ID="
fi

# 5b. #2658: a command-line SFOFLAGS= cannot carry the fields the in-place patch owns.
for field in DISC_ID DISC_VERSION; do
  reject_out="$(make -s --no-print-directory disc-id-wiring \
      SFOFLAGS="-d MEMSIZE=2 -s $field=PSPA99999" 2>&1)"
  reject_rc=$?
  if [ "$reject_rc" -ne 0 ] && printf '%s' "$reject_out" | grep -q "$field="; then
    ok "SFOFLAGS -s $field= is refused and names the $field= channel"
  else
    bad "SFOFLAGS -s $field= was accepted or refused without naming $field= (rc=$reject_rc)"
  fi
done

# 6. The save path derives from DISC_ID rather than a hardcoded duplicate — the exact
#    defect that made per-worktree isolation dead before #1315.
if grep -q '#include "save.h"' src/save.c; then
  ok "src/save.c includes save.h"
else
  bad "src/save.c does not include save.h — SAVE_PATH would not come from DISC_ID"
fi
if grep -qE 'SAVEDATA/PSPALATRO' src/save.c; then
  bad "src/save.c hardcodes a SAVEDATA path — the per-worktree DISC_ID is dead on the save path again"
else
  ok "src/save.c hardcodes no SAVEDATA path"
fi
if grep -q 'SAVE_DIR "ms0:/PSP/SAVEDATA/" DISC_ID' src/save.h \
   && grep -q 'SAVE_PATH SAVE_DIR "/"' src/save.h; then
  ok "src/save.h derives SAVE_PATH from DISC_ID"
else
  bad "src/save.h no longer derives SAVE_PATH from DISC_ID"
fi

# 7. Repo-aware: every branch that can run concurrently (a worktree's branch, or any
#    remote feature branch) must resolve to its own ID.
ids=""
while read -r b; do
  [ -n "$b" ] || continue
  case "$b" in main|developer|project-isolation/psp-self-contained) continue ;; esac
  ids="$ids$(id_for "$b")"$'\n'
done < <(
  {
    git branch -r --format='%(refname:short)' 2>/dev/null | grep -v '/HEAD$' | sed 's#^[^/]*/##'
    git worktree list --porcelain 2>/dev/null | awk '/^branch /{sub("refs/heads/","",$2); print $2}'
  } | sort -u
)
dupes="$(printf '%s' "$ids" | sed '/^$/d' | sort | uniq -d | tr '\n' ' ')"
if [ -z "${dupes// /}" ]; then
  ok "no two concurrent branches share a DISC_ID"
else
  bad "branches sharing a DISC_ID (parallel worktrees would collide): $dupes"
fi

echo
if [ "$fails" -eq 0 ]; then
  echo "  ✅ DISC_ID isolation holds"
  exit 0
fi
echo "  ❌ DISC_ID isolation broken — $fails check(s) failed; parallel worktrees would share save data"
exit 1
