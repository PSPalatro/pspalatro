#!/usr/bin/env bash
# check_mainline_doctrine.sh — the canonical-fetch rule must be ONE rule (#2328).
#
# WHY THIS EXISTS
# `scripts/check-mainline-checkout.sh` and the base-hygiene preflight in
# `scripts/bootstrap-worktree.sh` both answer the same question — "is this `main` the
# integration line, or a line of its own?" — and both answer it the same way: a remote
# is the integration line by URL, not by name (#2328). Local ticket 15 re-expressed the
# bootstrap guard with its own copy of that test, so the repo briefly had two
# implementations of one doctrine, free to drift.
#
# The shared piece is the canonical-fetch predicate, not the whole loop. The two
# callers legitimately differ in shape — the checker judges ONE line and returns exit
# codes (0/1/3/4); the bootstrap guard iterates every `*/main` ref and warns per ref —
# so only the predicate is shared, and it now lives once, in scripts/lib/mainline.sh
# (mainline_ref_is_canonical_fetch). This test pins that it stays shared and that both
# paths agree on the same synthetic state.
#
# HOW IT PROVES IT BITES
# The fixture carries a canonical remote (`origin`) and a different-URL remote
# (`backup`), both sitting on a line that DIVERGES from the local `main`. Divergence
# matters: a ref that merely contains the tip is silent for a reason that has nothing
# to do with the URL, so it could not show whether the URL test is load-bearing.
#
# The control is the SECOND state: the SAME `origin/main` ref with `origin`'s URL
# changed to a non-canonical one. If the predicate were re-inlined as a name test, or
# if either path stopped consulting the URL, the two states would produce the same
# verdict and this test fails. As shipped, both paths flip together — silent / no NOTE
# when the URL is canonical, warned / noted when it is not.
#
# Usage: check_mainline_doctrine.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-mainline-doctrine` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BOOTSTRAP="$ROOT/scripts/bootstrap-worktree.sh"
CHECKER="$ROOT/scripts/check-mainline-checkout.sh"
LIB="$ROOT/scripts/lib/mainline.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -8; }

for f in "$BOOTSTRAP" "$CHECKER" "$LIB"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

WORK="$(mktemp -d "${TMPDIR:-/tmp}/mainline-doctrine-test.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

REPO="$WORK/repo"
mkdir -p "$REPO/scripts/lib" "$WORK/bin"
cp "$BOOTSTRAP" "$REPO/scripts/bootstrap-worktree.sh"
cp "$CHECKER"   "$REPO/scripts/check-mainline-checkout.sh"
cp "$LIB"       "$REPO/scripts/lib/mainline.sh"
cp "$ROOT/scripts/lib/verdict.sh" "$REPO/scripts/lib/verdict.sh"

# A stub openlore so bootstrap's analysis step is instant and never touches the host.
cat > "$WORK/bin/openlore" <<'STUB'
#!/usr/bin/env bash
case "${1:-}" in
  --version) echo "openlore 0.0.0 (doctrine test stub)" ;;
  *) exit 0 ;;
esac
STUB
chmod +x "$WORK/bin/openlore"

git -C "$REPO" init -q -b main
git -C "$REPO" config user.email test@example.com
git -C "$REPO" config user.name test
commit() { git -C "$REPO" add -A >/dev/null 2>&1 || true; git -C "$REPO" commit -qm "$1"; }

# ── the synthetic state ───────────────────────────────────────────────────────
#
#   root ── refs/heads/main        = BASE   (the local line)
#        ├─ refs/remotes/origin/main = TIP_O  (a separate line) on the canonical URL
#        └─ refs/remotes/backup/main = DIV_B  (a separate line) on some other URL
#
# Both remotes DIVERGE from the local `main`, so the only thing that can silence the
# bootstrap guard about `origin/main` is the URL test — which is the point.
#
# No remote is named `github`, so `origin` is the canonical remote here. That is the
# doctrine: the name carries no meaning, the URL does.
printf 'root\n' > "$REPO/README"; commit "root"
ROOT_COMMIT="$(git -C "$REPO" rev-parse refs/heads/main)"
printf 'local\n' > "$REPO/LOCAL"; commit "local work on main"
BASE="$(git -C "$REPO" rev-parse refs/heads/main)"
TREE="$(git -C "$REPO" rev-parse 'refs/heads/main^{tree}')"
TIP_O="$(git -C "$REPO" commit-tree "$TREE" -p "$ROOT_COMMIT" -m "origin's line")"
DIV_B="$(git -C "$REPO" commit-tree "$TREE" -p "$ROOT_COMMIT" -m "backup's line")"

git -C "$REPO" remote add origin https://github.com/scotthawes/PSP-latro.git
git -C "$REPO" remote add backup "file://$WORK/backup.git"
git -C "$REPO" update-ref refs/remotes/origin/main "$TIP_O"
git -C "$REPO" update-ref refs/remotes/backup/main "$DIV_B"

[ "$(git -C "$REPO" rev-parse refs/heads/main)" = "$BASE" ] \
  || problem "fixture is wrong: local main is not at BASE"
if git -C "$REPO" merge-base --is-ancestor "$BASE" "$TIP_O" 2>/dev/null; then
  problem "fixture is wrong: origin/main contains the tip, so the URL test would not be load-bearing"
fi

# ── 1. the predicate itself: canonical URL vs any other ──────────────────────
pred() { ( cd "$REPO" && . scripts/lib/mainline.sh && mainline_ref_is_canonical_fetch "$1" ); }

if pred refs/remotes/origin/main; then :; else
  problem "the canonical remote's main was not recognised as a canonical fetch"
fi
if pred refs/remotes/backup/main; then
  problem "a different-URL remote's main was called a canonical fetch — the URL test is gone"
fi
if pred refs/heads/main; then
  problem "a local branch was called a canonical fetch — a local main is never the integration line"
fi

# ── 2. both paths agree: canonical URL → same line, not warned ───────────────
git -C "$REPO" remote set-url origin https://github.com/scotthawes/PSP-latro.git

BOOT_OUT="$(cd "$REPO" && PATH="$WORK/bin:$PATH" bash scripts/bootstrap-worktree.sh 2>&1)"; BOOT_RC=$?
[ "$BOOT_RC" -eq 0 ] || { problem "bootstrap exited rc=$BOOT_RC in the fixture"; show "$BOOT_OUT"; }
printf '%s\n' "$BOOT_OUT" | grep -q 'refs/remotes/backup/main is a separate line' \
  || { problem "bootstrap did not warn about the diverged different-URL main — the guard did not run"; show "$BOOT_OUT"; }
printf '%s\n' "$BOOT_OUT" | grep -q 'refs/remotes/origin/main' \
  && { problem "bootstrap warned about a canonical-URL remote's main: a difference there is fetch freshness, not a second line (#2328)"; show "$BOOT_OUT"; }

CHECK_OUT="$(cd "$REPO" && bash scripts/check-mainline-checkout.sh main 2>&1)"; CHECK_RC=$?
[ "$CHECK_RC" -eq 1 ] || { problem "the checker answered rc=$CHECK_RC for a local main diverged from the integration ref; expected rc 1 (DIVERGED)"; show "$CHECK_OUT"; }
printf '%s\n' "$CHECK_OUT" | grep -q 'not the canonical repository' \
  && { problem "the checker called the canonical remote non-canonical"; show "$CHECK_OUT"; }

# ── 3. the control that makes §2 bite: SAME ref, non-canonical URL ───────────
#
# `origin/main` is unchanged; only its remote's URL is. If either path judged the ref
# by name, or skipped it for a reason unrelated to the URL, this state would look
# exactly like §2 and the test would be vacuous.
git -C "$REPO" remote set-url origin "file://$WORK/not-canonical.git"

BOOT_OUT2="$(cd "$REPO" && PATH="$WORK/bin:$PATH" bash scripts/bootstrap-worktree.sh 2>&1)"; BOOT_RC2=$?
[ "$BOOT_RC2" -eq 0 ] || { problem "bootstrap exited rc=$BOOT_RC2 in the control state"; show "$BOOT_OUT2"; }
printf '%s\n' "$BOOT_OUT2" | grep -q 'refs/remotes/origin/main is a separate line' \
  || { problem "with origin's URL non-canonical, bootstrap did NOT warn about origin/main — the canonical-fetch test is not load-bearing"; show "$BOOT_OUT2"; }

CHECK_OUT2="$(cd "$REPO" && bash scripts/check-mainline-checkout.sh main 2>&1)"; CHECK_RC2=$?
[ "$CHECK_RC2" -eq 1 ] || { problem "the checker answered rc=$CHECK_RC2 in the control state; expected rc 1 (DIVERGED)"; show "$CHECK_OUT2"; }
printf '%s\n' "$CHECK_OUT2" | grep -q 'not the canonical repository' \
  || { problem "with origin's URL non-canonical, the checker did not name it non-canonical — the two paths disagree on the same state"; show "$CHECK_OUT2"; }

# ── 4. the rule stays shared, not re-inlined ─────────────────────────────────
#
# A text check, because the behavioural cases above can pass while a second copy sits
# unused. `mainline_ref_is_canonical_fetch` must be the one definition both call, and
# neither script may carry its own.
grep -q 'mainline_ref_is_canonical_fetch' "$BOOTSTRAP" \
  || problem "bootstrap-worktree.sh no longer calls the shared canonical-fetch predicate"
grep -q 'mainline_remote_is_canonical' "$CHECKER" \
  || problem "check-mainline-checkout.sh no longer calls the shared canonical predicate"
grep -q 'CANONICAL_REPO="github.com' "$BOOTSTRAP" \
  && problem "bootstrap-worktree.sh has grown its own canonical-repo constant again — the duplication is back"
grep -q 'line_is_canonical_fetch()' "$BOOTSTRAP" \
  && problem "bootstrap-worktree.sh has re-inlined a private canonical-fetch predicate — the duplication is back"
grep -q 'CANONICAL_REPO="github.com' "$CHECKER" \
  && problem "check-mainline-checkout.sh has grown its own canonical-repo constant again — the duplication is back"

# ── verdict ──────────────────────────────────────────────────────────────────
if [ "$fail" -ne 0 ]; then
  echo "❌ check-mainline-doctrine: FAILED"
  exit 1
fi
echo "✅ check-mainline-doctrine: OK — one canonical-fetch rule, called by both the checker and the bootstrap guard; both flip together when a remote's URL stops being canonical"
