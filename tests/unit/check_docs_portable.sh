#!/usr/bin/env bash
# check_docs_portable.sh — the docs scrub and its lint must bite, and must not invent
# findings (#2611).
#
# WHY THIS EXISTS
# #2611 decided that `docs/` publishes scrubbed, and that a docs lint keeps it that way.
# Both halves can fail silently in opposite directions: a scrub that misses a token
# leaves a coordinate in a public record, and a lint that over-matches refuses a
# legitimate relative path, date or issue number until contributors learn to bypass it
# (the failure mode every lane here is written against). So the two directions are
# driven against a throwaway repository, and the scrub is asserted to be idempotent —
# a second run must report zero, or "scrub once" is a claim rather than a property.
#
# Every case runs under $TMPDIR; the caller's checkout is never judged or written.
#
# Usage: check_docs_portable.sh   (no arguments)
# Wired into tests/unit as `check-docs-portable-selftest`.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SCRUB="$ROOT/tools/scrub_docs.py"
LINT="$ROOT/scripts/check-docs-portable.py"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -12; }

for f in "$SCRUB" "$LINT"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

WORK=$(mktemp -d "${TMPDIR:-/tmp}/docs-portable-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

new_repo() { # <name> → path on stdout
  local d="$WORK/$1"
  mkdir -p "$d/docs/changes" "$d/src"
  git -C "$d" init -q -b main
  git -C "$d" config user.email test@example.com
  git -C "$d" config user.name test
  printf 'int x;\n' > "$d/src/x.c"
  printf '%s\n' "$d"
}

finish_repo() { # <repo>
  git -C "$1" add -A >/dev/null 2>&1
  git -C "$1" commit -qm fixture
}

# ── case 1: a clean document is not refused ─────────────────────────────────
CLEAN=$(new_repo clean)
cat > "$CLEAN/docs/changes/CHG-1-clean.md" <<'EOF'
# CHG-1-clean

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Owner | build agent |

See `docs/README.md` and `src/x.c:12`, issue #2611, PR #1234, sha `33d3b566`.
A runtime at `<local>/tmp/runtime`, `/dev/null`, `/usr/bin/env`, `/bin/bash`.
The fixture is `/nonexistent/runtime`. Home-relative: `~/.config/ppsspp`.
Prose joins with and/or, and a well-tested include is `-I<local>/pspdev/x`.
A relative `src/Users/manual.md`, a URL https://example.com/Users/x, `pre-/tmp/x`.
EOF
finish_repo "$CLEAN"
OUT=$(python3 "$LINT" --root "$CLEAN" 2>&1); RC=$?
[ "$RC" -eq 0 ] || { problem "clean document was refused (rc=$RC)"; show "$OUT"; }

# ── case 2: a leaked coordinate is refused, and named ──────────────────────
BAD=$(new_repo bad)
cat > "$BAD/docs/changes/CHG-2-bad.md" <<'EOF'
# CHG-2-bad

| Field | Value |
|-------|-------|
| Owner | work-horse |

Work happened in /Users/someone/projects/psp-latro/src/x.c and /tmp/scratch.log,
dispatched as hermes-c20cf28d by @hermes-agent.
EOF
finish_repo "$BAD"
OUT=$(python3 "$LINT" --root "$BAD" 2>&1); RC=$?
[ "$RC" -eq 1 ] || { problem "leak was not refused (rc=$RC)"; show "$OUT"; }
for token in "/Users/someone/projects/psp-latro/src/x.c" "/tmp/scratch.log" \
             "hermes-c20cf28d" "@hermes-agent"; do
  printf '%s\n' "$OUT" | grep -qF "$token" \
    || { problem "refusal did not name $token"; show "$OUT"; }
done
printf '%s\n' "$OUT" | grep -qF "CHG-2-bad.md:" \
  || { problem "refusal did not name the file"; show "$OUT"; }

# ── case 3: the scrub rewrites exactly the four categories ─────────────────
python3 "$SCRUB" --root "$BAD" >/dev/null 2>&1 || problem "scrub exited non-zero on the bad fixture"
BODY=$(cat "$BAD/docs/changes/CHG-2-bad.md")
REC="/tmp/scratch.log"
case "$BODY" in
  *"src/x.c"*) : ;;
  *) problem "an in-tree absolute path did not become repo-relative"; show "$BODY" ;;
esac
case "$BODY" in
  *"/Users/someone"*) problem "the home path survived the scrub"; show "$BODY" ;;
esac
printf '%s\n' "$BODY" | grep -qE '(^|[[:space:]]|`)'"$REC" \
  && { problem "the scratch path survived as an absolute path"; show "$BODY"; }
case "$BODY" in
  *"hermes-c20cf28d"*) problem "the dispatch id survived the scrub"; show "$BODY" ;;
  *"@hermes-agent"*) problem "the agent handle survived the scrub"; show "$BODY" ;;
esac
for want in "<local>/tmp/scratch.log" "<dispatch>" "build agent" "<agent>"; do
  case "$BODY" in
    *"$want"*) : ;;
    *) problem "scrub did not write $want"; show "$BODY" ;;
  esac
done

# ── case 4: the scrub is idempotent and the lint then passes ───────────────
OUT=$(python3 "$SCRUB" --root "$BAD" 2>&1)
printf '%s\n' "$OUT" | grep -q "0 changed, 0 token(s)" \
  || { problem "a second scrub still reported changes"; show "$OUT"; }
OUT=$(python3 "$LINT" --root "$BAD" 2>&1); RC=$?
[ "$RC" -eq 0 ] || { problem "the lint refused the scrubbed tree (rc=$RC)"; show "$OUT"; }

# ── case 5: the scrub --check writes nothing ───────────────────────────────
BAD2=$(new_repo checkmode)
printf 'log at /tmp/keep.log\n' > "$BAD2/docs/changes/CHG-3-check.md"
finish_repo "$BAD2"
OUT=$(python3 "$SCRUB" --root "$BAD2" --check 2>&1); RC=$?
[ "$RC" -eq 1 ] || { problem "scrub --check did not exit 1 on a leak (rc=$RC)"; show "$OUT"; }
grep -q "/tmp/keep.log" "$BAD2/docs/changes/CHG-3-check.md" \
  || problem "scrub --check rewrote the file"

# ── case 6: a path glued to its option is still a coordinate ───────────────
# GNU getopt allows `-I/Users/…` with no space, so the boundary in front of the
# slash is a flag rather than whitespace. It is the same coordinate: refused, and
# rewritten with the flag kept so the recipe still runs.
FLAG=$(new_repo flag-attached)
cat > "$FLAG/docs/changes/CHG-4-flag.md" <<'EOF'
# CHG-4-flag

psp-gcc -I/Users/someone/pspdev/psp/sdk/include -G0 -O2 -Wall \
    -L/Users/someone/pspdev/psp/lib -lpspgum -lpspgu
Configure once with --prefix=/Users/someone/pspdev/psp.
EOF
finish_repo "$FLAG"
OUT=$(python3 "$LINT" --root "$FLAG" 2>&1); RC=$?
[ "$RC" -eq 1 ] || { problem "a flag-attached path was not refused (rc=$RC)"; show "$OUT"; }
for token in "-I/Users/someone/pspdev/psp/sdk/include" \
             "-L/Users/someone/pspdev/psp/lib" "/Users/someone/pspdev/psp"; do
  printf '%s\n' "$OUT" | grep -qF -- "$token" \
    || { problem "refusal did not name $token"; show "$OUT"; }
done
python3 "$SCRUB" --root "$FLAG" >/dev/null 2>&1 \
  || problem "scrub exited non-zero on the flag-attached fixture"
BODY=$(cat "$FLAG/docs/changes/CHG-4-flag.md")
case "$BODY" in
  *"/Users/someone"*) problem "the flag-attached home path survived the scrub"; show "$BODY" ;;
esac
for want in "-I<local>/pspdev/psp/sdk/include" "-L<local>/pspdev/psp/lib" \
            "--prefix=<local>/pspdev/psp"; do
  case "$BODY" in
    *"$want"*) : ;;
    *) problem "scrub did not write $want (the flag must survive)"; show "$BODY" ;;
  esac
done
OUT=$(python3 "$SCRUB" --root "$FLAG" 2>&1)
printf '%s\n' "$OUT" | grep -q "0 changed, 0 token(s)" \
  || { problem "a second scrub of the flag fixture still reported changes"; show "$OUT"; }
OUT=$(python3 "$LINT" --root "$FLAG" 2>&1); RC=$?
[ "$RC" -eq 0 ] || { problem "the lint refused the scrubbed flag fixture (rc=$RC)"; show "$OUT"; }

# ── #2652: an export has no .git, and the gate must still judge it ──────────
# The tree that becomes public is a plain directory. Before this case the lint
# answered "nothing judged" there, which reads as a pass and is not one.
PLAIN=$(mktemp -d)/export
mkdir -p "$PLAIN/docs"
printf 'Leaked path /Users/someone/secret in a plain directory.\n' > "$PLAIN/docs/leak.md"
OUT=$(python3 "$LINT" --root "$PLAIN" 2>&1); RC=$?
[ "$RC" -eq 1 ] || { problem "a plain directory with a leak was not refused (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "nothing judged" \
  && problem "the plain-directory run still says nothing was judged"
printf 'No local coordinate here.\n' > "$PLAIN/docs/leak.md"
OUT=$(python3 "$LINT" --root "$PLAIN" 2>&1); RC=$?
[ "$RC" -eq 0 ] || { problem "a clean plain directory was refused (rc=$RC)"; show "$OUT"; }

if [ "$fail" -eq 0 ]; then
  echo "OK: docs scrub rewrites all four categories, a flag-attached path loses only the path, --check writes nothing, the lint names the file and token, and a clean document is not refused"
fi
exit "$fail"
