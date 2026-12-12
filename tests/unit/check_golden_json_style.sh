#!/usr/bin/env bash
# check_golden_json_style.sh — #1440
#
# `make golden-update` writes tests/integration/golden/golden.json. That file
# lives under tests/, which is inside the repo's style pathspec
# (`git clang-format --diff -- src/ tests/ ':!src/generated'`), and clang-format
# formats a JSON document as one whole file. The writer's own
# `json.dump(..., indent=2)` output is not clang-format's JSON style and cannot
# be reproduced by hand: clang-format additionally breaks long string values
# onto their own line (measured on this fixture: the writer emits 3,738 B
# against clang-format's 3,932 B). So a capture used to leave the tree dirty
# against the style check until someone reformatted the file by hand.
#
# The update path now runs clang-format over the file it just wrote. This test
# pins both halves of that contract:
#   1. the committed fixture is style-clean, and
#   2. formatting the writer's own serialisation reproduces the committed bytes.
# It also pins the call site, so reverting the fix fails here rather than
# surfacing as unexplained churn in someone else's commit.
#
# clang-format absent -> SKIP, and check 1 is enforced only under CI's pinned
# version (read from .github/workflows/ci.yml). A different formatter is not the
# authority on what the Code Style job accepts — CI's Unit Tests job installs no
# clang-format of its own, so a runner binary that is not the pin would fail this
# suite for a reason the lane cannot control. scripts/pre-commit-checks.sh
# already warns about local-versus-pin drift, so this test does not repeat it.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
FIXTURE="$REPO_ROOT/tests/integration/golden/golden.json"
HARNESS="$REPO_ROOT/tests/integration/ppsspp_headless_smoke.sh"

fails=0
pass() { echo "  PASS: $*"; }
fail() { echo "  FAIL: $*"; fails=$((fails + 1)); }

if ! command -v clang-format >/dev/null 2>&1; then
    echo "SKIP: clang-format not on PATH (the repo's style check requires it too)"
    exit 0
fi

if [ ! -f "$FIXTURE" ]; then
    # #2617 prototype: this check judges the map only, so it keeps passing on a
    # map-only tree. "Absent" means there is nothing to judge, not that the map is bad.
    . "$REPO_ROOT/scripts/lib/golden-record.sh"
    golden_record_report "check-golden-json-style"
    exit "$GOLDEN_NOT_RECORDED_RC"
fi

# 1. The committed fixture must be style-clean — this is what CI's Code Style
#    job checks, on the same file, at its pinned clang-format version. Enforced
#    only under that pin; any other formatter reports NOTE and moves on.
PIN="$(sed -n 's/^[[:space:]]*CLANG_FORMAT_VERSION:[[:space:]]*\([0-9][0-9.]*\).*/\1/p' \
    "$REPO_ROOT/.github/workflows/ci.yml" 2>/dev/null | head -1)"
HAVE="$(clang-format --version 2>/dev/null | grep -oE '[0-9]+\.[0-9]+\.[0-9]+' | head -1)"
if [ -n "$PIN" ] && [ "$HAVE" = "$PIN" ]; then
    if clang-format --dry-run --Werror "$FIXTURE" >/dev/null 2>&1; then
        pass "committed golden.json is clang-format clean (pinned $PIN)"
    else
        fail "committed golden.json is not clang-format clean — run: clang-format -i $FIXTURE"
    fi
else
    echo "  NOTE: clang-format ${HAVE:-unknown} != CI pin ${PIN:-unknown} — fixture-is-clean check skipped (the pin is the authority)"
fi

# 2. Formatting the writer's serialisation must reproduce the committed file.
#    This is the property the fix relies on; if it ever stops holding, the
#    formatter step no longer makes a capture committable.
#
#    The style is passed explicitly: clang-format discovers `.clang-format` from
#    the FILE's path, and the scratch copy lives outside the repo, so a bare
#    invocation would silently fall back to LLVM defaults (2-space indent) and
#    measure the wrong thing. The update path needs no flag — it formats the
#    fixture where it really lives.
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
python3 - "$FIXTURE" "$WORK/writer.json" <<'PYEOF'
import json, sys
src, out = sys.argv[1], sys.argv[2]
doc = json.load(open(src))
with open(out, "w") as fh:
    # Exactly what ppsspp_headless_smoke.sh --update-golden writes.
    json.dump(doc, fh, indent=2, ensure_ascii=False)
    fh.write("\n")
PYEOF
cp "$WORK/writer.json" "$WORK/formatted.json"
if [ -f "$REPO_ROOT/.clang-format" ]; then
    clang-format -i "--style=file:$REPO_ROOT/.clang-format" "$WORK/formatted.json"
else
    clang-format -i "$WORK/formatted.json"
fi
if cmp -s "$WORK/formatted.json" "$FIXTURE"; then
    pass "clang-format(writer output) is byte-identical to the committed fixture ($(wc -c <"$FIXTURE" | tr -d ' ') B)"
else
    fail "clang-format(writer output) differs from the committed fixture (writer $(wc -c <"$WORK/writer.json" | tr -d ' ') B vs committed $(wc -c <"$FIXTURE" | tr -d ' ') B)"
    diff -u "$FIXTURE" "$WORK/formatted.json" | head -20 | sed 's/^/    /'
fi

# 3. The call site: the formatter must run in the --update-golden path, after
#    the sync block that writes the file.
write_line="$(grep -n 'golden.json synced' "$HARNESS" | head -1 | cut -d: -f1)"
fmt_line="$(grep -nF 'GOLDEN_FORMATTER" -i "$GOLDEN_META"' "$HARNESS" | head -1 | cut -d: -f1)"
if [ -n "$write_line" ] && [ -n "$fmt_line" ] && [ "$fmt_line" -gt "$write_line" ]; then
    pass "the update path formats golden.json after writing it (line $fmt_line > $write_line)"
else
    fail "no formatter call after the golden.json write in ppsspp_headless_smoke.sh (#1440)"
fi

if [ "$fails" -gt 0 ]; then
    echo "golden json style: $fails failure(s)"
    exit 1
fi
echo "golden json style: OK"
