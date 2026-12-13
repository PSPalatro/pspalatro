#!/usr/bin/env bash
# check_check_phase_pool_selftest.sh — prove the check-phase pool keeps its
# verdicts AND its output order (#2418).
#
# WHY THIS EXISTS
#
# run_check_phase.sh runs the ~54 `check-*` prerequisites of `run` in a bounded
# worker pool. Two properties are the whole point, and neither is visible from a
# green run of the real tree:
#
#   1. ORDER. Under a pool the checks finish in whatever order the workers happen
#      to finish. The phase's output must still be replayed in the order the
#      targets were given, or the check phase stops being comparable to the
#      serial prerequisite order it replaced — and two runs of the same tree
#      print different bytes.
#   2. VERDICT. A failing check must fail the phase. A pool that ran everything
#      but reported the last worker's status would read green over a failure.
#
# The real tree cannot show either (its checks all pass, and on a fast host they
# may finish in order anyway), so this drives the shipped script against a
# throwaway Makefile whose targets sleep to force overlap, print in a known
# order, and can fail on demand.
#
# Usage: check_check_phase_pool_selftest.sh   # default: the pool beside this file

set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
POOL="$HERE/run_check_phase.sh"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/check-pool-selftest.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

fails=0

# A fake tests/unit Makefile: the recipes sleep so a bounded pool actually
# overlaps them, and each prints a line unique to its target. check-fail exits
# non-zero so the verdict path can be driven.
cat > "$WORK/Makefile" <<'MK'
check-alpha:
	@echo "alpha ran"; sleep 0.3
check-beta:
	@echo "beta ran"; sleep 0.3
check-gamma:
	@echo "gamma ran"; sleep 0.3
check-fail:
	@echo "fail ran"; sleep 0.1; exit 1
check-hang:
	@echo "hang started"; sleep 60
MK

# #2617's public-CI mode needs two things the shared fixture above cannot show: a check
# that is excluded on a map-only tree (the fixtures SELFTEST), and a check that judges the
# map and FAILS when the map is broken (the real checker, run against a deliberately
# broken fixture map). The broken map is a one-screen record whose declared source names
# nothing, so the check exits 1 on the map fact — no frames, no runtime, no git history.
MAPFIX="$WORK/mapfix"
mkdir -p "$MAPFIX/tests/integration/golden" "$MAPFIX/tests/unit"
cp "$HERE/check_golden_fixtures.py" "$MAPFIX/tests/unit/"
cat > "$MAPFIX/tests/integration/golden/golden.json" <<'JSON'
{"frame_index": 120, "rng_seed": 1, "tolerance": {}, "ppsspp": {},
 "screens": {"menu": {"subject": "menu", "sha256": "00",
                      "game_build": "v0.14.2-1959-gba180996",
                      "sources": ["src/does-not-exist.c"]}},
 "shared_infra": [], "no_frame": []}
JSON
cat >> "$WORK/Makefile" <<MK

check-golden-fixtures-selftest:
	@echo "fixtures selftest ran"
check-golden-fixtures:
	@python3 "$MAPFIX/tests/unit/check_golden_fixtures.py"
MK

# $1 = label, $2 = expected rc, then the pool argv.
#
# STDOUT only. The determinism cases below compare this byte-for-byte, and the
# replay is a stdout contract (#2418) — progress is stderr by design (#2575), so
# folding stderr in here would make the comparison depend on whether the person
# running the suite had PSP_LATRO_CHECK_PROGRESS=1 exported. That is exactly how
# this selftest failed the first time it ran inside the pool. Stderr is captured
# separately for the one case that asserts it.
run_pool() {
    local label="$1" want_rc="$2"; shift 2
    OUT="$(bash "$POOL" --dir "$WORK" "$@" 2>"$WORK/stderr")"
    RC=$?
    if [ "$RC" -ne "$want_rc" ]; then
        printf 'FAIL: %s — expected rc %s, got %s\n%s\n' "$label" "$want_rc" "$RC" "$OUT"
        fails=$((fails + 1))
        return 1
    fi
    return 0
}

# 1. Order is preserved under a pool wider than the target count. Three targets,
#    three workers: they all run at once, so completion order is not the input
#    order — the replay must restore it.
if run_pool "parallel keeps input order" 0 --jobs 3 check-alpha check-beta check-gamma; then
    if [ "$OUT" != "$(printf 'alpha ran\nbeta ran\ngamma ran')" ]; then
        printf 'FAIL: parallel output is not in input order:\n%s\n' "$OUT"
        fails=$((fails + 1))
    else
        printf 'PASS: parallel keeps input order (3 workers, 3 targets)\n'
    fi
fi

# 2. Determinism: the same invocation twice is byte-identical. A pool that leaked
#    completion order would differ between runs on a busy host. The guard on
#    FIRST matters: without it two identical FAILURES (a missing pool script)
#    would read as "deterministic".
FIRST="$(bash "$POOL" --dir "$WORK" --jobs 3 check-alpha check-beta check-gamma 2>/dev/null)"
SECOND="$(bash "$POOL" --dir "$WORK" --jobs 3 check-alpha check-beta check-gamma 2>/dev/null)"
case "$FIRST" in
    *"alpha ran"*) ;;
    *) printf 'FAIL: the pool did not run the targets:\n%s\n' "$FIRST"; fails=$((fails + 1)) ;;
esac
if [ "$FIRST" != "$SECOND" ]; then
    printf 'FAIL: two parallel runs differ — output is not deterministic:\n--- run 1 ---\n%s\n--- run 2 ---\n%s\n' \
        "$FIRST" "$SECOND"
    fails=$((fails + 1))
else
    printf 'PASS: two parallel runs are byte-identical\n'
fi

# 3. Serial and parallel produce the same bytes. This is the oracle: the pool is
#    only allowed to change the wall clock, never the output.
SERIAL="$(bash "$POOL" --dir "$WORK" --jobs 1 check-alpha check-beta check-gamma 2>/dev/null)"
if [ "$SERIAL" != "$FIRST" ]; then
    printf 'FAIL: serial and parallel output differ:\n--- serial ---\n%s\n--- parallel ---\n%s\n' \
        "$SERIAL" "$FIRST"
    fails=$((fails + 1))
else
    printf 'PASS: serial and parallel output are byte-identical\n'
fi

# 4. A failing check fails the phase, and the other checks still run (so one
#    failure does not hide the rest), with the replay still in input order.
if run_pool "a failing check fails the phase" 1 --jobs 3 check-alpha check-fail check-beta; then
    case "$OUT" in
        *"fail ran"*"FAILED"*"check-fail"*) ;;
        *) printf 'FAIL: failure not reported with the target named:\n%s\n' "$OUT"; fails=$((fails + 1)) ;;
    esac
    # Order: alpha, fail, beta — all three ran, and alpha precedes beta.
    A="$(printf '%s\n' "$OUT" | grep -n 'alpha ran' | cut -d: -f1)"
    B="$(printf '%s\n' "$OUT" | grep -n 'beta ran' | cut -d: -f1)"
    if [ -z "$A" ] || [ -z "$B" ] || [ "$A" -ge "$B" ]; then
        printf 'FAIL: checks after the failure did not replay in order:\n%s\n' "$OUT"
        fails=$((fails + 1))
    else
        printf 'PASS: a failing check fails the phase; the rest still run in order\n'
    fi
fi

# 4b. A check that cannot assert in this tree is excluded by name, exits the phase 3,
#     and is never called FAILED (#2617). A tree missing the thing a check reads must
#     not read as a broken tree — and must not read as a pass. Driven through the
#     lib's state seam so the committed frames are not moved.
#
#     The target is the fixtures SELFTEST: since #2617's map-only split, the fixture
#     checker itself judges the map where no frame exists, so it is no longer the
#     example of a check that cannot run. The selftest still needs the frames.
OUT="$(PSP_GOLDEN_RECORD_STATE=map-only bash "$POOL" --dir "$WORK" --jobs 2 \
    check-alpha check-golden-fixtures-selftest check-beta 2>"$WORK/stderr")"
RC=$?
if [ "$RC" -ne 3 ]; then
    printf 'FAIL: a not-recorded check should exit 3, got %s:\n%s\n' "$RC" "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'NOT RECORDED check-golden-fixtures-selftest'; then
    printf 'FAIL: the not-recorded check was not named:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif printf '%s\n' "$OUT" | grep -q 'FAILED check-golden-fixtures-selftest'; then
    printf 'FAIL: a not-recorded check was reported as FAILED:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'alpha ran' || ! printf '%s\n' "$OUT" | grep -q 'beta ran'; then
    printf 'FAIL: excluding one check stopped the others:\n%s\n' "$OUT"
    fails=$((fails + 1))
else
    printf 'PASS: an unrecorded check is excluded by name, exits the phase 3, and is not FAILED\n'
fi

# 4c. The public-CI mode (#2617), both directions.
#
# A fork's PR runs a map-only tree. Without a mode the pool exits 3, so the PR is red for
# a tree shape the contributor did not choose. --public-ci must therefore:
#   (i)  pass a map-only tree AND name the exclusion — 'Pixels: NOT RECORDED …' on stdout;
#   (ii) still fail on a finding — here the REAL check judging a deliberately broken map
#        (a declared source that names nothing), with the exclusion also present, so the
#        exclusion cannot mask it;
#   (iii) not waive an ABSENT map — that is a tree that lost the map, not the public shape.
if OUT="$(PSP_GOLDEN_RECORD_STATE=map-only bash "$POOL" --dir "$WORK" --jobs 2 --public-ci \
        check-alpha check-golden-fixtures-selftest check-beta 2>"$WORK/stderr")"; then
    RC=0
else
    RC=$?
fi
if [ "$RC" -ne 0 ]; then
    printf 'FAIL: a map-only tree in public-ci mode should exit 0, got %s:\n%s\n' "$RC" "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'Pixels: NOT RECORDED — no licensed copy in CI'; then
    printf 'FAIL: public-ci passed without naming the pixel exclusion:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'NOT RECORDED check-golden-fixtures-selftest'; then
    printf 'FAIL: public-ci did not name the excluded check:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'alpha ran' || ! printf '%s\n' "$OUT" | grep -q 'beta ran'; then
    printf 'FAIL: public-ci stopped the checks that could run:\n%s\n' "$OUT"
    fails=$((fails + 1))
else
    printf 'PASS: public-ci passes a map-only tree and names the pixel exclusion\n'
fi

if OUT="$(PSP_GOLDEN_RECORD_STATE=map-only bash "$POOL" --dir "$WORK" --jobs 2 --public-ci \
        check-alpha check-golden-fixtures check-golden-fixtures-selftest 2>"$WORK/stderr")"; then
    RC=0
else
    RC=$?
fi
if [ "$RC" -ne 1 ]; then
    printf 'FAIL: a broken map must still exit 1 in public-ci mode, got %s:\n%s\n' "$RC" "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'FAILED check-golden-fixtures'; then
    printf 'FAIL: the broken map was not reported as FAILED:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'does-not-exist.c'; then
    printf 'FAIL: the failure did not name the map fact that broke:\n%s\n' "$OUT"
    fails=$((fails + 1))
elif ! printf '%s\n' "$OUT" | grep -q 'Pixels: NOT RECORDED — no licensed copy in CI'; then
    printf 'FAIL: the exclusion was not named alongside the failure:\n%s\n' "$OUT"
    fails=$((fails + 1))
else
    printf 'PASS: public-ci does not turn a broken map into a pass\n'
fi

if OUT="$(PSP_GOLDEN_RECORD_STATE=absent bash "$POOL" --dir "$WORK" --jobs 2 --public-ci \
        check-alpha check-golden-fixtures-selftest 2>"$WORK/stderr")"; then
    RC=0
else
    RC=$?
fi
if [ "$RC" -ne 3 ]; then
    printf 'FAIL: an absent map must still exit 3 in public-ci mode, got %s:\n%s\n' "$RC" "$OUT"
    fails=$((fails + 1))
elif printf '%s\n' "$OUT" | grep -q 'Pixels: NOT RECORDED'; then
    printf 'FAIL: an absent map was reported as the pixel exclusion:\n%s\n' "$OUT"
    fails=$((fails + 1))
else
    printf 'PASS: public-ci does not waive an absent map\n'
fi

# 5. An empty target list is a no-op, not a crash (a tree with no checks).
if run_pool "an empty list is a no-op" 0 --jobs 4; then
    if [ -n "$OUT" ]; then
        printf 'FAIL: empty list produced output:\n%s\n' "$OUT"
        fails=$((fails + 1))
    else
        printf 'PASS: an empty target list is a silent no-op\n'
    fi
fi

# 6. A hung check is killed at the cap, named as a TIMEOUT, and does not stall the
#    rest (#2575). The hang is deliberately the FIRST target with --jobs 2: the
#    pool reaps FIFO, so before the cap existed this blocked on slot 0 and never
#    launched check-beta at all. That is the "some rows, then nothing" stall —
#    asserting only "it eventually failed" would not catch it, so beta must run.
if run_pool "a hung check is capped" 1 --jobs 2 --timeout 1 check-hang check-alpha check-beta; then
    case "$OUT" in
        *"TIMED OUT"*"check-hang"*) ;;
        *) printf 'FAIL: the timeout was not reported against the hanging target:\n%s\n' "$OUT"; fails=$((fails + 1)) ;;
    esac
    case "$OUT" in
        *"beta ran"*) ;;
        *) printf 'FAIL: a hang in slot 0 stopped later targets from launching:\n%s\n' "$OUT"; fails=$((fails + 1)) ;;
    esac
    case "$OUT" in
        *"hang started"*"TIMED OUT"*) ;;
        *) printf 'FAIL: the hang ran but its output was not replayed before the verdict:\n%s\n' "$OUT"; fails=$((fails + 1)) ;;
    esac
    printf 'PASS: a hung check is killed at the cap, named, and later targets still run\n'
fi

# 7. Progress is a stderr signal and nothing else (#2575). Asking for it must not
#    change one byte of stdout — the replay is the contract (#2418) — and it must
#    actually appear, or the flag is decorative.
PLAIN_OUT="$(bash "$POOL" --dir "$WORK" --jobs 2 check-alpha check-beta 2>/dev/null)"
PROGRESS_OUT="$(PSP_LATRO_CHECK_PROGRESS=1 bash "$POOL" --dir "$WORK" --jobs 2 check-alpha check-beta 2>/dev/null)"
PROGRESS_ERR="$(PSP_LATRO_CHECK_PROGRESS=1 bash "$POOL" --dir "$WORK" --jobs 2 check-alpha check-beta 2>&1 >/dev/null)"
if [ "$PLAIN_OUT" != "$PROGRESS_OUT" ]; then
    printf 'FAIL: progress changed stdout — the replay is not byte-identical:\n--- plain ---\n%s\n--- progress ---\n%s\n' \
        "$PLAIN_OUT" "$PROGRESS_OUT"
    fails=$((fails + 1))
elif ! printf '%s' "$PROGRESS_ERR" | grep -q 'check-phase: start'; then
    printf 'FAIL: PSP_LATRO_CHECK_PROGRESS=1 produced no progress on stderr:\n%s\n' "$PROGRESS_ERR"
    fails=$((fails + 1))
else
    printf 'PASS: progress goes to stderr; stdout is unchanged\n'
fi

if [ "$fails" -ne 0 ]; then
    printf 'check-check-phase-pool-selftest: %d case(s) failed\n' "$fails"
    exit 1
fi
printf 'check-check-phase-pool-selftest: all cases behave\n'
