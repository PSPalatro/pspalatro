#!/usr/bin/env bash
# check_mainline_ref.sh — a bare mainline name must never be handed to git.
#
# WHY THIS EXISTS
# git resolves an ambiguous short name through refs/heads/ first, so a local branch named
# `github/main` hijacks every script that asks for the mainline — with nothing louder than
# `warning: refname 'github/main' is ambiguous` on stderr. With the shadow one merge behind,
# verify-fix-sha.sh reported a *landed* fix as "NOT reachable from github/main", and
# session-start.sh told the session it was 2 ahead of a mainline it was even with. Both were
# read as verdicts (#1470). The cause was not cosmetic: with the shadow in place, the
# documented base ref resolved to a commit one merge off the line the repo builds from.
#
# The fix — scripts/lib/mainline.sh — resolves every baseline to a full refname and returns
# rc 3, loudly, when a local branch shadows it; the gates treat that as fatal instead of
# guessing. Cases 2, 4 and 5 are the ones with teeth: they assert a refusal where the
# pre-fix scripts returned a verdict.
#
# Teeth check (run after changing the resolver):
#   git worktree add --detach /tmp/pre-fix e1b09b1e
#   cp scripts/lib/mainline.sh /tmp/pre-fix/scripts/lib/mainline.sh   # the old scripts never
#   bash tests/unit/check_mainline_ref.sh /tmp/pre-fix                #   call it: cases 2, 4
#                                                                     #   and 5 must FAIL there
#
# Usage: check_mainline_ref.sh [repo-root]   (default: two levels up from this file)
# Wired into tests/unit/Makefile as `check-mainline-ref` (a prerequisite of `run`).

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
LIB="$ROOT/scripts/lib/mainline.sh"
VERIFY="$ROOT/scripts/verify-fix-sha.sh"
AUDIT="$ROOT/scripts/check-unmerged-branches.sh"
SWEEP="$ROOT/scripts/branch_reclamation_sweep.py"
RECORD="$ROOT/scripts/check-chg-record.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -4; }

for f in "$LIB" "$VERIFY" "$AUDIT" "$RECORD" "$SWEEP"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

WORK=$(mktemp -d "${TMPDIR:-/tmp}/mainline-ref-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

commit() { git -C "$1" add -A >/dev/null 2>&1 || true; git -C "$1" commit -qm "$2"; }

# A throwaway repo carrying copies of the scripts under test, so the real checkout is never
# asked to grow a shadow branch.
new_repo() { # <name> → path
  local d="$WORK/$1"
  mkdir -p "$d/scripts/lib"
  cp "$VERIFY" "$d/scripts/verify-fix-sha.sh"
  cp "$AUDIT" "$d/scripts/check-unmerged-branches.sh"
  # #2253: the gate pairs branches with the shared classifier, so the fixture
  # carries that module too — without it the gate refuses (rc 2), by design.
  cp "$SWEEP" "$d/scripts/branch_reclamation_sweep.py"
  cp "$RECORD" "$d/scripts/check-chg-record.sh"
  cp "$LIB" "$d/scripts/lib/mainline.sh"
  cp "$ROOT/scripts/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
  git -C "$d" init -q -b main
  git -C "$d" config user.email test@example.com
  git -C "$d" config user.name test
  printf 'base\n' > "$d/README"
  commit "$d" base
  printf '%s' "$d"
}

# Base commit M1, then a commit that exists only on the mainline (M2). The remote-tracking
# ref refs/remotes/github/main points at M2 — the mainline. Prints the repo path; the
# callers read the mainline commit as `git rev-parse refs/heads/main`.
repo_at_mainline() {
  local d; d=$(new_repo "$1")
  printf 'only-on-the-mainline\n' > "$d/ONLY"
  commit "$d" "on-mainline-only"
  git -C "$d" update-ref refs/remotes/github/main refs/heads/main
  printf '%s' "$d"
}

# The shadow: a local branch claiming a remote-qualified name, one merge behind.
with_shadow() { git -C "$1" update-ref refs/heads/github/main "refs/heads/main~1"; }

# ── 1. the resolver: report the shadow, and name the ref that is the mainline ──
d=$(repo_at_mainline resolver)
with_shadow "$d"
out=$(cd "$d" && . scripts/lib/mainline.sh && mainline_full_ref github/main 2>/dev/null); rc=$?
[ "$rc" -eq 3 ] || problem "mainline_full_ref github/main returned $rc under a shadow; a shadowed ref must be reported (rc 3), never resolved quietly"
[ "$out" = "refs/remotes/github/main" ] || problem "mainline_full_ref did not name the remote-tracking ref (got '${out:-<empty>}')"
out=$(cd "$d" && . scripts/lib/mainline.sh && mainline_shadow_note github/main 2>&1)
printf '%s\n' "$out" | grep -q 'refs/heads/github/main' || problem "the shadow diagnostic does not name the shadowing branch"
printf '%s\n' "$out" | grep -q 'branch -D github/main' || problem "the shadow diagnostic does not say how to clear it"

# ── 2. verify-fix-sha.sh refuses instead of returning a wrong verdict ──
d=$(repo_at_mainline verify-shadow); sha=$(git -C "$d" rev-parse --short refs/heads/main)
with_shadow "$d"
out=$(cd "$d" && bash scripts/verify-fix-sha.sh "$sha" 2>&1); rc=$?
if [ "$rc" -ne 2 ]; then
  problem "verify-fix-sha.sh answered rc=$rc under a shadow; it must refuse (rc 2) — the pre-fix script called this landed commit 'NOT reachable from github/main'"
  show "$out"
fi
printf '%s\n' "$out" | grep -q 'refs/heads/github/main' || problem "verify-fix-sha.sh's refusal does not name the shadowing branch"

# 2b. the escape hatch the refusal advertises has to work.
out=$(cd "$d" && bash scripts/verify-fix-sha.sh "$sha" refs/remotes/github/main 2>&1); rc=$?
[ "$rc" -eq 0 ] || { problem "naming the ref in full does not work under a shadow (rc=$rc) — that is the way out the refusal advertises"; show "$out"; }

# ── 3. without a shadow the same call still passes (the normal path must survive) ──
d=$(repo_at_mainline verify-clean); sha=$(git -C "$d" rev-parse --short refs/heads/main)
out=$(cd "$d" && bash scripts/verify-fix-sha.sh "$sha" 2>&1); rc=$?
[ "$rc" -eq 0 ] || { problem "verify-fix-sha.sh no longer passes a cited sha that is on the mainline (rc=$rc)"; show "$out"; }
printf '%s\n' "$out" | grep -q 'PASSED' || problem "verify-fix-sha.sh's normal path lost its PASSED line"

# ── 4. the audit: the count it found, and a refusal instead of a stale baseline ──
d=$(repo_at_mainline audit)
for b in feat-one feat-two; do
  git -C "$d" checkout -q -b "$b" refs/heads/main
  printf '%s\n' "$b" > "$d/$b"
  commit "$d" "$b work"
  git -C "$d" update-ref "refs/remotes/github/$b" "refs/heads/$b"
done
git -C "$d" checkout -q main
out=$(cd "$d" && bash scripts/check-unmerged-branches.sh github main 2>&1); rc=$?
[ "$rc" -eq 1 ] || { problem "the audit did not report unmerged branches (rc=$rc)"; show "$out"; }
printf '%s\n' "$out" | grep -q '2 remote branch(es) hold work not in main' \
  || problem "the audit's summary does not report the findings it found (it printed a 0/1 boolean before)"
with_shadow "$d"
out=$(cd "$d" && bash scripts/check-unmerged-branches.sh github main 2>&1); rc=$?
[ "$rc" -eq 2 ] || { problem "the audit judged against a shadowed baseline instead of refusing (rc=$rc)"; show "$out"; }

# ── 4b. (#2135) "could not measure" is not "merged" ──
# The state that made the old script certify a release: a remote-tracking ref
# exists but its OBJECTS are not in the local store, so `git rev-list` fails and
# the old `|| echo "0"` read that failure as "0 unmerged commits". Pointing the
# ref at a commit from a scratch repo that is then deleted reproduces it exactly:
# `git branch -r` lists the branch, but resolving it fails.
d=$(repo_at_mainline unmeasurable)
other=$(mktemp -d "${TMPDIR:-/tmp}/ghost-src.XXXXXX")
git -C "$other" init -q -b main
git -C "$other" config user.email t@e.com; git -C "$other" config user.name t
printf 'x\n' > "$other/f"; git -C "$other" add -A; git -C "$other" commit -qm x
printf 'y\n' > "$other/g"; git -C "$other" add -A; git -C "$other" commit -qm y
missing=$(git -C "$other" rev-parse refs/heads/main)
rm -rf "$other"
# update-ref refuses to write a ref whose object is absent (git checks), so the
# ref is planted straight into packed-refs — exactly the shape a partially-fetched
# clone is left in after `git fetch --prune`.
printf '%s refs/remotes/github/ghost\n' "$missing" >> "$d/.git/packed-refs"
out=$(cd "$d" && bash scripts/check-unmerged-branches.sh github main 2>&1); rc=$?
[ "$rc" -eq 2 ] || { problem "a branch whose objects are absent was audited as if merged (rc=$rc); it must be UNKNOWN (rc 2) — the pre-fix script printed 'ready for release' on exactly this evidence"; show "$out"; }
printf '%s\n' "$out" | grep -q 'could not be measured' \
  || problem "the audit does not say that a branch could not be measured"
printf '%s\n' "$out" | grep -q 'ready for release' \
  && problem "the audit still printed 'ready for release' while a branch was unmeasurable — the defect in its own words"
printf '%s\n' "$out" | grep -q 'github/ghost' \
  || problem "the audit does not name the branch it could not measure"

# ── 4c. (#2135) a failed fetch no longer certifies readiness ──
# A remote that does not exist: `git fetch` fails, and the pre-fix `|| true`
# carried on to audit against whatever refs it already had.
d=$(repo_at_mainline fetch-fail)
# A CONFIGURED remote pointing at a path that does not exist: `git fetch` fails,
# which is what the old `|| true` swallowed. (A remote that is merely absent is
# not a failed fetch — these throwaway repos are built that way on purpose.)
git -C "$d" remote add github "$d/no-such-path"
out=$(cd "$d" && bash scripts/check-unmerged-branches.sh github main 2>&1); rc=$?
[ "$rc" -eq 2 ] || { problem "a failed fetch did not stop the audit (rc=$rc); the pre-fix script swallowed it with '|| true' and went on to report readiness"; show "$out"; }
printf '%s\n' "$out" | grep -qi 'fetch' \
  || problem "a failed fetch is not reported — the operator cannot tell readiness was never established"

# ── 5. the record gate — the hard pre-commit check — fails closed under a shadow ──
# The mainline carries the INDEX header (as the real one does), so the branch adds only its
# own row: a brand-new INDEX file is read as one long malformed row by the gate.
d=$(new_repo record)
mkdir -p "$d/docs/changes"
printf '# Change Documents Index\n\n| CHG | Record | Description | Owner | Created |\n|-----|--------|-------------|-------|---------|\n' > "$d/docs/changes/INDEX.md"
commit "$d" "index header"
git -C "$d" update-ref refs/remotes/github/main refs/heads/main
git -C "$d" checkout -q -b issue/1470-shadow-test
printf '| 1470 | CHG-1470-shadow-test.md | shadow test | test | 2026-01-01 |\n' >> "$d/docs/changes/INDEX.md"
printf '# CHG-1470-shadow-test\n\nshadow-test scaffolding for tests/unit/check_mainline_ref.sh\n' > "$d/docs/changes/CHG-1470-shadow-test.md"
commit "$d" "lane record"
out=$(cd "$d" && bash scripts/check-chg-record.sh 2>&1); rc=$?
[ "$rc" -eq 0 ] || { problem "the record gate fails on a clean repo (rc=$rc) — the shadow check must not fire without a shadow"; show "$out"; }
with_shadow "$d"
out=$(cd "$d" && bash scripts/check-chg-record.sh 2>&1); rc=$?
[ "$rc" -eq 1 ] || { problem "the record gate judged a shadowed base instead of failing closed (rc=$rc)"; show "$out"; }
printf '%s\n' "$out" | grep -q 'refs/heads/github/main' || problem "the record gate's refusal does not name the shadowing branch"

# ── verdict ──
if [ "$fail" -ne 0 ]; then
  echo "❌ check-mainline-ref: FAILED"
  exit 1
fi
echo "✅ check-mainline-ref: OK — a bare mainline name resolves to a full refname, and every gate refuses a shadowed one"
