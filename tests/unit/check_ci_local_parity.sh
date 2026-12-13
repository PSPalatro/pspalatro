#!/usr/bin/env bash
# check_ci_local_parity.sh — every build surface CI compiles must be reachable locally.
#
# WHY THIS EXISTS
# #1300: CI's psp-build job built tests/visual/test_card_render as its own EBOOT step
# and no local target, script or gate built it — `make test` stayed green while the
# visual test's unity build could only fail after a push. #1288 closed the same class
# on another axis (a src module no host test can link) and #1298 on a third (the hook
# bypassed so often the gate lost its teeth); this is the CI/local surface axis.
#
# The property checked is presence, not semantics: for every `make` invocation in
# .github/workflows/ci.yml, each distinguishing token — a `-C <dir>` target directory,
# or a `NAME=` build flag — must appear in some file a developer can run it from (a
# Makefile, a shell script, or a python tool), outside .github/ and docs/. A surface
# reachable only from CI is a surface no local run can fail on, which is what #1300
# was. It is a drift guard: it catches a new CI-only build step, not a subtly wrong
# local command.
#
# Usage: check_ci_local_parity.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-ci-parity` (a prerequisite of run), so it
# runs in `make test` locally and in CI's unit-tests job with no workflow change.
#
# Exit codes: 0 = every CI build surface has a local entry point · 1 = at least one
# does not · 2 = usage, IO, or the workflow yielded no make invocations to check.

set -u

ROOT=${1:-$(cd "$(dirname "$0")/../.." && pwd)}
WF="$ROOT/.github/workflows/ci.yml"

if [ ! -f "$WF" ]; then
  # CI is refused account-wide and the workflow is deliberately removed (#1532):
  # with no workflow CI defines no build surfaces, so parity holds vacuously.
  echo "check-ci-parity: no workflow at $WF (CI disabled) — nothing for CI to build, parity vacuous"
  exit 0
fi

# A local entry point is a file a developer can actually run: a Makefile, a shell
# script, or a python tool. A mention in a source comment or a doc is prose, not an
# entry point — the first cut of this guard accepted anything outside .github/ and
# docs/ and passed on the very tree that had the bug, because
# tests/visual/test_card_render/test_main.c names its own directory in a header
# comment. git grep reads the working tree, so a not-yet-committed Makefile edit
# counts: the guard can run before the fix is committed.
has_local() {
  git -C "$ROOT" grep -qFI -- "$1" -- \
    ':(exclude).github' ':(exclude)docs' 'Makefile' '*/Makefile' '*.sh' '*.py' 2>/dev/null
}

missing=0
checked=0
surface_lines=0

while IFS= read -r entry; do
  lineno=${entry%%:*}
  raw=${entry#*:}

  # Full-line comments are prose about the build, not the build.
  trimmed=${raw#"${raw%%[![:space:]]*}"}
  case "$trimmed" in '#'*) continue ;; esac

  # Is this line a make invocation at all?
  printf '%s\n' "$raw" | grep -qE '(^|[^[:alnum:]_-])make([[:space:]]|$)' || continue
  surface_lines=$((surface_lines + 1))

  # Distinguishing tokens: `-C <dir>` build directories, then NAME= build flags.
  tokens=$(
    printf '%s\n' "$raw" | grep -oE -- '-C[[:space:]]+[^[:space:]]+' | sed -E 's/^-C[[:space:]]+//'
    printf '%s\n' "$raw" | grep -oE '(^|[[:space:]])[A-Za-z_][A-Za-z0-9_]*=' | sed -E 's/^[[:space:]]*//'
  )

  for token in $tokens; do
    checked=$((checked + 1))
    if has_local "$token"; then
      printf '  ok   ci.yml:%s  %s\n' "$lineno" "$token"
    else
      printf '  MISS ci.yml:%s  %s — no local entry point (Makefile/script/tool) mentions it\n' "$lineno" "$token"
      missing=$((missing + 1))
    fi
  done
done < <(grep -n '' "$WF")

# A guard that cannot see its subject is a silent pass — the #1299 failure mode.
if [ "$surface_lines" -eq 0 ] || [ "$checked" -eq 0 ]; then
  echo "check-ci-parity: FATAL: found $surface_lines make invocation(s) and $checked token(s) in $WF" >&2
  echo "  the workflow or the extraction changed shape; fix this guard rather than trusting its silence" >&2
  exit 2
fi

if [ "$missing" -gt 0 ]; then
  echo ""
  echo "check-ci-parity: FAIL — $missing of $checked CI build surface token(s) has no local entry point"
  echo "  fix: give each one a target or script a developer can run (e.g. a root Makefile"
  echo "       target, or a step in scripts/pre-merge-check.sh), or drop the CI step."
  exit 1
fi

echo "check-ci-parity: OK — $checked token(s) across $surface_lines CI make invocation(s) are locally reachable"
exit 0
