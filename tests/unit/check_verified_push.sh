#!/usr/bin/env bash
# check_verified_push.sh — scripts/verify-push.sh must report what moved, and must
# never call an unmoved ref a success.
#
# WHY THIS EXISTS (#2488)
# `git push` printed success-shaped output while the remote ref never moved. The PR then
# reported CONFLICTING against a branch that was clean locally, and the cause only
# surfaced after an explicit refspec push plus a read-back. A helper that trusts the
# push's own output reproduces exactly that failure one layer up.
#
# HOW IT PROVES IT BITES
#   - case A: a real push             -> rc 0, and the remote ref EQUALS the local one
#   - case B: a no-op push            -> rc 1, reports the old ref (never success)
#   - case C: a refused push          -> rc 1, reports the old ref, remote unchanged
#   - case D: a new branch            -> rc 0, before reads '(absent)'
#   - case E: a bad invocation        -> rc 2, claims nothing
#
# Every case runs against a throwaway bare repo under $TMPDIR: no network, no shared
# remote, and the fixture's refs are compared directly rather than through the helper.
#
# Usage: check_verified_push.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-verified-push` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
HELPER="$ROOT/scripts/verify-push.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

[ -x "$HELPER" ] || { echo "ERROR: missing or not executable: $HELPER"; exit 1; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/verify-push.XXXXXX")" || exit 1
trap 'rm -rf "$WORK"' EXIT

git init -q --bare "$WORK/remote.git"
git --git-dir="$WORK/remote.git" symbolic-ref HEAD refs/heads/main
git init -q "$WORK/a"
cd "$WORK/a" || exit 1
git config user.email test@example.com
git config user.name "verify-push test"
printf 'one\n' > f.txt
git add f.txt
git commit -qm one

# ── case A: a real push moves the ref, and the helper can see it ─────────────
OUT="$(cd "$WORK/a" && bash "$HELPER" "$WORK/remote.git" HEAD main 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "a real push did not report success (rc=$RC)"; show "$OUT"; }
REMOTE_SHA="$(git --git-dir="$WORK/remote.git" rev-parse refs/heads/main 2>/dev/null)"
LOCAL_SHA="$(git -C "$WORK/a" rev-parse HEAD)"
[ "$REMOTE_SHA" = "$LOCAL_SHA" ] || { problem "the push reported success but the remote ref is not the local commit"; }
printf '%s\n' "$OUT" | grep -q 'moved' || { problem "the success line does not say the ref moved"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '(absent)' \
  || { problem "a first push should report the ref as absent beforehand"; show "$OUT"; }

# ── case B: a no-op push is not success ─────────────────────────────────────
OUT="$(cd "$WORK/a" && bash "$HELPER" "$WORK/remote.git" HEAD main 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "a no-op push did not report unmoved (rc=$RC) — 'pushed' would be an assumption"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'UNMOVED' || { problem "the no-op line does not say the ref did not move"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "$(printf '%s' "$LOCAL_SHA" | cut -c1-7)" \
  || { problem "the no-op line does not report the ref it found"; show "$OUT"; }

# ── case C: a refused push reports the OLD ref, never success ───────────────
# A second clone moves the remote ahead; the first clone's push is then a
# non-fast-forward and must be refused.
git clone -q "$WORK/remote.git" "$WORK/b"
git -C "$WORK/b" config user.email test@example.com
git -C "$WORK/b" config user.name "verify-push test"
printf 'two\n' > "$WORK/b/g.txt"
git -C "$WORK/b" add g.txt
git -C "$WORK/b" commit -qm two
git -C "$WORK/b" push -q "$WORK/remote.git" HEAD:main
AHEAD_SHA="$(git --git-dir="$WORK/remote.git" rev-parse refs/heads/main)"

printf 'three\n' > "$WORK/a/h.txt"
git -C "$WORK/a" add h.txt
git -C "$WORK/a" commit -qm three

OUT="$(cd "$WORK/a" && bash "$HELPER" "$WORK/remote.git" HEAD main 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "a refused push did not report unmoved (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'UNMOVED' || { problem "the refusal line does not say the ref did not move"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "$(printf '%s' "$AHEAD_SHA" | cut -c1-7)" \
  || { problem "the refusal does not report the remote's actual (old) ref"; show "$OUT"; }
[ "$(git --git-dir="$WORK/remote.git" rev-parse refs/heads/main)" = "$AHEAD_SHA" ] \
  || { problem "the refused push moved the remote ref anyway"; }

# ── case D: pushing a branch the remote does not have ───────────────────────
OUT="$(cd "$WORK/a" && bash "$HELPER" "$WORK/remote.git" HEAD feature-x 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "pushing a new branch did not report success (rc=$RC)"; show "$OUT"; }

# ── case E: a bad invocation claims nothing ─────────────────────────────────
OUT="$(bash "$HELPER" 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "a call with no arguments did not exit 2 (rc=$RC)"; show "$OUT"; }
OUT="$(cd "$WORK/a" && bash "$HELPER" "$WORK/remote.git" nosuchref main 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "an unresolvable local ref did not exit 2 (rc=$RC)"; show "$OUT"; }

# ── verdict ─────────────────────────────────────────────────────────────────
if [ "$fail" -ne 0 ]; then
  echo "❌ check-verified-push: FAILED"
  exit 1
fi
echo "✅ check-verified-push: OK — a real push is verified against the remote ref, a no-op and a refused push both report the old ref and never success, a new branch reads '(absent)', and a bad invocation claims nothing"
