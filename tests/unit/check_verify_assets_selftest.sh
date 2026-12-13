#!/usr/bin/env bash
# check_verify_assets_selftest.sh — selftest for scripts/check-verify-assets.sh (#2606)
#
# The state this guards: `make verify-assets` on a public tree — no game-derived
# art, by design. Two of its five parts read that art and cannot be judged; three
# do not. Before #2606 the target was five make prerequisites, so the art-reading
# part exploded into sixteen interleaved pattern-rule reports and NO part's
# verdict appeared.
#
# The fix is a third state, and the thing worth pinning is that the third state is
# neither a pass nor a finding:
#
#   1. every part passing                  -> exit 0
#   2. the art is absent, a part defers    -> exit 3, NOT JUDGED, and the run still
#                                             says where the art comes from
#   3. a part found something              -> exit 1 (findings beat a deferral)
#   4. a part returns 2 with the art HERE  -> exit 2, not a deferral: the remedy
#                                             for "no art" would be a lie
#   5. a part dies without a verdict       -> exit 2, never a pass
#   6. a part skips by its own contract    -> exit 0, reported as SKIPPED
#   7. a root that is not this repo        -> exit 2, nothing judged
#   8. the driver and the Makefile agree on each part's command
#
# It drives the real script against a fixture root whose checks are stubs, so no
# toolchain, no art and no tracked file is involved.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CHECK="$ROOT/scripts/check-verify-assets.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0
pass() { echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; fails=$((fails + 1)); }

if [ ! -x "$CHECK" ]; then
    echo "  FAIL: $CHECK is missing or not executable"
    echo "check-verify-assets-selftest: 1 FAILED"
    exit 1
fi

F="$TMP/tree"
mkdir -p "$F/assets/originals" "$F/scripts" "$F/tools" "$F/rc" "$F/skip"
printf '{"textures": []}\n' >"$F/assets/manifest.json"

# The pin names one file that is NOT here: the public-tree shape.
printf '%s  assets/originals/atlases/Jokers_0_0.png\n' "$(printf '0%.0s' $(seq 64))" \
    >"$F/assets/originals/expected.sha256"

# Every part is a stub: it echoes, and exits whatever rc/<part> says.
stub_sh() { # <path> <part>
    cat >"$1" <<EOF
#!/usr/bin/env bash
if [ -f "skip/$2" ]; then echo "SKIP: $2 judged nothing — no archive."; fi
echo "stub output for $2"
exit "\$(cat "rc/$2" 2>/dev/null || echo 0)"
EOF
    chmod +x "$1"
}
stub_py() { # <path> <part>
    cat >"$1" <<EOF
import os, sys
skip = os.path.join("skip", "$2")
if os.path.exists(skip):
    print("SKIP: $2 judged nothing — no archive.")
print("stub output for $2")
try:
    rc = int(open(os.path.join("rc", "$2")).read().strip())
except (OSError, ValueError):
    rc = 0
sys.exit(rc)
EOF
}
stub_sh "$F/scripts/check-textures.sh" check-textures
stub_py "$F/tools/check_asset_reachability.py" check-reachability
stub_py "$F/scripts/check-asset-pipeline.py" check-asset-pipeline
stub_sh "$F/scripts/check-assets-reproducible.sh" check-assets-reproducible
stub_sh "$F/scripts/check-assets.sh" check-assets
# The driver probes the pin with the real script, so the fixture needs its answer:
# absent files -> 1 -> "the art is not here".
cp "$ROOT/scripts/check-derived-assets.sh" "$F/scripts/check-derived-assets.sh"

run_case() {
    bash "$CHECK" --root "$F" >"$TMP/out" 2>&1
    echo $?
}

# ── 1. everything judged and passing -> 0 ───────────────────────────────────
rc=$(run_case clean)
[ "$rc" -eq 0 ] && pass "all five parts passing is exit 0 (rc $rc)" \
                || fail "clean tree: expected rc 0, got $rc"
grep -q "exit 0" "$TMP/out" && pass "the verdict line says exit 0" \
                            || fail "no 'exit 0' verdict line on a clean tree"

# ── 2. the art is absent and a part defers -> 3, not 0 and not 1 ────────────
echo 2 >"$F/rc/check-textures"
rc=$(run_case deferred)
[ "$rc" -eq 3 ] && pass "a part that could not be judged is exit 3 (rc $rc)" \
                || fail "deferred tree: expected rc 3, got $rc"
grep -q "NOT JUDGED" "$TMP/out" && pass "the table names the part NOT JUDGED" \
                                || fail "the deferral is not visible in the table"
grep -q "make assets-from-game" "$TMP/out" \
    && pass "the exit-3 block names the step that supplies the art" \
    || fail "the deferral does not name make assets-from-game"
grep -q "could not audit" "$TMP/out" \
    && pass "the verdict says it could not audit, in those words" \
    || fail "the verdict does not say could not audit"
grep -q "exit 0" "$TMP/out" \
    && fail "the deferred part also reads as passed" \
    || pass "the deferred part does not also read as passed"

# ── 3. findings beat a deferral -> 1 ────────────────────────────────────────
echo 1 >"$F/rc/check-asset-pipeline"
rc=$(run_case findings)
[ "$rc" -eq 1 ] && pass "a finding is exit 1 even when another part deferred (rc $rc)" \
                || fail "findings tree: expected rc 1, got $rc"
grep -q "FINDINGS" "$TMP/out" && pass "the table names the part with findings" \
                              || fail "the finding is not visible in the table"
rm -f "$F/rc/check-asset-pipeline"

# ── 4. rc 2 with the art PRESENT is an error, not a deferral ────────────────
# Otherwise the run would explain itself with "the art is absent" while the art
# is right there: a remedy that cannot be true is worse than no verdict.
touch "$F/assets/originals/atlases/Jokers_0_0.png" 2>/dev/null \
    || { mkdir -p "$F/assets/originals/atlases" && touch "$F/assets/originals/atlases/Jokers_0_0.png"; }
rc=$(run_case art-present-rc2)
[ "$rc" -eq 2 ] && pass "a could-not-audit part with the art here is exit 2 (rc $rc)" \
                || fail "art-present rc 2: expected rc 2, got $rc"
grep -q "make assets-from-game" "$TMP/out" \
    && fail "the run blames the missing art while the art is present" \
    || pass "the run does not blame art that is present"
rm -f "$F/assets/originals/atlases/Jokers_0_0.png" "$F/rc/check-textures"

# ── 5. a part dies without a verdict -> 2, never a pass ─────────────────────
echo 127 >"$F/rc/check-reachability"
rc=$(run_case error)
[ "$rc" -eq 2 ] && pass "a part that returned no verdict is exit 2 (rc $rc)" \
                || fail "error tree: expected rc 2, got $rc"
grep -q "ERROR" "$TMP/out" && pass "the table names the part ERROR" \
                          || fail "the error is not visible in the table"
rm -f "$F/rc/check-reachability"

# ── 6. a documented skip is reported, and is not a deferral ─────────────────
echo 1 >"$F/skip/check-assets-reproducible"
rc=$(run_case skip)
[ "$rc" -eq 0 ] && pass "a part skipping by its own contract leaves exit 0 (rc $rc)" \
                || fail "skip tree: expected rc 0, got $rc"
grep -q "SKIPPED" "$TMP/out" && pass "the table names the part SKIPPED" \
                            || fail "the skip is not visible in the table"

# ── 7. a root that is not this repo is refused, not judged ──────────────────
mkdir -p "$TMP/not-a-tree"
bash "$CHECK" --root "$TMP/not-a-tree" >"$TMP/out7" 2>&1
rc=$?
[ "$rc" -eq 2 ] && pass "a root with no manifest is could-not-audit (rc 2)" \
                || fail "not-a-tree: expected rc 2, got $rc"

# ── 8. the driver runs what the Makefile target runs ────────────────────────
# One owner per check: if a target's command moves and the driver's does not, the
# composed gate silently stops testing what `make <target>` tests.
mk="$ROOT/Makefile"
for pair in \
    "check-textures|bash scripts/check-textures.sh" \
    "check-reachability|python3 tools/check_asset_reachability.py" \
    "check-asset-pipeline|python3 scripts/check-asset-pipeline.py" \
    "check-assets-reproducible|bash scripts/check-assets-reproducible.sh" \
    "verify-assets|bash scripts/check-verify-assets.sh"; do
    target="${pair%%|*}"
    cmd="${pair#*|}"
    body=$(grep -A 3 "^$target:" "$mk" | tr '\n' ' ')
    case "$body" in
        *"$cmd"*) pass "make $target runs: $cmd" ;;
        *) fail "make $target does not run '$cmd' (body: $body)" ;;
    esac
done
grep -q 'scripts/check-textures.sh' "$CHECK" \
    && pass "the driver composes check-textures through its script" \
    || fail "the driver no longer calls scripts/check-textures.sh"

echo
if [ "$fails" -gt 0 ]; then
    echo "check-verify-assets-selftest: $fails FAILED"
    exit 1
fi
echo "check-verify-assets-selftest: all checks passed"
