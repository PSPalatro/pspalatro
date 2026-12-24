#!/usr/bin/env bash
# #2254: doc-status --check must bound freshness, not just consistency.
#
# The gate verified the stamp matches its sha (sha exists, build number equals
# that sha's commit count) but not that the stamp is fresh — a consistent
# week-old stamp passed, and #2103 then #2237 regenerated STATUS.md by hand a
# week apart. The bound: a stamp more than FRESHNESS_COMMITS (120) behind the
# mainline tip fails, with the bound, the measured distance, and the remedy in
# the message.
#
# This drives the SHIPPED doc-status.py (not a copy of its logic) inside a
# throwaway repo: 131 commits, the mainline ref planted, and four STATUS.md
# fixtures — stale (125 behind, must fail), boundary-120 (must pass),
# boundary-121 (must fail), and wrong-build-number (the old consistency rule,
# must still fail). No network (`--check` never calls `gh`), no emulator.

set -eu
# The public check-phase preflight exports PSP_LATRO_REF=origin/main for
# ref-comparing checks; this fixture is a synthetic repo with its own
# refs/remotes/github/main, so the ambient override must not leak in. Case 6
# sets PSP_LATRO_REF explicitly on its own command line.
unset PSP_LATRO_REF
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
D=$(mktemp -d "${TMPDIR:-/tmp}/doc-status.XXXXXX")
trap 'rm -rf "$D"' EXIT

checks=0
failures=0

pass() { checks=$((checks + 1)); echo "  ok: $1"; }
fail() { checks=$((checks + 1)); failures=$((failures + 1)); echo "  FAIL: $1"; }

export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t
F="$D/fx"
mkdir -p "$F/scripts/lib" "$F/docs"
cp "$ROOT/scripts/doc-status.py" "$F/scripts/"
# doc-status asks the shared resolver for the line (#2462) — the fixture carries it,
# exactly as a checkout would.
cp "$ROOT/scripts/lib/mainline.sh" "$F/scripts/lib/"
git -C "$F" init -q -b main
git -C "$F" commit -q --allow-empty -m base
for i in $(seq 1 130); do git -C "$F" commit -q --allow-empty -m "c$i"; done
git -C "$F" update-ref refs/remotes/github/main refs/heads/main
TIP_COUNT=$(git -C "$F" rev-list --count refs/heads/main)

stamp_fixture() { # <sha> writes docs/STATUS.md stamped at <sha> with its true build
    local sha="$1"
    local build
    build=$(git -C "$F" rev-list --count "$sha")
    cat >"$F/docs/STATUS.md" <<EOF
# Status

<!-- BEGIN generated: make status -->
**Verified:** 2026-10-12, \`github/main\` at \`$sha\` (build \`v$build\`).
| Queue | 1 open |
<!-- END generated: make status -->

<!-- BEGIN generated: make status issues -->
1 open issues.
<!-- END generated: make status issues -->
EOF
}

run_check() { # sets RC + OUT
    OUT=""; RC=0
    OUT="$(cd "$F" && python3 scripts/doc-status.py --check 2>&1)" || RC=$?
}

# case 1: stale stamp (125 behind) fails with bound, distance, remedy.
STALE=$(git -C "$F" rev-parse "HEAD~125")
stamp_fixture "$STALE"
run_check
if [ "$RC" -eq 1 ]; then pass "stale stamp (125 behind) fails"; else fail "stale stamp exits $RC, expected 1"; fi
case "$OUT" in
    *"125 commits behind"*) pass "failure states the measured distance" ;;
    *) fail "failure does not state the distance: $OUT" ;;
esac
case "$OUT" in
    *"bound 120"*) pass "failure states the bound" ;;
    *) fail "failure does not state the bound" ;;
esac
case "$OUT" in
    *"make status"*) pass "failure states the remedy" ;;
    *) fail "failure does not state the remedy" ;;
esac

# case 2: boundary — exactly 120 behind passes, 121 fails.
AT120=$(git -C "$F" rev-parse "HEAD~120")
stamp_fixture "$AT120"
run_check
if [ "$RC" -eq 0 ]; then pass "120 behind passes (bound is inclusive)"; else fail "120 behind exits $RC, expected 0: $OUT"; fi
AT121=$(git -C "$F" rev-parse "HEAD~121")
stamp_fixture "$AT121"
run_check
if [ "$RC" -eq 1 ]; then pass "121 behind fails"; else fail "121 behind exits $RC, expected 1"; fi

# case 3: fresh stamp at the tip passes.
TIP=$(git -C "$F" rev-parse refs/heads/main)
stamp_fixture "$TIP"
run_check
if [ "$RC" -eq 0 ]; then pass "tip stamp passes"; else fail "tip stamp exits $RC, expected 0: $OUT"; fi

# case 4: the old consistency rule still bites (wrong build number).
TIP_COUNT_TIP=$(git -C "$F" rev-list --count "$TIP")
cat >"$F/docs/STATUS.md" <<EOF
# Status

<!-- BEGIN generated: make status -->
**Verified:** 2026-10-12, \`github/main\` at \`$TIP\` (build \`v$((TIP_COUNT_TIP + 7))\`).
| Queue | 1 open |
<!-- END generated: make status -->

<!-- BEGIN generated: make status issues -->
1 open issues.
<!-- END generated: make status issues -->
EOF
run_check
if [ "$RC" -eq 1 ]; then pass "wrong build number still fails"; else fail "wrong build fails with $RC, expected 1"; fi

# case 5 (#2462): with NO integration ref, the local `main` is not a substitute.
# mainline_ref() used to fall back to refs/heads/main, then HEAD, so this stamp was
# measured against a line nobody builds from — and passed (#1559). The resolver
# refuses, and a freshness that cannot be measured is a failure, not a pass.
STAMP_NOW=$(git -C "$F" rev-parse refs/heads/main)
stamp_fixture "$STAMP_NOW"
git -C "$F" update-ref -d refs/remotes/github/main
run_check
if [ "$RC" -eq 1 ]; then pass "no integration ref fails instead of measuring against local main"; else fail "no integration ref exits $RC, expected 1 — the local-main fallback is back"; fi
case "$OUT" in
    *"could not be measured"*) pass "the no-integration-ref failure says freshness is unknown" ;;
    *) fail "the no-integration-ref failure does not say freshness is unknown: $OUT" ;;
esac
git -C "$F" update-ref refs/remotes/github/main refs/heads/main

# case 6: PSP_LATRO_REF is the explicit public-sync mainline override.
git -C "$F" update-ref -d refs/remotes/github/main
STAMP_NOW=$(git -C "$F" rev-parse refs/heads/main)
stamp_fixture "$STAMP_NOW"
OUT=""; RC=0
OUT="$(cd "$F" && PSP_LATRO_REF=refs/heads/main python3 scripts/doc-status.py --check 2>&1)" || RC=$?
if [ "$RC" -eq 0 ]; then pass "PSP_LATRO_REF overrides the missing integration ref"; else fail "PSP_LATRO_REF override exits $RC, expected 0: $OUT"; fi
git -C "$F" update-ref refs/remotes/github/main refs/heads/main

# case 6b: a competing private origin/main (ahead on its own line) loses to the explicit public ref.
git -C "$F" update-ref -d refs/remotes/github/main
PRIVATE_TREE=$(git -C "$F" rev-parse "HEAD^{tree}")
PRIVATE=$(git -C "$F" rev-parse HEAD)
for i in $(seq 1 125); do
    PRIVATE=$(printf 'private %s\n' "$i" | git -C "$F" commit-tree "$PRIVATE_TREE" -p "$PRIVATE" -m "private $i")
done
git -C "$F" update-ref refs/remotes/origin/main "$PRIVATE"
STAMP_NOW=$(git -C "$F" rev-parse refs/heads/main)
stamp_fixture "$STAMP_NOW"
run_check
if [ "$RC" -eq 1 ]; then pass "without the override the competing origin/main is measured (fails)"; else fail "competing origin/main should fail (rc=$RC): $OUT"; fi
case "$OUT" in
    *"125 commits behind"*) pass "the competing origin/main reports 125 commits of divergence" ;;
    *) fail "the competing origin/main distance is not 125: $OUT" ;;
esac
OUT=""; RC=0
OUT="$(cd "$F" && PSP_LATRO_REF=refs/heads/main python3 scripts/doc-status.py --check 2>&1)" || RC=$?
if [ "$RC" -eq 0 ]; then pass "PSP_LATRO_REF beats a competing private origin/main"; else fail "PSP_LATRO_REF/competing origin exits $RC: $OUT"; fi
git -C "$F" update-ref -d refs/remotes/origin/main
git -C "$F" update-ref refs/remotes/github/main refs/heads/main

# case 7: --check-online compares the generated queue blocks against gh.
mkdir -p "$F/bin"
cat >"$F/bin/gh" <<'GHSH'
#!/usr/bin/env bash
case "$*" in
    *"--json number,title"*) printf '[{"number":1,"title":"[ui] one"}]\n' ;;
    *"--state open"*"--jq length"*) echo 1 ;;
    *"--state closed"*"--jq length"*) echo 1 ;;
    *"--state merged"*"--jq length"*) echo 0 ;;
    *) printf '[]\n' ;;
esac
GHSH
chmod +x "$F/bin/gh"
TIP=$(git -C "$F" rev-parse refs/heads/main)
stamp_fixture "$TIP"
(cd "$F" && PATH="$F/bin:$PATH" python3 scripts/doc-status.py >/dev/null 2>&1)
OUT=""; RC=0
OUT="$(cd "$F" && PATH="$F/bin:$PATH" python3 scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 0 ]; then pass "--check-online passes on a freshly generated page"; else fail "--check-online exits $RC on fresh page: $OUT"; fi

# 7a: a mainline advance within the freshness bound must not fail the online check:
# the identity block is regenerated from the stamped sha, not the newer tip.
git -C "$F" commit -q --allow-empty -m "advance mainline"
git -C "$F" update-ref refs/remotes/github/main refs/heads/main
OUT=""; RC=0
OUT="$(cd "$F" && PATH="$F/bin:$PATH" python3 scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 0 ]; then pass "--check-online passes after a mainline advance within the bound"; else fail "--check-online fails after a mainline advance (rc=$RC): $OUT"; fi

python3 - "$F/docs/STATUS.md" <<'PYSED'
import sys
p = sys.argv[1]
s = open(p).read().replace("| Queue | 1 open issues, 1 closed, 0 merged PRs |",
                           "| Queue | 99 open issues, 1 closed, 0 merged PRs |")
open(p, "w").write(s)
PYSED
OUT=""; RC=0
OUT="$(cd "$F" && PATH="$F/bin:$PATH" python3 scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 1 ]; then pass "--check-online fails on a stale queue block"; else fail "--check-online exits $RC on stale queue, expected 1: $OUT"; fi
case "$OUT" in
    *"make status"*) pass "--check-online names the make status remedy" ;;
    *) fail "--check-online does not name the remedy: $OUT" ;;
esac

# 7b: missing or failing gh is could-not-audit (exit 2), never a traceback.
mkdir -p "$F/bin-fail"
printf '#!/usr/bin/env bash\necho "gh: not authenticated" >&2\nexit 1\n' >"$F/bin-fail/gh"
chmod +x "$F/bin-fail/gh"
OUT=""; RC=0
OUT="$(cd "$F" && PATH="$F/bin-fail:$PATH" python3 scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 2 ]; then pass "a failing gh exits 2 (could not audit)"; else fail "failing gh exits $RC, expected 2: $OUT"; fi
case "$OUT" in
    *"COULD NOT AUDIT"*) pass "failing gh names COULD NOT AUDIT" ;;
    *) fail "failing gh does not name COULD NOT AUDIT: $OUT" ;;
esac
PYBIN=$(command -v python3)
OUT=""; RC=0
OUT="$(cd "$F" && PATH="/usr/bin:/bin" "$PYBIN" scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 2 ]; then pass "a missing gh exits 2 (could not audit)"; else fail "missing gh exits $RC, expected 2: $OUT"; fi
case "$OUT" in
    *"COULD NOT AUDIT"*) pass "missing gh names COULD NOT AUDIT" ;;
    *) fail "missing gh does not name COULD NOT AUDIT: $OUT" ;;
esac

# 7c: the online check still runs when an offline problem (stale stamp) is present.
python3 - "$F/docs/STATUS.md" "$STALE" "$(git -C "$F" rev-list --count "$STALE")" <<'PYSTALE'
import re, sys
p, sha, build = sys.argv[1:]
s = open(p).read()
s = re.sub(r"`[0-9a-f]{7,40}`", f"`{sha}`", s, count=1)
s = re.sub(r"\(build `v\d+`\)", f"(build `v{build}`)", s, count=1)
open(p, "w").write(s)
PYSTALE
OUT=""; RC=0
OUT="$(cd "$F" && PATH="$F/bin:$PATH" python3 scripts/doc-status.py --check-online 2>&1)" || RC=$?
if [ "$RC" -eq 1 ]; then pass "stale stamp + stale queue still fails"; else fail "stale stamp + stale queue exits $RC, expected 1: $OUT"; fi
case "$OUT" in
    *"commits behind"*) pass "the offline freshness problem is reported" ;;
    *) fail "the offline freshness problem is missing: $OUT" ;;
esac
case "$OUT" in
    *"GitHub open issues"*|*"GitHub-grounded regeneration"*) pass "the online block problem is also reported" ;;
    *) fail "the online block problem was skipped alongside an offline problem: $OUT" ;;
esac

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-doc-status: $checks case(s) — stale fails with bound+distance+remedy, boundary holds, consistency preserved"
    exit 0
fi
echo "  ❌ check-doc-status: $failures of $checks case(s) failed"
exit 1
