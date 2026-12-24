#!/usr/bin/env bash
# check_golden_gate_selftest.sh — the golden gate must bite, and must not lie (#2480)
#
# The merge gate used to close with "NOT checked by this gate: the rendered frames",
# so the pixel baseline could rot while every gate stayed green. The check that fixes
# that is only worth having if all four outcomes can be produced, and if the two
# failure kinds stay distinguishable:
#
#   ok        every scoped screen matched, no anchor stale
#   findings  a screen's committed frame no longer matches  -> FAIL
#   stale     pixels matched, but an anchor is past the bound -> WARN/not a pass
#   could-not-audit  no runtime                            -> FAIL, never PASS
#
# It also proves the classification: a mismatch on a STALE anchor (re-record) and a
# mismatch on a clean anchor (investigate) are named differently.
#
# Synthetic git repositories and a stub golden-fast; no emulator, no licensed
# runtime, and the real fixtures are never touched.
#
# Usage: bash tests/unit/check_golden_gate_selftest.sh [repo-root]

set -uo pipefail

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
GATE="$ROOT/scripts/golden-gate.sh"
STALE="$ROOT/scripts/check-golden-stale.py"
CHECKER="$ROOT/tests/unit/check_golden_fixtures.py"
MAINLINE="$ROOT/scripts/lib/mainline.sh"
VERDICT="$ROOT/scripts/lib/verdict.sh"
RECORD_LIB="$ROOT/scripts/lib/golden-record.sh"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/golden-gate-test.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
tests=0
ok()  { pass=$((pass + 1)); tests=$((tests + 1)); echo "  PASS: $1"; }
bad() { fail=$((fail + 1)); tests=$((tests + 1)); echo "  FAIL: $1"; }
check() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 (expected '$2', got '$3')"; fi; }
contains() { # <label> <haystack> <needle>
    case "$2" in
        *"$3"*) ok "$1" ;;
        *) bad "$1 — output did not contain '$3'" ;;
    esac
}
not_contains() {
    case "$2" in
        *"$3"*) bad "$1 — output unexpectedly contained '$3'" ;;
        *) ok "$1" ;;
    esac
}

for f in "$GATE" "$STALE" "$CHECKER" "$MAINLINE" "$VERDICT" "$RECORD_LIB"; do
    [ -f "$f" ] || { echo "FATAL: missing $f" >&2; exit 2; }
done

commit() { git -C "$1" add -A >/dev/null 2>&1; git -C "$1" commit -qm "$2" --allow-empty; }

# A throwaway checkout carrying the shipped scripts and a two-screen golden record.
# <name> <menu-anchor: "old"|"tip"> - "old" leaves one source commit after the
# anchor (menu stale); "tip" anchors menu at the tip (menu clean).
fixture() {
    local d="$WORK/$1" anchor_commit
    mkdir -p "$d/scripts/lib" "$d/tests/unit" "$d/tests/integration/golden" \
             "$d/src/screen" "$d/docs"
    git -C "$d" init -q -b main
    git -C "$d" config user.email test@example.com
    git -C "$d" config user.name test

    cp "$GATE" "$d/scripts/golden-gate.sh"
    cp "$STALE" "$d/scripts/check-golden-stale.py"
    cp "$ROOT/scripts/golden-scope.sh" "$d/scripts/golden-scope.sh"
    cp "$CHECKER" "$d/tests/unit/check_golden_fixtures.py"
    cp "$MAINLINE" "$d/scripts/lib/mainline.sh"
    cp "$VERDICT" "$d/scripts/lib/verdict.sh"
    cp "$RECORD_LIB" "$d/scripts/lib/golden-record.sh"

    printf 'GOLDEN_ALL_SCREENS ?= menu:0 shop:3\n' > "$d/Makefile"
    printf 'golden-update:\n' >> "$d/Makefile"
    printf '\t@GOLDEN_RUNTIME="$(GOLDEN_RUNTIME)" bash scripts/golden-update.sh $(GOLDEN_UPDATE_ARGS)\n' >> "$d/Makefile"
    printf 'GOLDEN_RUNTIME ?= $(PSP_GAME_DIR)\n' >> "$d/Makefile"
    printf 'base\n' > "$d/README"
    printf '__pycache__/\n' > "$d/.gitignore"
    printf 'menu v1\n' > "$d/src/screen/menu.c"
    printf 'shop v1\n' > "$d/src/screen/shop.c"
    printf 'docs\n' > "$d/docs/notes.md"
    commit "$d" "fixture base"
    anchor_commit="$(git -C "$d" rev-parse HEAD)"

    printf '{"frame_index": 120, "screens": {' > "$d/tests/integration/golden/golden.json"
    printf '"menu": {"game_build": "v1_%s", "sources": ["src/screen/menu.c"]},' "$anchor_commit" >> "$d/tests/integration/golden/golden.json"
    printf '"shop": {"game_build": "v1_%s", "sources": ["src/screen/shop.c"]}}}\n' "$anchor_commit" >> "$d/tests/integration/golden/golden.json"
    commit "$d" "fixture golden record"

    # A commit that draws menu, and one that touches no declared source.
    printf 'menu v2\n' > "$d/src/screen/menu.c"
    commit "$d" "change menu"
    printf 'docs v2\n' > "$d/docs/notes.md"
    commit "$d" "change docs only"

    printf '%s' "$d"
}

as_mainline() { git -C "$1" update-ref refs/remotes/github/main refs/heads/main; }
fake_runtime() { mkdir -p "$1"; : > "$1/Balatro.exe"; }

# #2617: every fixture below carries the map and no `.raw`, so by the record's own
# predicate it is map-only. Arms 1-10 are about the gate's pixel/runtime behaviour and
# need the gate past that door, so they force "recorded" through the lib's documented
# test seam. The record-state arms at the end override it in the other direction.
export PSP_GOLDEN_RECORD_STATE=recorded

# ── 1. the stale-anchor report: bites, scopes by source, and honours the bound ──

d=$(fixture report-stale); as_mainline "$d"
OUT="$(cd "$d" && python3 scripts/check-golden-stale.py --json "$WORK/stale.json" 2>&1)"; RC=$?
check "a moved declared source makes the report stale (rc)" "5" "$RC"
contains "the stale report names the screen" "$OUT" "STALE  menu"
not_contains "the stale report does not name a screen whose source did not move" "$OUT" "STALE  shop"
contains "the stale report prints the re-record command from the Makefile" "$OUT" \
    "make golden-update GOLDEN_UPDATE_ARGS='--screens \"menu:0\"'"
if python3 - "$WORK/stale.json" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
assert doc["state"] == "stale", doc["state"]
assert "menu" in doc["stale"], doc["stale"]
assert "shop" not in doc["stale"], doc["stale"]
assert doc["screens"]["menu"]["touches"] == 1, doc["screens"]["menu"]
PY
then
    ok "the JSON report carries the per-screen verdict"
else
    bad "the JSON report does not carry menu in its stale list"
fi

OUT="$(cd "$d" && python3 scripts/check-golden-stale.py --bound 1 2>&1)"; RC=$?
check "the bound is honoured: 1 touch with --bound 1 is not stale (rc)" "0" "$RC"
not_contains "the bound suppresses the stale line" "$OUT" "STALE  menu"

# ── 2. no integration ref is could-not-audit, never a clean report ─────────────

d=$(fixture report-no-line)
OUT="$(cd "$d" && python3 scripts/check-golden-stale.py 2>&1)"; RC=$?
check "a missing integration ref is could-not-audit (rc)" "2" "$RC"
contains "the missing-line report says COULD NOT AUDIT" "$OUT" "COULD NOT AUDIT"
contains "the missing-line report explains why" "$OUT" "did not resolve"

# ── 2b. an anchor recorded on a feature branch is judged, not unjudged ────────
#
# The exact situation this change is in: golden-update runs in a lane cut from an
# older tip, so the anchor names a commit the integration line does not contain.
# A commit cannot name itself, and the lane is not rebased before the gate runs,
# so demanding "anchor is an ancestor of the line" would call a correct re-record
# COULD NOT AUDIT. The drift query still answers the question that matters — what
# has the line got that this frame's build has not (`anchor..integration`) — so the
# report judges it and names the screen the line moved.

d=$(fixture report-branch-anchor)
git -C "$d" switch -qc feature main~2
printf 'feature note\n' > "$d/docs/feature.md"
commit "$d" "feature commit the anchor names"
ANCHOR="$(git -C "$d" rev-parse HEAD)"
python3 - "$d/tests/integration/golden/golden.json" "$ANCHOR" <<'PY'
import json, sys
path, anchor = sys.argv[1], sys.argv[2]
doc = json.load(open(path))
for entry in doc["screens"].values():
    entry["game_build"] = "v1_%s" % anchor
json.dump(doc, open(path, "w"))
PY
commit "$d" "record the golden on the feature branch"
as_mainline "$d"
OUT="$(cd "$d" && python3 scripts/check-golden-stale.py 2>&1)"; RC=$?
check "an anchor on a diverged feature branch is judged, not unjudged (rc)" "5" "$RC"
contains "the branch-anchored report names the screen the line moved" "$OUT" "STALE  menu"
not_contains "the branch-anchored report does not call the anchor unjudged" "$OUT" "UNJUDGED"

# ── 2c. an anchor with no common history is could-not-audit, not stale-forever ─
#
# `anchor..integration` on an unrelated root returns every integration commit and
# would read as maximally stale. That number would be invented, so the report
# refuses to produce it: the fixture checker already fails such an anchor as
# diverged (#1252/#1339), and a report that did not judge is never a clean one.

d=$(fixture report-unrelated-anchor)
TREE="$(git -C "$d" rev-parse 'HEAD^{tree}')"
ORPHAN="$(printf 'orphan\n' | git -C "$d" commit-tree "$TREE")"
python3 - "$d/tests/integration/golden/golden.json" "$ORPHAN" <<'PY'
import json, sys
path, anchor = sys.argv[1], sys.argv[2]
doc = json.load(open(path))
doc["screens"]["menu"]["game_build"] = "v1_%s" % anchor
json.dump(doc, open(path, "w"))
PY
commit "$d" "point menu at an unrelated root"
as_mainline "$d"
OUT="$(cd "$d" && python3 scripts/check-golden-stale.py 2>&1)"; RC=$?
check "an anchor on an unrelated history is could-not-audit (rc)" "2" "$RC"
contains "the unrelated anchor is named unjudged" "$OUT" "UNJUDGED menu"
contains "the unrelated anchor report says COULD NOT AUDIT" "$OUT" "COULD NOT AUDIT"

# ── 3. the gate: no runtime is COULD NOT AUDIT, not PASS ──────────────────────
#
# The stale report still runs (it is git-only), but the pixel half refuses to
# invent a verdict. This is the distinction the ticket exists for.

d=$(fixture gate-no-runtime); as_mainline "$d"
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/no-such-runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "no runtime exits could-not-audit (rc)" "2" "$RC"
contains "no runtime says the pixels were not audited" "$OUT" "COULD NOT AUDIT the golden pixels"
contains "no runtime says it is not a pass" "$OUT" "NOT a pass"
not_contains "no runtime never prints a golden PASS" "$OUT" "golden gate: PASS"

# ── 4. the gate: a pixel mismatch on a stale anchor names the stale kind ──────

d=$(fixture gate-stale-pixel); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "golden-fast: menu:0"
echo "FAIL  menu   (rc=1, 4535 px over tolerance, max 99) — both attempts"
exit 1
SH
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a pixel mismatch exits findings (rc)" "1" "$RC"
contains "the mismatch names the screen" "$OUT" "PIXEL MISMATCH [menu]"
contains "the mismatch names the STALE ANCHOR kind" "$OUT" "kind: STALE ANCHOR"
contains "the stale-kind fix is a re-record" "$OUT" "re-record this screen"
not_contains "a stale mismatch is not reported as a clean pixel" "$OUT" "kind: PIXEL"

# ── 5. the gate: a pixel mismatch on a clean anchor names the PIXEL kind ──────

d=$(fixture gate-clean-pixel); as_mainline "$d"; fake_runtime "$d/runtime"
# The fixture's menu is stale; inside the same repo, make the report clean by
# tolerating the one source commit. The mismatch must then be classified PIXEL.
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "FAIL  menu   (rc=1, 12 px over tolerance, max 9) — both attempts"
exit 1
SH
OUT="$(cd "$d" && GOLDEN_STALE_BOUND=99 GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a mismatch with no stale anchor still exits findings (rc)" "1" "$RC"
contains "the clean mismatch names the screen" "$OUT" "PIXEL MISMATCH [menu]"
contains "the clean mismatch names the PIXEL kind" "$OUT" "kind: PIXEL"
contains "the pixel-kind fix is to investigate" "$OUT" "inspect the capture"
not_contains "a clean mismatch is not blamed on a stale anchor" "$OUT" "kind: STALE ANCHOR"

# ── 6. the gate: pixels pass but an anchor is stale -> stale, not PASS ────────

d=$(fixture gate-stale-report); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "PASS  menu   (0 px over tolerance, 56s)"
exit 0
SH
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "pixels pass with a stale anchor exits stale (rc)" "5" "$RC"
contains "the stale-gate line says not a pass" "$OUT" "STALE (not a pass)"
contains "the stale report names the screen" "$OUT" "STALE  menu"
not_contains "the stale gate does not claim a clean PASS" "$OUT" "golden gate: PASS"

# ── 7. the gate: pixels pass and no anchor is stale -> PASS (the control) ─────

OUT="$(cd "$d" && GOLDEN_STALE_BOUND=99 GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a clean run exits 0 (rc)" "0" "$RC"
contains "a clean run says PASS" "$OUT" "golden gate: PASS"

# ── 8. the gate: a capture that did not run is could-not-audit ────────────────

d=$(fixture gate-cannot-run); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "CANNOT RUN menu (rc=2, no compare record) — HARNESS FAIL: emulator exited"
exit 2
SH
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a capture that could not run exits could-not-audit (rc)" "2" "$RC"
contains "the un-run capture is named" "$OUT" "COULD NOT AUDIT [menu]"
contains "the un-run capture says it is not a pass" "$OUT" "not a pass"

# ── 9. docs-only costs zero captures, and needs no runtime (#2494) ────────────
#
# A diff whose every path is under docs/ cannot move a frame, so the probe must
# take the zero-capture path: no runtime check, no capture, and an explicit
# NOTHING TO COMPARE rather than a claim that screens matched. Keep the docs edit
# uncommitted so the commit-count build number is unchanged (#2567); a committed
# docs change would move the build-number screens and is no longer docs-only.

d=$(fixture gate-docs-only)
cp "$ROOT/scripts/golden-fast.sh" "$d/scripts/"
commit "$d" "fixture carries the scoping script"
as_mainline "$d"
printf 'more docs\n' >> "$d/docs/notes.md"
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/no-such-runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a docs-only diff with no runtime still exits 0 (nothing to compare)" "0" "$RC"
contains "docs-only says NOTHING TO COMPARE" "$OUT" "NOTHING TO COMPARE"
contains "docs-only says zero captures" "$OUT" "0 screen captures"
contains "docs-only reports why nothing was compared" "$OUT" "docs-only diff"
not_contains "docs-only never claims a pixel PASS" "$OUT" "golden gate: PASS"
not_contains "docs-only does not demand a runtime" "$OUT" "COULD NOT AUDIT the golden pixels"

# ── 9b. the control: a code diff still requires the runtime ──────────────────

d=$(fixture gate-code-needs-runtime)
cp "$ROOT/scripts/golden-fast.sh" "$d/scripts/"
commit "$d" "fixture carries the scoping script"
as_mainline "$d"
printf 'menu v3\n' >> "$d/src/screen/menu.c"
commit "$d" "a source commit on the integration tip"
OUT="$(cd "$d" && GOLDEN_RUNTIME="$d/no-such-runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a code diff with no runtime is still could-not-audit (rc)" "2" "$RC"
contains "a code diff with no runtime is not skipped as docs-only" "$OUT" "COULD NOT AUDIT the golden pixels"
not_contains "a code diff never takes the zero-capture path" "$OUT" "NOTHING TO COMPARE"

# ── 10. the worker width reaches the capture run; the report names why ───────
#
# The pool itself is golden-sweep.sh's (#2268); this gate's job is to pass the
# width through unchanged and surface the reason each screen was compared.

d=$(fixture gate-jobs); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
case " $* " in
    *" --print-only "*)
        echo "golden-fast: menu:0"
        echo "golden-fast-scope: menu:0 CORE SET — no declared source changed (backstop)" >&2
        exit 0
        ;;
esac
printf '%s\n' "$*" >> "$GATE_JOBS_ARGV"
echo "golden-fast: menu:0"
echo "golden-fast-scope: menu:0 CORE SET — no declared source changed (backstop)" >&2
echo "PASS  menu   (0 px over tolerance, 59s)"
exit 0
SH
export GATE_JOBS_ARGV="$d/jobs.argv"
OUT="$(cd "$d" && GOLDEN_STALE_BOUND=99 GOLDEN_GATE_JOBS=3 GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a parallel gate exits 0 (rc)" "0" "$RC"
contains "the gate says how wide the pool was" "$OUT" "3 worker(s)"
contains "the gate reports why each screen was compared" "$OUT" "why each screen was compared"
contains "a core-set screen says no declared source changed" "$OUT" "CORE SET — no declared source changed"
contains "the capture run receives the requested width" "$(cat "$d/jobs.argv" 2>/dev/null)" "--jobs 3"
: > "$d/jobs.argv"
OUT="$(cd "$d" && GOLDEN_STALE_BOUND=99 GOLDEN_GATE_JOBS=1 GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "jobs=1 exits 0 (serial control)" "0" "$RC"
contains "jobs=1 reaches the capture run as the serial loop" "$(cat "$d/jobs.argv" 2>/dev/null)" "--jobs 1"
contains "jobs=1 is reported as one worker" "$OUT" "1 worker(s)"
unset GATE_JOBS_ARGV

# ── 11. a mistyped width is could-not-audit, not a silent clamp ──────────────

d=$(fixture gate-bad-jobs); as_mainline "$d"; fake_runtime "$d/runtime"
OUT="$(cd "$d" && GOLDEN_GATE_JOBS=0 GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "GOLDEN_GATE_JOBS=0 is refused (rc)" "2" "$RC"
contains "a bad width names the rule" "$OUT" "must be a positive integer"
OUT="$(cd "$d" && GOLDEN_GATE_JOBS=four GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a non-numeric width is refused (rc)" "2" "$RC"

# ── 12. #2617: the map-only split — the map is judged, the pixels are not ─────
#
# The gate used to reach the runtime preflight on a public tree and report COULD NOT
# AUDIT ("no runtime"), which names the wrong missing half: the tree may have a
# perfectly good runtime and no frames. This is the third state, and the anchor report
# (git-only) still runs because the map is present.

d=$(fixture gate-map-only); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "golden-fast: menu:0"
exit 0
SH
OUT="$(cd "$d" && PSP_GOLDEN_RECORD_STATE=map-only GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a map-only tree is not-recorded, not could-not-audit (rc)" "3" "$RC"
contains "the map-only gate says NOT RECORDED HERE" "$OUT" "NOT RECORDED HERE"
contains "it says the map is judgeable" "$OUT" "the map is judgeable"
contains "it names the missing frames" "$OUT" "0 of 2"
contains "the anchor report still ran (the map half)" "$OUT" "the map half of the record: it was judged"
not_contains "map-only is not reported as a missing runtime" "$OUT" "COULD NOT AUDIT the golden pixels"
not_contains "map-only never claims a pass" "$OUT" "golden gate: PASS"
not_contains "map-only never reports a pixel finding" "$OUT" "PIXEL MISMATCH"

# ── 12b. #2617 review: the map half's OWN verdict decides the exit ──────────
#
# "The anchor report was judged" is a claim about check-golden-stale.py's exit, not
# about the record state. With no integration ref it exits 2 and prints COULD NOT
# AUDIT; the gate must not print "was judged" underneath that, and the outcome is
# could-not-audit (2), not not-recorded (3). Measured with the fixture's remote refs
# absent.

d=$(fixture gate-map-only-unjudged); fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "golden-fast: menu:0"
exit 0
SH
OUT="$(cd "$d" && PSP_GOLDEN_RECORD_STATE=map-only GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "a map-only tree whose anchors cannot be judged exits could-not-audit (rc)" "2" "$RC"
contains "the unjudgeable anchor report is named" "$OUT" "COULD NOT AUDIT the golden anchors"
contains "it says the map half was not produced" "$OUT" "was NOT produced"
not_contains "it does not claim the anchor report was judged" "$OUT" "it was judged"
contains "it says the outcome is could-not-audit" "$OUT" "could not audit (exit 2)"

# ── 13. #2617: no map either — neither half is judged ───────────────────────

d=$(fixture gate-absent); as_mainline "$d"; fake_runtime "$d/runtime"
cat > "$d/scripts/golden-fast.sh" <<'SH'
#!/usr/bin/env bash
echo "NOT RECORDED HERE: golden-fast made no assertion"
exit 3
SH
OUT="$(cd "$d" && PSP_GOLDEN_RECORD_STATE=absent GOLDEN_RUNTIME="$d/runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "an absent record is not-recorded (rc)" "3" "$RC"
contains "the absent-record gate says NOT RECORDED HERE" "$OUT" "NOT RECORDED HERE"
contains "it says neither half is judgeable" "$OUT" "neither the map nor frames are judgeable"
not_contains "an absent record is not reported as a missing runtime" "$OUT" "COULD NOT AUDIT the golden pixels"
not_contains "an absent record never claims a pass" "$OUT" "golden gate: PASS"

# ── 14. #2617: docs-only still passes without a record ──────────────────────
# A diff that touches nothing outside docs/ compares zero screens by construction, so
# it needs no frame and must not be refused for want of one. This is the one arm that
# runs the real scoping script, so the exemption is exercised end to end. Keep the
# docs edit uncommitted so the build number is unchanged (#2567).

d=$(fixture gate-docs-only-no-record)
cp "$ROOT/scripts/golden-fast.sh" "$d/scripts/"
commit "$d" "fixture carries the scoping script"
as_mainline "$d"
printf 'more docs\n' >> "$d/docs/notes.md"
OUT="$(cd "$d" && PSP_GOLDEN_RECORD_STATE=map-only GOLDEN_RUNTIME="$d/no-such-runtime" bash scripts/golden-gate.sh 2>&1)"; RC=$?
check "docs-only with no record still exits 0 (nothing to compare)" "0" "$RC"
contains "docs-only with no record says NOTHING TO COMPARE" "$OUT" "NOTHING TO COMPARE"
not_contains "docs-only with no record is not refused" "$OUT" "NOT RECORDED HERE"

echo
if [ "$fail" -gt 0 ]; then
    echo "check-golden-gate-selftest: $fail failed, $pass passed"
    exit 1
fi
echo "check-golden-gate-selftest: $pass passed, 0 failed"
exit 0
