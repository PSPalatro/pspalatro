#!/usr/bin/env bash
# Mutation table for #2063 (test_audio_ogg_bounds).
#
# Every row breaks ONE thing in src/audio.c, rebuilds the single suite, and
# records the verdict. A row that still passes is a SURVIVOR: the test does not
# test that thing, and the fix is to the test, not an argument about the code.
#
# This script has already produced two false verdicts, and both traps are
# guarded against explicitly below:
#
#   1. A row that does not APPLY. Every row asserts the file actually CHANGED
#      (cmp against a pristine copy) before running, and BUILD_FAILED is its own
#      INVALID verdict rather than being folded into CAUGHT — an earlier version
#      reported a row that failed to compile as a row that caught the bug.
#   2. A STALE BINARY. `touch src; make` compares mtimes, and a mutation applied
#      and reverted inside one mtime tick leaves a binary newer than the source
#      it was built from. The same table reported M1 as CAUGHT on its first run
#      and SURVIVOR on its second, from identical source. run_suite now removes
#      the binary first.
#
# A third trap showed up when the rows were first run against a clang-formatted
# tree: the rows matched LITERAL strings including `of->cur_ptr` and four-space
# indent, so a reformat silently disarmed M2 and M3. The mutations below are
# applied by regex on code with comments and whitespace normalised, never by
# literal layout. A row whose regex no longer matches reports DID NOT APPLY and
# is a defect in this script, not a result.
set -uo pipefail

cd "$(dirname "$0")"
SRC=../../src/audio.c
PRISTINE=/tmp/audio.c.pristine.$$.2063
SUITE=test_audio_ogg_bounds
cp "$SRC" "$PRISTINE"
trap 'cp "$PRISTINE" "$SRC"; rm -f "$PRISTINE"' EXIT

restore() { cp "$PRISTINE" "$SRC"; }

# mutator.py <file> <python-expression-body>
# The body receives (src, strip, squash) and mutates src in place. It raises if
# its own precondition is not met, so a row can never quietly do nothing.
mutate() {
    python3 - "$SRC" "$1" <<'PY'
import re, sys

path, body = sys.argv[1], sys.argv[2]
src = open(path).read()


def blank(text):
    """Comment-stripping that PRESERVES OFFSETS (replaces comment characters
    with spaces rather than deleting them).

    The offset-preserving property is load-bearing. An earlier version deleted
    comments outright and returned a shorter string, so the indices computed in
    the stripped text were then used to slice the ORIGINAL — every mutation
    landed at the wrong place, and a row that should have matched reported
    "pattern not found" instead.
    """
    text = re.sub(r'/\*.*?\*/', lambda m: ' ' * (m.end() - m.start()), text, flags=re.S)
    return re.sub(r'//[^\n]*', lambda m: ' ' * (m.end() - m.start()), text)


def strip(text):
    """Whitespace-normalised view, for pattern MATCHING only."""
    return re.sub(r'\s+', ' ', blank(text))


def squash(text):
    return re.sub(r'\s+', ' ', text).strip()


def require(cond, msg):
    if not cond:
        sys.exit("PRECONDITION FAILED: " + msg)


def func_span(text, name):
    """Span of one function in `text`, by brace count.

    Callers pass blank()'d text, which preserves offsets, so the returned span
    indexes the ORIGINAL source directly.

    A mutation MUST be bounded to its own function. Unbounded non-greedy `.*?`
    happily matches from the READ's clamp back into the mixer and deletes 40
    lines of unrelated code — which is exactly what happened before this helper
    existed.
    """
    head = re.search(r'^[A-Za-z_][\w \t*]*\b' + re.escape(name) + r'\s*\([^;{]*\)\s*\{', text, re.M)
    require(head is not None, 'definition of %s not found' % name)
    depth, i = 0, head.end() - 1
    while i < len(text):
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
            if depth == 0:
                return head.start(), i + 1
        i += 1
    sys.exit('PRECONDITION FAILED: unbalanced braces in %s' % name)


def replace_in_func(src_text, name, pattern, replacement=''):
    """Replace (or, with replacement='', delete) the first match of `pattern`
    inside function `name` only.

    Matching runs on blank()'d text, which keeps offsets and neutralises
    comments, so a pattern is written against CODE and never against
    clang-format's current spacing or against the prose in a comment.
    """
    start, end = func_span(blank(src_text), name)
    m = re.search(pattern, blank(src_text)[start:end], re.S)
    require(m is not None, 'pattern not found inside %s' % name)
    a, b = start + m.start(), start + m.end()
    return src_text[:a] + replacement + src_text[b:]



ns = {'src': src, 'strip': strip, 'squash': squash, 'require': require, 're': re,
      'func_span': func_span, 'replace_in_func': replace_in_func}
exec(body, ns)
if ns['src'] == src:
    sys.exit("PRECONDITION FAILED: mutation produced no change")
open(path, 'w').write(ns['src'])
PY
}

# Build and run. Prints the exit status; 134/139/138 (abort/segv/bus) count as
# CAUGHT, because a memory-safety defect that faults IS caught. 99 means the row
# is INVALID — it tested nothing.
run_suite() {
    rm -f "$SUITE"
    make "$SUITE" >/dev/null 2>&1
    if [ ! -x "$SUITE" ]; then
        echo "BUILD_FAILED"
        return 99
    fi
    ./"$SUITE" >/tmp/aogb.out.$$ 2>&1
    echo $?
}

# record <name> <expectation> <status>
# expectation is one of: caught, survivor, expected-survivor
record() {
    local name="$1" want="$2" status="$3" verdict
    case "$status" in
        99)  verdict="INVALID — build failed, tested nothing" ;;
        0)
            if [ "$want" = "survivor" ] || [ "$want" = "expected-survivor" ]; then
                verdict="SURVIVOR as expected"
            else
                verdict="SURVIVOR — TEST DOES NOT BITE"
            fi
            ;;
        *)  verdict="CAUGHT" ;;
    esac
    printf '%-44s exit=%-5s %s\n' "$name" "$status" "$verdict"
}

# A row runs its mutator first; a mutator that cannot apply exits non-zero and
# says why on stderr. Only then is the suite run. Keeping the two apart is what
# stops a row that tested NOTHING from being printed as a row that caught
# something — which is how the first version of this table reported four
# non-compiling rows as four successes.
run_row() {
    local name="$1" want="$2" body="$3"
    restore
    if ! mutate "$body" 2>/tmp/aogb.mut.$$; then
        printf '%-44s %-20s %s\n' "$name" "MUTATION-FAILED" "$(head -1 /tmp/aogb.mut.$$)"
        rm -f /tmp/aogb.mut.$$
        return
    fi
    rm -f /tmp/aogb.mut.$$
    local status
    status=$(run_suite)
    if [ "$status" = "99" ]; then
        printf '%-44s %-20s %s\n' "$name" "BUILD_FAILED" "INVALID — row tested nothing"
        return
    fi
    if [ "$status" = "0" ]; then
        if [ "$want" = "survivor" ]; then
            printf '%-44s %-20s %s\n' "$name" "exit=$status" "SURVIVOR as expected"
        else
            printf '%-44s %-20s %s\n' "$name" "exit=$status" "SURVIVOR — TEST DOES NOT BITE"
        fi
        return
    fi
    printf '%-44s %-20s %s\n' "$name" "exit=$status" "CAUGHT"
}

echo "=== #2063 mutation table ==="
echo

# ── control: the unmutated, fixed source must pass ────────────────────────
restore
status=$(run_suite)
if [ "$status" = "0" ]; then
    printf '%-44s %-20s %s\n' "control (fixed source)" "exit=0" "PASS as required"
else
    printf '%-44s %-20s %s\n' "control (fixed source)" "exit=$status" "UNEXPECTED FAIL — table invalid"
    cat /tmp/aogb.out.$$
    exit 1
fi
echo

# ── M1: the ORIGINAL arithmetic from the issue, verbatim ──────────────────
# The control the issue asks for. If the suite does not fail here, it is not
# testing the defect at all.
run_row "M1 original arithmetic" caught '
READ = "audio_ogg_callback_read_ogg"
src = replace_in_func(src, READ,
    r"size_t\s+len\s*=\s*size1\s*\*\s*size2\s*;.*?memcpy\s*\(\s*dst\s*,\s*of->cur_ptr\s*,\s*len\s*\)\s*;",
    "\n".join([
        "size_t len = size1 * size2;",
        "    if ( of->cur_ptr + len > of->file_ptr + of->file_size )",
        "    {",
        "        len = of->file_ptr + of->file_size - of->cur_ptr;",
        "    }",
        "    memcpy( dst, of->cur_ptr, len );",
    ]))
'
echo

# ── M2: clamp the length but never bound the POSITION ─────────────────────
# Keeps the short-count behaviour for a valid cur_ptr, drops the position
# clamps. This is the subtler regression: it looks correct and only fails on a
# bad fh, which is the state the seek's clamp happens to prevent today.
run_row "M2 position clamps removed" caught '
READ = "audio_ogg_callback_read_ogg"
src = replace_in_func(src, READ,
    r"if\s*\(\s*of->cur_ptr\s*<\s*of->file_ptr\s*\)\s*\{.*?\}\s*else\s+if\s*\(\s*of->cur_ptr\s*>\s*end\s*\)\s*\{.*?\}")
'
echo

# ── M3: clamp the position but drop the short-count return ────────────────
# The other half: a fix that bounds cur_ptr but forgets the short count would
# read past the end. Case 4 must catch this.
run_row "M3 short-count clamp removed" caught '
READ = "audio_ogg_callback_read_ogg"
src = replace_in_func(src, READ,
    r"size_t\s+remaining\s*=.*?if\s*\(\s*len\s*>\s*remaining\s*\)\s*\{.*?\}")
'
echo

# ── M4: the SEEK loses its clamp ──────────────────────────────────────────
# Caught, and not for a memory-safety reason: the read bounds itself now, so
# what this row actually catches is the seek's RETURN VALUE and tell position.
# A silently-successful out-of-range seek is a libvorbisfile contract violation
# even when no memory is corrupted, which is the concrete reason the seek's
# clamp is kept rather than deleted as redundant.
run_row "M4 seek clamp removed" caught '
SEEK = "audio_ogg_callback_seek_ogg"
src = replace_in_func(src, SEEK,
    r"if\s*\(\s*of->cur_ptr\s*<\s*of->file_ptr\s*\)\s*\{.*?\}\s*if\s*\(\s*of->cur_ptr\s*>\s*of->file_ptr\s*\+\s*of->file_size\s*\)\s*\{.*?\}")
'
echo

# ── restore and prove the restore is byte-exact ───────────────────────────
restore
status=$(run_suite)
if [ "$status" = "0" ] && cmp -s "$SRC" "$PRISTINE"; then
    printf '%-44s exit=%-5s %s\n' "restore (cmp-verified)" "0" "CLEAN — source identical to pristine"
else
    printf '%-44s exit=%-5s %s\n' "restore" "$status" "RESTORE FAILED"
    exit 1
fi
rm -f /tmp/aogb.out.$$
echo
echo "=== done ==="
