#!/usr/bin/env bash
# check_golden_update_batch.sh — golden-update uses the one-boot batch lane (#3041)
#
# A synthetic repo and a stub harness, no emulator and no licensed runtime.
# Pins the behaviours that make the batch refresh equivalent to the per-screen one:
#
#   1. record + verify request every screen in one boot per pass, and write each
#      anchor through the no-boot `--captured ... --update-golden` path
#   2. a rejected screen restores only that screen's raw/png and provenance entry
#   3. --no-verify skips the second boot
#   4. a batch capture that cannot run falls back to the per-screen lane instead
#      of reporting a verdict
#   5. --no-batch / single-screen and --print-only name the lane
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
UPDATE="$ROOT/scripts/golden-update.sh"
RECORD="$ROOT/scripts/lib/golden-record.sh"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/golden-update-batch-test.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf '  FAIL: %s\n' "$1"; }
contains() {
    case "$2" in
        *"$3"*) ok "$1" ;;
        *) bad "$1 — output did not contain '$3': $2" ;;
    esac
}

for f in "$UPDATE" "$RECORD"; do
    [ -f "$f" ] || { echo "FATAL: missing $f" >&2; exit 2; }
done

fixture() {
    local d="$WORK/$1"
    mkdir -p "$d/scripts/lib" "$d/tests/integration/golden/artifacts" "$d/runtime" "$d/build"
    cp "$UPDATE" "$d/scripts/golden-update.sh"
    cp "$RECORD" "$d/scripts/lib/golden-record.sh"
    : > "$d/runtime/Balatro.exe"

    cat > "$d/Makefile" <<'MK'
GOLDEN_ALL_SCREENS ?= menu:0 shop:3 title:4
GOLDEN_RUNTIME ?= $(PSP_GAME_DIR)

EBOOT.PBP:
	@printf 'batch frame_batch_%%02d.raw marker' > EBOOT.PBP

deploy:
	@true

golden-record:
	@set -e; for pair in $(GOLDEN_SCREENS); do \
	  s="$${pair%%:*}"; n="$${pair#*:}"; \
	  bash tests/integration/ppsspp_headless_smoke.sh \
	    --screen "$$s" --screen-num "$$n" --update-golden; \
	done

golden-test:
	@set -e; for pair in $(GOLDEN_SCREENS); do \
	  s="$${pair%%:*}"; n="$${pair#*:}"; \
	  bash tests/integration/ppsspp_headless_smoke.sh \
	    --screen "$$s" --screen-num "$$n" --mismatch-exit 1; \
	done
MK

    cat > "$d/tests/integration/golden/golden.json" <<'JSON'
{
  "screens": {
    "menu": {"sha256": "old", "game_build": "v1", "sources": []},
    "shop": {"sha256": "old", "game_build": "v1", "sources": []},
    "title": {"sha256": "old", "game_build": "v1", "sources": []}
  }
}
JSON
    local s
    for s in menu shop title; do
        printf 'old:%s' "$s" > "$d/tests/integration/golden/${s}_frame_120.raw"
        printf 'old-png:%s' "$s" > "$d/tests/integration/golden/${s}_frame_120.png"
    done

    cat > "$d/tests/integration/ppsspp_headless_smoke.sh" <<'STUB'
#!/usr/bin/env bash
# Stub harness for the golden-update batch selftest. Records every call in
# build/harness-calls.log and simulates batch/single capture + compare.
set -u
mkdir -p build
LOG="build/harness-calls.log"
printf '%s\n' "$*" >> "$LOG"

BATCH_SCREENS=""
BATCH_OUT=""
CAPTURED=""
SCREEN=""
SLOT=""
UPDATE=0
while [ $# -gt 0 ]; do
    case "$1" in
        --batch-screens) BATCH_SCREENS="$2"; shift 2 ;;
        --batch-out) BATCH_OUT="$2"; shift 2 ;;
        --captured) CAPTURED="$2"; shift 2 ;;
        --screen) SCREEN="$2"; shift 2 ;;
        --screen-num) SLOT="$2"; shift 2 ;;
        --update-golden) UPDATE=1; shift ;;
        --eboot | --runtime | --ppsspp | --home | --timeout) shift 2 ;;
        *) shift ;;
    esac
done

GOLDEN="tests/integration/golden/${SCREEN}_frame_120.raw"
write_record() {
    cp -f "$1" "$GOLDEN"
    printf 'png:%s' "$(cat "$1")" > "${GOLDEN%.raw}.png"
    python3 - "$GOLDEN" "$(dirname "$GOLDEN")/golden.json" "$SCREEN" <<'PY'
import hashlib, json, sys
gold, meta, screen = sys.argv[1:]
doc = json.load(open(meta))
sha = hashlib.sha256(open(gold, "rb").read()).hexdigest()
rec = doc.setdefault("screens", {}).setdefault(screen, {})
rec["sha256"] = sha
rec["game_build"] = "v-stub"
with open(meta, "w") as fh:
    json.dump(doc, fh, indent=2, ensure_ascii=False)
    fh.write("\n")
PY
}

if [ -n "$BATCH_SCREENS" ]; then
    mkdir -p "$BATCH_OUT"
    n=$(cat build/stub-batch-count 2>/dev/null || echo 0)
    n=$((n + 1))
    echo "$n" > build/stub-batch-count
    if [ "${BATCH_FAIL_NTH:-0}" = "$n" ]; then
        echo "HARNESS FAIL: batch capture did not produce every frame within 300s" >&2
        exit 2
    fi
    for pair in $BATCH_SCREENS; do
        name="${pair%%:*}"
        slot="${pair#*:}"
        if [ "$n" -eq 1 ]; then
            printf 'batch:%s:v1:%s' "$name" "$slot" > "$BATCH_OUT/$name.raw"
        elif [ "${DISAGREE_SCREEN:-}" = "$name" ]; then
            printf 'batch:%s:verify-disagrees:%s' "$name" "$slot" > "$BATCH_OUT/$name.raw"
        else
            cp -f "tests/integration/golden/${name}_frame_120.raw" "$BATCH_OUT/$name.raw"
        fi
    done
    echo "BATCH CAPTURE OK: batch stub"
    exit 0
fi

if [ -n "$CAPTURED" ]; then
    [ -f "$CAPTURED" ] || { echo "HARNESS FAIL: --captured file not found: $CAPTURED" >&2; exit 2; }
    if [ "$UPDATE" = 1 ]; then
        write_record "$CAPTURED"
        exit 0
    fi
    if [ "${VERIFY_ERROR_SCREEN:-}" = "$SCREEN" ]; then
        echo "HARNESS FAIL: simulated verify harness error" >&2
        exit 2
    fi
    mkdir -p tests/integration/golden/artifacts
    if cmp -s "$CAPTURED" "$GOLDEN"; then
        printf '{"pixels_over_tolerance": 0, "max_channel_diff_any_pixel": 0}\n' \
            > "tests/integration/golden/artifacts/compare_${SCREEN}.json"
        exit 0
    fi
    printf '{"pixels_over_tolerance": 4004, "max_channel_diff_any_pixel": 255}\n' \
        > "tests/integration/golden/artifacts/compare_${SCREEN}.json"
    echo "GOLDEN MISMATCH [$SCREEN]: captured frame differs from $GOLDEN" >&2
    exit 1
fi

if [ "$UPDATE" = 1 ]; then
    tmp="build/single-${SCREEN}.raw"
    printf 'single:%s:%s' "$SCREEN" "${SINGLE_GEN:-v1}" > "$tmp"
    write_record "$tmp"
    exit 0
fi

mkdir -p tests/integration/golden/artifacts
if printf 'single:%s:%s' "$SCREEN" "${SINGLE_GEN:-v1}" | cmp -s - "$GOLDEN"; then
    printf '{"pixels_over_tolerance": 0, "max_channel_diff_any_pixel": 0}\n' \
        > "tests/integration/golden/artifacts/compare_${SCREEN}.json"
    exit 0
fi
printf '{"pixels_over_tolerance": 4004, "max_channel_diff_any_pixel": 255}\n' \
    > "tests/integration/golden/artifacts/compare_${SCREEN}.json"
echo "GOLDEN MISMATCH [$SCREEN]: captured frame differs from $GOLDEN" >&2
exit 1
STUB
    chmod +x "$d/tests/integration/ppsspp_headless_smoke.sh"
    printf '%s' "$d"
}

run_update() { # <fixture-dir> [env assignments...] -- <update args...>
    local d="$1"; shift
    local envs=()
    while [ $# -gt 0 ] && [ "$1" != "--" ]; do envs+=("$1"); shift; done
    [ "${1:-}" = "--" ] && shift
    (cd "$d" && env GOLDEN_RUNTIME="$d/runtime" "${envs[@]}" \
        bash scripts/golden-update.sh "$@" 2>&1)
}

count_calls() { # <dir> <grep-pattern>
    local log="$1/build/harness-calls.log"
    [ -f "$log" ] || { echo 0; return; }
    grep -c -- "$2" "$log" || true
}

json_sha() { # <dir> <screen>
    python3 - "$1/tests/integration/golden/golden.json" "$2" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
print((doc.get("screens", {}).get(sys.argv[2]) or {}).get("sha256", ""))
PY
}

sha_file() { python3 -c 'import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$1"; }

# ── 1. batch record + verify: one boot per pass, no-boot writer per screen ──
d=$(fixture batch-basic)
OUT=$(run_update "$d" -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 0 ]; then ok "batch record + verify exits 0"; else bad "batch record + verify exits $RC: $OUT"; fi
n_batch=$(count_calls "$d" '--batch-screens')
n_update=$(count_calls "$d" '--update-golden')
if [ "$n_batch" = "2" ]; then ok "record and verify each captured the set in one boot"; else bad "expected 2 batch captures, got $n_batch"; fi
if [ "$n_update" = "2" ] && ! grep -q -- '--update-golden.*--batch-screens\|--batch-screens.*--update-golden' "$d/build/harness-calls.log"; then
    ok "each screen was written through the no-boot --captured writer"
else
    bad "expected 2 no-boot writer calls, got $n_update"
fi
n_writer_captured=$(grep -c -e '--captured .*--update-golden' "$d/build/harness-calls.log" || true)
if [ "$n_writer_captured" = "2" ]; then
    ok "the writer calls carry --captured and --update-golden"
else
    bad "expected 2 --captured --update-golden calls, got $n_writer_captured"
fi
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "batch:menu:v1:0" ] && \
   [ "$(cat "$d/tests/integration/golden/shop_frame_120.raw")" = "batch:shop:v1:3" ]; then
    ok "both captured frames were written into their anchors"
else
    bad "batch frames were not written to the anchors"
fi
if [ "$(json_sha "$d" menu)" = "$(sha_file "$d/tests/integration/golden/menu_frame_120.raw")" ] && \
   [ "$(json_sha "$d" shop)" = "$(sha_file "$d/tests/integration/golden/shop_frame_120.raw")" ]; then
    ok "golden.json provenance follows both new anchors"
else
    bad "golden.json provenance was not synced for batch records"
fi
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.png")" = "png:batch:menu:v1:0" ]; then
    ok "preview PNG was refreshed by the shared writer"
else
    bad "preview PNG was not refreshed"
fi
contains "output reports each recorded screen" "$OUT" "RECORDED menu"

# ── 2. a rejected screen restores only its own anchor and provenance ────────
d=$(fixture reject-one)
OUT=$(run_update "$d" DISAGREE_SCREEN=shop -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 1 ]; then ok "a verify disagreement exits 1"; else bad "disagreement should exit 1, got $RC: $OUT"; fi
contains "the rejected screen is named" "$OUT" "REJECTED shop"
contains "the other screen stays recorded" "$OUT" "RECORDED menu"
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "batch:menu:v1:0" ] && \
   [ "$(cat "$d/tests/integration/golden/shop_frame_120.raw")" = "old:shop" ] && \
   [ "$(cat "$d/tests/integration/golden/shop_frame_120.png")" = "old-png:shop" ]; then
    ok "rejection restores only the rejected screen's raw and png"
else
    bad "rejection restore touched the wrong screens or left the bad anchor"
fi
if [ "$(json_sha "$d" shop)" = "old" ] && \
   [ "$(json_sha "$d" menu)" = "$(sha_file "$d/tests/integration/golden/menu_frame_120.raw")" ]; then
    ok "golden.json restores only the rejected screen's entry"
else
    bad "golden.json was not restored per screen"
fi

# ── 2b. a verify harness error is could-not-run, not a rejected verdict ─────
d=$(fixture verify-error)
OUT=$(run_update "$d" VERIFY_ERROR_SCREEN=shop -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 2 ]; then ok "a verify harness error exits 2 (could not run)"; else bad "verify harness error exits $RC, expected 2: $OUT"; fi
contains "the verify harness error is reported as CANNOT RUN" "$OUT" "CANNOT RUN shop"
if [ "$(cat "$d/tests/integration/golden/shop_frame_120.raw")" = "old:shop" ] && \
   [ "$(json_sha "$d" shop)" = "old" ] && \
   [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "batch:menu:v1:0" ]; then
    ok "a verify harness error restores the affected anchor and keeps the other"
else
    bad "a verify harness error did not restore the affected anchor correctly"
fi

# ── 2c. rejecting a screen that had no prior anchor removes the new files ───
d=$(fixture reject-no-prior)
python3 - "$d/tests/integration/golden/golden.json" <<'PY'
import json, sys
p = sys.argv[1]
doc = json.load(open(p))
doc["screens"].pop("shop", None)
json.dump(doc, open(p, "w"), indent=2)
PY
rm -f "$d/tests/integration/golden/shop_frame_120.raw" "$d/tests/integration/golden/shop_frame_120.png"
OUT=$(run_update "$d" DISAGREE_SCREEN=shop -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 1 ] && [ ! -f "$d/tests/integration/golden/shop_frame_120.raw" ] && \
   [ ! -f "$d/tests/integration/golden/shop_frame_120.png" ]; then
    ok "rejection removes a newly created anchor when no previous one existed"
else
    bad "rejection left a new anchor for a screen with no prior anchor (rc=$RC)"
fi
if ! python3 - "$d/tests/integration/golden/golden.json" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
assert "shop" not in doc.get("screens", {}), doc.get("screens", {}).keys()
PY
then bad "rejection left a provenance entry for a screen with no prior anchor"; else ok "rejection removes the provenance entry when none existed"; fi

# ── 3. --no-verify records the set in one boot and does not verify ──────────
d=$(fixture no-verify)
OUT=$(run_update "$d" -- --screens "menu:0 shop:3" --no-verify); RC=$?
if [ "$RC" -eq 0 ]; then ok "--no-verify exits 0"; else bad "--no-verify exits $RC: $OUT"; fi
n_batch=$(count_calls "$d" '--batch-screens')
n_cmp=$(count_calls "$d" '--require-runtime')
if [ "$n_batch" = "1" ] && [ "$n_cmp" = "0" ]; then
    ok "--no-verify skips the verification boot"
else
    bad "--no-verify used $n_batch batch captures and $n_cmp compare calls (expected 1 and 0)"
fi
contains "--no-verify reports unverified records" "$OUT" "RECORDED menu (not verified: --no-verify)"

# ── 4. a batch capture that cannot run falls back to per-screen boots ───────
d=$(fixture batch-fail-record)
OUT=$(run_update "$d" BATCH_FAIL_NTH=1 -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 0 ]; then ok "batch failure falls back and exits 0"; else bad "fallback exits $RC: $OUT"; fi
n_batch=$(count_calls "$d" '--batch-screens')
n_single_update=$(grep -e '--screen ' "$d/build/harness-calls.log" | grep -c -- '--update-golden' || true)
if [ "$n_batch" = "1" ] && [ "$n_single_update" = "2" ]; then
    ok "fallback runs the per-screen record lane for every screen"
else
    bad "fallback saw $n_batch batch and $n_single_update single record calls (expected 1 and 2)"
fi
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "single:menu:v1" ] && \
   [ "$(cat "$d/tests/integration/golden/shop_frame_120.raw")" = "single:shop:v1" ]; then
    ok "fallback anchors come from the per-screen captures"
else
    bad "fallback did not write the per-screen captures"
fi

# ── 5. a verify batch failure restores and falls back instead of keeping unverified anchors
d=$(fixture batch-fail-verify)
OUT=$(run_update "$d" BATCH_FAIL_NTH=2 -- --screens "menu:0 shop:3"); RC=$?
if [ "$RC" -eq 0 ]; then ok "verify-batch failure falls back and exits 0"; else bad "verify-batch fallback exits $RC: $OUT"; fi
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "single:menu:v1" ]; then
    ok "verify-batch failure replaces unverified anchors via the per-screen lane"
else
    bad "verify-batch failure left the unverified batch anchor"
fi

# ── 6. --no-batch forces the per-screen lane ─────────────────────────────────
d=$(fixture no-batch)
OUT=$(run_update "$d" -- --screens "menu:0 shop:3" --no-batch); RC=$?
if [ "$RC" -eq 0 ]; then ok "--no-batch exits 0"; else bad "--no-batch exits $RC: $OUT"; fi
n_batch=$(count_calls "$d" '--batch-screens')
if [ "$n_batch" = "0" ]; then ok "--no-batch makes no batch capture call"; else bad "--no-batch still made $n_batch batch calls"; fi
if [ "$(cat "$d/tests/integration/golden/menu_frame_120.raw")" = "single:menu:v1" ]; then
    ok "--no-batch records through the per-screen lane"
else
    bad "--no-batch did not use the per-screen lane"
fi

# ── 7. --print-only names the lane; a single screen is per-screen ────────────
d=$(fixture print-lane)
OUT=$(run_update "$d" -- --screens "menu:0 shop:3" --print-only); RC=$?
if [ "$RC" -eq 0 ]; then ok "batch --print-only exits 0"; else bad "batch --print-only exits $RC: $OUT"; fi
contains "--print-only names the batch lane" "$OUT" "capture lane: batch"
OUT=$(run_update "$d" -- --screens "menu:0 shop:3" --no-batch --print-only); RC=$?
contains "--print-only names the per-screen lane for --no-batch" "$OUT" "capture lane: per-screen"
OUT=$(run_update "$d" -- --screens "menu:0" --print-only); RC=$?
contains "a single screen stays per-screen" "$OUT" "capture lane: per-screen"
if [ ! -f "$d/build/harness-calls.log" ]; then ok "--print-only captures nothing"; else bad "--print-only invoked the harness"; fi

# ── 7b. the harness binary/timeout overrides reach the batch capture ─────────
d=$(fixture ppsspp-override)
OUT=$(run_update "$d" GOLDEN_PPSSPP=/opt/fake/ppsspp GOLDEN_TIMEOUT=42 -- --screens "menu:0 shop:3" --no-verify); RC=$?
if [ "$RC" -eq 0 ]; then ok "override run exits 0"; else bad "override run exits $RC: $OUT"; fi
if grep -q -- '--ppsspp /opt/fake/ppsspp' "$d/build/harness-calls.log" && \
   grep -q -- '--timeout 42' "$d/build/harness-calls.log"; then
    ok "GOLDEN_PPSSPP and GOLDEN_TIMEOUT reach the batch harness"
else
    bad "batch harness did not receive the GOLDEN_PPSSPP/GOLDEN_TIMEOUT overrides"
fi

# ── 8. usage/help advertises the batch controls ──────────────────────────────
OUT=$(cd "$ROOT" && bash scripts/golden-update.sh --help 2>&1); RC=$?
if [ "$RC" -eq 0 ]; then ok "--help exits 0"; else bad "--help exits $RC"; fi
contains "--help documents --no-batch" "$OUT" "--no-batch"
contains "--help says batch is the default lane" "$OUT" "one-boot"
OUT=$(cd "$ROOT" && bash scripts/golden-update.sh --bogus 2>&1); RC=$?
if [ "$RC" -eq 2 ]; then ok "an unknown option exits 2"; else bad "unknown option exits $RC"; fi
contains "usage names --no-batch" "$OUT" "--no-batch"

printf '\ngolden-update-batch: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
