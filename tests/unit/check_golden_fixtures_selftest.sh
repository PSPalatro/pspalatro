#!/usr/bin/env bash
# check_golden_fixtures_selftest.sh — the fixture checker must bite (#1534, #1600)
#
# The committed settings golden was 49% wrong for forty commits and nothing
# tripped, because the only pixel verdict needs a licensed runtime and nothing
# tracked the *anchors*. The checker's new half judges what needs no runtime:
# each golden's anchor commit must exist here and be reachable from the
# integration line, and the record must describe the gate the harness runs.
#
# #1600 added the second half of that question — the commits since each anchor
# that touch the screen's declared sources are named ("presumed stale") and,
# deliberately, do not fail the run: the re-record they call for needs a runtime
# CI does not have. That is the one verdict here that must be *seen* without
# being red, so it is exercised in both directions: a moved source is reported
# and still exits 0, while a record nothing can be reported on (no `sources`, or
# one naming a file this tree does not have) fails.
#
# #1728 added the preview half: the `.png` beside each `.raw` is the only half of a
# golden a human can read, and two of the ten had drifted from their `.raw` with
# nothing noticing. Unlike the #1600 report, that one IS a gate — the `.raw` is the
# truth and the preview is derived from it, so the fix needs no runtime. The
# synthetic fixture pins its trap: the frame's alpha is 0 and the preview's is 255,
# as the harness writes them, so an RGBA comparison would fail the control arm.
#
# This proves that half can fail, and — the control arm — that it passes when
# the record is sound. A guard that fails everything is as useless as one that
# fails nothing.
#
# Synthetic records and frames in a throwaway directory; the real fixtures are
# never touched. Usage: bash tests/unit/check_golden_fixtures_selftest.sh [repo-root]

set -uo pipefail

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
cd "$ROOT" || exit 2

# #2617 prototype: four of this selftest's 73 cases read the committed record, so a
# tree without frames cannot run it — it fails as though the checker were broken.
. "$ROOT/scripts/lib/golden-record.sh"
if [ "$(golden_record_state)" != "recorded" ]; then
    golden_record_report "check-golden-fixtures-selftest"
    exit "$GOLDEN_NOT_RECORDED_RC"
fi

CHECKER="$ROOT/tests/unit/check_golden_fixtures.py"
DISTINCT_SRC="$ROOT/tests/integration/golden/check_distinct.py"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/golden-fixtures-test.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0; fail=0; tests=0
ok()  { pass=$((pass+1)); tests=$((tests+1)); echo "  PASS: $1"; }
bad() { fail=$((fail+1)); tests=$((tests+1)); echo "  FAIL: $1"; }
check() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 (expected '$2', got '$3')"; fi; }

for f in "$CHECKER" "$DISTINCT_SRC"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

# The checker resolves the sweep from the Makefile, so synthetic records use a
# real screen name except where the case is about a screen the sweep omits.
# The checker resolves the integration ref itself (#1606), and this file runs in the board's
# checkout, in CI and in every worker's worktree alike — so no case here may hardcode the name
# `github/main`. TIP is whatever line *this* checkout actually has.
BASE_NAME=""
for cand in github/main origin/main; do
  if git -C "$ROOT" rev-parse --verify --quiet "$cand^{commit}" >/dev/null 2>&1; then
    BASE_NAME="$cand"; break
  fi
done
if [ -z "$BASE_NAME" ]; then
  echo "FATAL: no integration ref resolves in $ROOT (tried github/main, origin/main)"
  exit 2
fi
echo "integration line here: $BASE_NAME"
TIP="$(git -C "$ROOT" rev-parse "$BASE_NAME^{commit}")"
# The build string must carry the anchor's real commit count: the checker asserts it.
COUNT="$(git -C "$ROOT" rev-list --count "$TIP")"
OLD="$(git -C "$ROOT" rev-list --max-count=1 "$TIP~40")"

# write_frame <path-to-raw> <salt> — a distinct 480x272 RGBA frame plus the preview
# PNG beside it; sha256 of the raw on stdout.
#
# The two files are written to pin the #1728 trap in the fixture itself: the dump's
# alpha is 0 and the preview's is 255 (and the preview is RGBA, so the channel is
# really there), exactly as the harness writes them. A checker that compared RGBA
# would fail the control arm below instead of passing a sound record.
write_frame() {
  python3 - "$1" "$2" <<'PY'
import hashlib, struct, sys, zlib
path, salt = sys.argv[1], sys.argv[2]
W, H = 480, 272
px = bytearray()
for i in range(W * H):
    v = (i * 7 + int(salt)) & 0xFF
    px += bytes((v, (v >> 1) & 0xFF, (v >> 2) & 0xFF, 0))
open(path, "wb").write(bytes(px))

# The preview: the same RGB, alpha 255, written with zlib/struct so this selftest
# needs nothing the interpreter does not have (#1728).
rgb = bytes(b for i in range(0, len(px), 4) for b in px[i:i + 3])
raw = bytearray()
for y in range(H):
    raw.append(0)
    for x in range(W):
        raw += rgb[(y * W + x) * 3:(y * W + x) * 3 + 3] + b"\xff"

def chunk(ctype, body):
    return (struct.pack(">I", len(body)) + ctype + body
            + struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF))

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
png += chunk(b"IEND", b"")
open(path[:-4] + ".png", "wb").write(png)
print(hashlib.sha256(bytes(px)).hexdigest())
PY
}

# write_record <path> <screen> <sha> <build_string> <tolerance-per-pixel> <rng-seed> [sources-json]
# `sources-json` is a JSON array of repo paths, or `null` to leave the key out — the
# #1600 arms drive both, and the default is a path this tree really has, so a
# synthetic record is sound unless a case says otherwise.
write_record() {
  python3 - "$@" <<'PY'
import json, sys
path, screen, sha, build, tol, seed = sys.argv[1:7]
sources = json.loads(sys.argv[7]) if len(sys.argv) > 7 else ["src/ui/ui_settings.c"]
rec = {
  "capture_mechanism": "synthetic",
  "frame_index": 120,
  "rng_seed": int(seed),
  "tolerance": {"per_pixel_max_channel_diff": int(tol), "max_diff_pixel_ratio": 0.005},
  "screens": {screen: {"subject": "%s (synthetic)" % screen, "sha256": "PLACEHOLDER",
                       "game_build": build}},
}
if sources is not None:
    rec["screens"][screen]["sources"] = sources
json.dump(rec, open(path, "w"), indent=2)
PY
}

# run <record> [integration] — sets RC + OUT. With no integration named, the checker
# resolves the line itself: the path `make test` takes, and the one under test here.
run() {
  local rec="$1" ref="${2:-}"
  if [ -n "$ref" ]; then
    OUT="$(python3 "$CHECKER" --record "$rec" --golden-dir "$WORK/golden" --integration "$ref" 2>&1)"
  else
    OUT="$(python3 "$CHECKER" --record "$rec" --golden-dir "$WORK/golden" 2>&1)"
  fi
  RC=$?
}

# run_in <checker> <record> <golden-dir> [args...] — sets RC + OUT, no implicit ref
run_in() {
  local ck="$1" rec="$2" gdir="$3"; shift 3
  OUT="$(python3 "$ck" --record "$rec" --golden-dir "$gdir" "$@" 2>&1)"
  RC=$?
}

# mk_scratch <dir> <remote-name> <remote-url> <tip|old|no> — a checkout that differs
# from this one only in what it names its remote and what that remote's URL is. It
# carries the checker, the resolver and the Makefile's sweep list, plus a synthetic
# record; only the *resolution* of the integration ref is under test (#1606).
#
# `--shared --no-checkout` borrows this repo's object store, so the anchor commits are
# present whatever the branch is based on — a `fetch HEAD` would silently omit `github/main`
# on a branch that is behind it, and every case here would then fail for the wrong reason.
mk_scratch() {
  local d="$1" rname="$2" url="$3" ref="$4"
  git clone -q --shared --no-checkout --origin "$rname" "$ROOT" "$d"
  git -C "$d" remote set-url "$rname" "$url"
  # The clone carries this repo's local branches as <remote>/*: clear the one ref that could
  # answer, so each case states exactly what its remote has. A local `main` here (the board's
  # checkout has one) would otherwise land in every scratch repo as <remote>/main.
  git -C "$d" update-ref -d "refs/remotes/$rname/main" 2>/dev/null || true
  [ "$ref" != no ] && git -C "$d" update-ref "refs/remotes/$rname/main" \
      "$([ "$ref" = old ] && echo "$OLD" || echo "$TIP")"
  mkdir -p "$d/tests/unit" "$d/scripts/lib" "$d/golden"
  # #1600: the checker requires every declared source to exist in the checkout it
  # judges, and this clone is --no-checkout, so its tree is empty. The record's
  # declared source is staged here the same way the frame and the Makefile are:
  # only the integration *resolution* is under test, and the synthetic record has
  # to stay sound in the tree it is read in.
  mkdir -p "$d/src/ui"
  printf '// synthetic source, staged for the #1600 sources check\n' > "$d/src/ui/ui_settings.c"
  cp "$CHECKER" "$d/tests/unit/"
  cp "$ROOT/scripts/lib/mainline.sh" "$d/scripts/lib/"
  cp "$DISTINCT_SRC" "$d/golden/"
  cp "$ROOT/Makefile" "$d/"
  cp "$WORK/golden/menu_frame_120.raw" "$d/golden/"
  cp "$WORK/golden/menu_frame_120.png" "$d/golden/"
  write_record "$d/golden/rec.json" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789
  with_sha "$d/golden/rec.json" "$SHA"
  return 0
}

mkdir -p "$WORK/golden"
cp "$DISTINCT_SRC" "$WORK/golden/check_distinct.py"
SHA="$(write_frame "$WORK/golden/menu_frame_120.raw" 3)"

# Patch the placeholder sha into a record built from the template above.
with_sha() { # <record> <sha>
  python3 - "$1" "$2" <<'PY'
import json, sys
p, sha = sys.argv[1], sys.argv[2]
d = json.load(open(p))
for name in d["screens"]:
    d["screens"][name]["sha256"] = sha
json.dump(d, open(p, "w"), indent=2)
PY
}

echo "=== control arm: a sound record must pass ==="
R="$WORK/ok.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789
with_sha "$R" "$SHA"
run "$R"
check "a sound record passes" "0" "$RC"
if printf '%s' "$OUT" | grep -q "PRESUMED STALE"; then
  bad "the control arm reported a screen as presumed stale (its anchor is the tip)"
else
  ok "the control arm reports no stale screen"
fi
# #1728: the fixture's frame carries alpha 0 and its preview alpha 255 (the shape the
# harness writes), so this line only appears if the comparison is RGB — an RGBA
# equality would fail the control arm here instead of passing a sound record.
if printf '%s' "$OUT" | grep -q "preview decodes to its .raw"; then
  ok "the control arm's preview decodes to its .raw (RGB compared, alpha ignored)"
else
  bad "the control arm's preview decodes to its .raw"; printf '%s\n' "$OUT" | head -25
fi

echo "=== an anchor that does not exist here ==="
R="$WORK/gone.json"
write_record "$R" menu "0000000000000000000000000000000000000000" "v2739_00000000" 8 123456789
with_sha "$R" "$SHA"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "does not exist in this repository"; then
  ok "says the anchor does not exist here"
else
  bad "says the anchor does not exist here"; printf '%s\n' "$OUT" | head -3
fi

echo "=== an anchor that is not on the integration line ==="
R="$WORK/foreign.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789
with_sha "$R" "$SHA"
run "$R" "$OLD"   # the tip is not an ancestor of an older commit
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "is NOT an ancestor of"; then
  ok "says the anchor is not on the line"
else
  bad "says the anchor is not on the line"; printf '%s\n' "$OUT" | head -3
fi

echo "=== an integration ref that does not resolve: nothing is judged ==="
run "$WORK/ok.json" "refs/heads/no-such-line"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "could not judge"; then
  ok "says it could not judge, rather than calling the anchor diverged"
else
  bad "says it could not judge"; printf '%s\n' "$OUT" | head -3
fi
if printf '%s' "$OUT" | grep -q "is NOT an ancestor of"; then
  bad "a missing ref was reported as a diverged anchor — the #1559 conflation"
else
  ok "does not report a missing ref as a diverged anchor"
fi

echo "=== a record whose tolerance is not the harness's ==="
R="$WORK/tol.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 4 123456789
with_sha "$R" "$SHA"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "is not the harness's"; then
  ok "names the tolerance mismatch"
else
  bad "names the tolerance mismatch"; printf '%s\n' "$OUT" | head -3
fi

echo "=== a recorded screen no sweep captures ==="
R="$WORK/uncovered.json"
write_record "$R" notascreen "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789
with_sha "$R" "$SHA"
cp "$WORK/golden/menu_frame_120.raw" "$WORK/golden/notascreen_frame_120.raw"
cp "$WORK/golden/menu_frame_120.png" "$WORK/golden/notascreen_frame_120.png"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "no sweep captures"; then
  ok "says the screen can never be compared"
else
  bad "says the screen can never be compared"; printf '%s\n' "$OUT" | head -3
fi

echo "=== an anchor string naming no commit ==="
R="$WORK/nobuild.json"
write_record "$R" menu "$TIP" "recorded on my laptop, somewhere" 8 123456789
with_sha "$R" "$SHA"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "names no commit"; then
  ok "says the anchor names no commit"
else
  bad "says the anchor names no commit"; printf '%s\n' "$OUT" | head -3
fi

echo "=== a declared source that moved since the anchor: reported, never fatal (#1600) ==="
# The window is built from a real commit: the newest one that touched the
# declared file, with its parent as the anchor, so that commit is inside it.
# Nothing here depends on a fixture's age.
SRC_COMMIT="$(git -C "$ROOT" log --no-merges --format=%H -1 "$TIP" -- src/ui/ui_settings.c)"
SRC_SHORT="$(git -C "$ROOT" log -1 --format=%h "$SRC_COMMIT")"
DRIFT_ANCHOR="$(git -C "$ROOT" rev-parse "${SRC_COMMIT}^")"
DRIFT_COUNT="$(git -C "$ROOT" rev-list --count "$DRIFT_ANCHOR")"
R="$WORK/drift.json"
write_record "$R" menu "$DRIFT_ANCHOR" "v${DRIFT_COUNT}_${DRIFT_ANCHOR:0:8}" 8 123456789 \
  '["src/ui/ui_settings.c"]'
with_sha "$R" "$SHA"
run "$R"
check "a moved source is reported, not failed" "0" "$RC"
if printf '%s' "$OUT" | grep -q "PRESUMED STALE"; then
  ok "says the screen is presumed stale"
else
  bad "says the screen is presumed stale"; printf '%s\n' "$OUT" | tail -8
fi
if printf '%s' "$OUT" | grep -q "$SRC_SHORT"; then
  ok "names the commit that moved the source ($SRC_SHORT)"
else
  bad "names the commit that moved the source ($SRC_SHORT)"
fi
if printf '%s' "$OUT" | grep -qF "GOLDEN_UPDATE_ARGS='--screens \"menu:0\"'"; then
  ok "prints the re-record command the Makefile actually forwards (#1602)"
else
  bad "prints the re-record command the Makefile actually forwards (#1602)"
fi

echo "=== a screen with no declared sources ==="
R="$WORK/nosources.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789 null
with_sha "$R" "$SHA"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "declares no .sources."; then
  ok "says the screen declares no sources"
else
  bad "says the screen declares no sources"; printf '%s\n' "$OUT" | head -3
fi

echo "=== a declared source this tree does not have ==="
R="$WORK/badsource.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789 \
  '["src/ui/ui_settings.c", "src/ui/no_such_screen_file.c"]'
with_sha "$R" "$SHA"
run "$R"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "is not in this tree"; then
  ok "says the source names nothing here"
else
  bad "says the source names nothing here"; printf '%s\n' "$OUT" | head -3
fi

echo "=== a declared source that is a directory is accepted ==="
R="$WORK/dirsource.json"
write_record "$R" menu "$TIP" "v${COUNT}_${TIP:0:8}" 8 123456789 '["src/ui"]'
with_sha "$R" "$SHA"
run "$R"
check "passes" "0" "$RC"

echo "=== #1728: the preview must decode to its .raw ==="

# pv_dir <name> — a one-screen golden dir, so an arm can mutate a preview without
# disturbing the arms around it.
pv_dir() {
  local d="$WORK/pv-$1"
  mkdir -p "$d"
  cp "$DISTINCT_SRC" "$d/check_distinct.py"
  cp "$WORK/golden/menu_frame_120.raw" "$d/"
  cp "$WORK/golden/menu_frame_120.png" "$d/"
  printf '%s\n' "$d"
}

echo "=== a preview that shows a different frame ==="
D="$(pv_dir otherframe)"
write_frame "$WORK/other.raw" 11 >/dev/null   # a second, distinct frame and its preview
cp "$WORK/other.png" "$D/menu_frame_120.png"
run_in "$CHECKER" "$WORK/ok.json" "$D"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "differing RGB pixel"; then
  ok "says the preview does not show its .raw's frame"
else
  bad "says the preview does not show its .raw's frame"; printf '%s\n' "$OUT" | head -20
fi

echo "=== a preview that is missing ==="
D="$(pv_dir missing)"
mv "$D/menu_frame_120.png" "$WORK/moved-preview.png"
run_in "$CHECKER" "$WORK/ok.json" "$D"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "no preview at"; then
  ok "says the preview is missing"
else
  bad "says the preview is missing"; printf '%s\n' "$OUT" | head -20
fi

echo "=== a preview nothing can decode ==="
D="$(pv_dir truncated)"
python3 - "$D/menu_frame_120.png" <<'PY'
import sys
path = sys.argv[1]
blob = open(path, "rb").read()
open(path, "wb").write(blob[: len(blob) // 2])
PY
run_in "$CHECKER" "$WORK/ok.json" "$D"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "not a readable PNG"; then
  ok "says the preview cannot be decoded, rather than skipping it"
else
  bad "says the preview cannot be decoded"; printf '%s\n' "$OUT" | head -20
fi

echo "=== a preview of the wrong size ==="
D="$(pv_dir wrongsize)"
python3 - "$WORK/small.png" <<'PY'
import struct, sys, zlib
# A valid, self-consistent 10x10 RGBA PNG: decodable, but not this screen's frame.
W = H = 10
raw = bytearray()
for y in range(H):
    raw.append(0)
    for x in range(W):
        raw += bytes((x * 20 & 0xFF, y * 20 & 0xFF, 0x40, 0xFF))

def chunk(ctype, body):
    return (struct.pack(">I", len(body)) + ctype + body
            + struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF))

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
png += chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PY
cp "$WORK/small.png" "$D/menu_frame_120.png"
run_in "$CHECKER" "$WORK/ok.json" "$D"
check "fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "is 10x10, expected 480x272"; then
  ok "says the preview is not this screen's frame"
else
  bad "says the preview is not this screen's frame"; printf '%s\n' "$OUT" | head -20
fi

echo "=== #1606: the integration ref is resolved, never read off a remote's *name* ==="

# The failing case: a checkout whose remote for the canonical repository is named
# `origin` — the board's default checkout, CI's `actions/checkout`, and every parallel
# worker's worktree. `make test` was red there because the checker defaulted to the
# NAME `github/main`: one remote's convention, not the line.
S_ORIGIN="$WORK/origin-only"
mk_scratch "$S_ORIGIN" origin https://github.com/scotthawes/PSP-latro.git tip
run_in "$S_ORIGIN/tests/unit/check_golden_fixtures.py" "$S_ORIGIN/golden/rec.json" "$S_ORIGIN/golden"
check "passes in a checkout whose only remote is origin" "0" "$RC"
if printf '%s' "$OUT" | grep -q "integration: origin/main"; then
  ok "judged the anchors against the ref it resolved (origin/main)"
else
  bad "judged the anchors against the ref it resolved"; printf '%s\n' "$OUT" | head -8
fi
if printf '%s' "$OUT" | grep -q "could not judge"; then
  bad "called a resolvable integration ref missing"
else
  ok "does not call a resolvable integration ref missing"
fi
# The same checkout under the old default: red — which is the defect this case pins,
# reproduced rather than asserted from memory.
run_in "$S_ORIGIN/tests/unit/check_golden_fixtures.py" "$S_ORIGIN/golden/rec.json" \
  "$S_ORIGIN/golden" --integration github/main
check "the old default (a hardcoded name) is red in that checkout" "1" "$RC"
if printf '%s' "$OUT" | grep -q "could not judge"; then
  ok "the old default failed on the missing name, not on a diverged anchor"
else
  bad "the old default failed on the missing name"; printf '%s\n' "$OUT" | head -8
fi

# A remote named neither documented name, pointing at the canonical repository: the URL
# is what makes it the line, so the anchors are judged against it.
S_OTHER="$WORK/other-name"
mk_scratch "$S_OTHER" gh https://github.com/scotthawes/PSP-latro.git tip
run_in "$S_OTHER/tests/unit/check_golden_fixtures.py" "$S_OTHER/golden/rec.json" "$S_OTHER/golden"
check "resolves the canonical repository by URL, whatever the remote is named" "0" "$RC"
if printf '%s' "$OUT" | grep -q "integration: gh/main"; then
  ok "names the remote it resolved (gh/main)"
else
  bad "names the remote it resolved"; printf '%s\n' "$OUT" | head -8
fi

# And the comparison still bites when the ref resolves: an anchor off the line fails with
# no --integration at all, so the resolution did not disarm the check.
S_STALE="$WORK/diverged"
mk_scratch "$S_STALE" origin https://github.com/scotthawes/PSP-latro.git old
run_in "$S_STALE/tests/unit/check_golden_fixtures.py" "$S_STALE/golden/rec.json" "$S_STALE/golden"
check "a diverged anchor still fails under auto-resolution" "1" "$RC"
if printf '%s' "$OUT" | grep -q "is NOT an ancestor of"; then
  ok "says the anchor is not on the line"
else
  bad "says the anchor is not on the line"; printf '%s\n' "$OUT" | head -8
fi

# No integration ref at all, and none named: skip loudly, do not fail the suite. A gate
# that goes red on a checkout which simply has no line to judge against is a gate that
# gets bypassed (#1606).
S_NONE="$WORK/no-line"
mk_scratch "$S_NONE" mirror /tmp/psp-latro-backup.git no
run_in "$S_NONE/tests/unit/check_golden_fixtures.py" "$S_NONE/golden/rec.json" "$S_NONE/golden"
check "no integration ref at all passes" "0" "$RC"
if printf '%s' "$OUT" | grep -q "SKIPPING the anchor comparison"; then
  ok "warns that it skipped the anchor comparison"
else
  bad "warns that it skipped the anchor comparison"; printf '%s\n' "$OUT" | head -8
fi
if printf '%s' "$OUT" | grep -q "FAIL"; then
  bad "a checkout with no integration ref produced a FAIL"
else
  ok "produced no FAIL"
fi
if printf '%s' "$OUT" | grep -q "NO anchor was judged"; then
  ok "says outright that nothing was judged"
else
  bad "says outright that nothing was judged"; printf '%s\n' "$OUT" | head -8
fi

# An explicitly named ref that does not resolve is still a failure: the caller asked for
# it, and silence there would hide a typo'd gate. The skip above is a *default*.
run_in "$S_NONE/tests/unit/check_golden_fixtures.py" "$S_NONE/golden/rec.json" \
  "$S_NONE/golden" --integration refs/heads/no-such-line
check "an explicitly named ref that does not resolve still fails" "1" "$RC"

# ── #1912: a golden re-recorded on the branch being merged ─────────────────────
# The unsatisfiable gate. A branch re-records a golden, so its anchor names a commit
# that is an ancestor of HEAD but not yet of github/main — and it becomes an ancestor
# of main only after the merge this check gates. A commit cannot name itself, so
# amending the anchor in changes its sha. The gate was therefore red for a correct
# change and green only once the merge had happened.
#
# mk_scratch's record is anchored at $TIP with the remote at `old`, so the anchor is
# already on the integration line. Each case below re-anchors it onto a commit that is
# NOT, so the only thing under test is the reachability rule.

BRANCH_SCRATCH="$WORK/branchline"
mk_scratch "$BRANCH_SCRATCH" origin https://github.com/scotthawes/PSP-latro.git old
# Two commits, chosen for what they are relative to the integration line and to the
# line under test. The integration line in every scratch below is $OLD (mk_scratch
# `old`), and the line under test is $TIP, with $OLD NOT an ancestor of $TIP — so:
#   $TIP  is on the line under test and NOT on the integration line  (the #1912 case)
#   $OLD  is on the integration line and NOT on the line under test  (a real re-record
#         case: main moved on, and the branch is what you are merging)
# Neither of those is a diverged anchor, so the case that must still fail needs a
# third commit: a child of $TIP, which no line can reach — a commit is an ancestor of
# its own ancestors and never of its children. Built with commit-tree so that no
# branch, no working tree and no ref in this repository moves; the object is written
# to the store and left unreferenced, which `git gc` will collect. The scratch repos
# below borrow this one's object store, so the commit is visible to them.
NEITHER_SHA="$(git -C "$ROOT" -c user.name=selftest -c user.email=selftest@example \
  commit-tree -p "$TIP" -m "selftest: a commit on neither line" "$OLD^{tree}" 2>/dev/null || echo "")"
if [ -z "$NEITHER_SHA" ]; then
  bad "could not build a commit on neither line — the #1252/#1339 case is untestable"
fi
# It must genuinely be on neither line, or the case below would prove nothing. It is a
# CHILD of $TIP, so it is on neither the integration line ($OLD) nor the line under test
# — a commit can only be an ancestor of its own ancestors, never of its children.
if [ -n "$NEITHER_SHA" ]; then
  if git merge-base --is-ancestor "$NEITHER_SHA" "$OLD" 2>/dev/null; then
    bad "the 'neither line' commit is reachable from the integration line"
  else
    ok "the 'neither line' commit is not on the integration line"
  fi
  if git merge-base --is-ancestor "$NEITHER_SHA" "$TIP" 2>/dev/null; then
    bad "the 'neither line' commit is on the line under test, so case 2 proves nothing"
  else
    ok "…nor on the line under test — a genuine diverged anchor"
  fi
fi

# 1. The unsatisfiable case, made satisfiable. Anchor on the line under test, named
#    explicitly, with the integration line deliberately behind it.
S_BRANCH="$WORK/anchor-on-tested-line"
cp -r "$BRANCH_SCRATCH" "$S_BRANCH"
with_sha "$S_BRANCH/golden/rec.json" "$SHA"
python3 - "$S_BRANCH/golden/rec.json" "$TIP" <<'PY'
import json, subprocess, sys
p, sha = sys.argv[1], sys.argv[2]
d = json.load(open(p))
n = int(subprocess.run(["git", "-C", ".", "rev-list", "--count", sha],
                       capture_output=True, text=True).stdout.strip() or 0)
for name in d["screens"]:
    d["screens"][name]["game_build"] = "v%d_%s" % (n, sha)
json.dump(d, open(p, "w"), indent=2)
PY
run_in "$S_BRANCH/tests/unit/check_golden_fixtures.py" "$S_BRANCH/golden/rec.json" \
  "$S_BRANCH/golden" --merge-candidate "$TIP"
check "an anchor on the line under test is accepted (the #1912 case)" "0" "$RC"
if [ "$RC" != "0" ]; then printf '%s\n' "$OUT" | head -20; fi
if printf '%s' "$OUT" | grep -q "is NOT an ancestor of"; then
  bad "the branch anchor is not reported as a diverged anchor"
else
  ok "the branch anchor is not reported as a diverged anchor"
fi

# 2. THE TEETH. The relaxed rule must NOT accept an anchor that is on neither line —
#    the #1252/#1339 case this check was written for. Naming a merge candidate must
#    not turn the gate off.
S_NEITHER="$WORK/anchor-on-neither"
cp -r "$BRANCH_SCRATCH" "$S_NEITHER"
with_sha "$S_NEITHER/golden/rec.json" "$SHA"
python3 - "$S_NEITHER/golden/rec.json" "$NEITHER_SHA" <<'PY'
import json, subprocess, sys
p, sha = sys.argv[1], sys.argv[2]
d = json.load(open(p))
n = int(subprocess.run(["git", "rev-list", "--count", sha],
                       capture_output=True, text=True).stdout.strip() or 0)
for name in d["screens"]:
    d["screens"][name]["game_build"] = "v%d_%s" % (n, sha)
json.dump(d, open(p, "w"), indent=2)
PY
run_in "$S_NEITHER/tests/unit/check_golden_fixtures.py" "$S_NEITHER/golden/rec.json" \
  "$S_NEITHER/golden" --merge-candidate "$TIP"
check "an anchor on NEITHER line still fails even with --merge-candidate" "1" "$RC"
if [ "$RC" != "1" ]; then printf '%s\n' "$OUT" | head -20; fi
if printf '%s' "$OUT" | grep -q "on neither"; then
  ok "and says which two lines it checked"
else
  bad "and says which two lines it checked"; printf '%s\n' "$OUT" | head -8
fi

# 3. Default behaviour is unchanged: no --merge-candidate means the strict rule, so
#    the same branch anchor that case 1 accepts must fail here. This is what makes the
#    relaxation opt-in rather than a silent loosening.
run_in "$S_BRANCH/tests/unit/check_golden_fixtures.py" "$S_BRANCH/golden/rec.json" \
  "$S_BRANCH/golden"
check "the same branch anchor still fails WITHOUT --merge-candidate" "1" "$RC"

# 4. A --merge-candidate that does not resolve must not disable the check. If it were
#    accepted as-is, every anchor would look like it was on the line under test and
#    the gate would pass on anything.
run_in "$S_NEITHER/tests/unit/check_golden_fixtures.py" "$S_NEITHER/golden/rec.json" \
  "$S_NEITHER/golden" --merge-candidate refs/heads/no-such-commit
check "an unresolvable --merge-candidate fails rather than accepting everything" "1" "$RC"
if printf '%s' "$OUT" | grep -q "does not resolve to a commit"; then
  ok "and says the merge candidate does not resolve"
else
  bad "and says the merge candidate does not resolve"; printf '%s\n' "$OUT" | head -8
fi

echo "=== #1997: the recorded build must be able to have produced the bytes ==="
# The control arm above is the passing case: its record is anchored at $TIP and
# nothing that draws `menu` moved between that anchor and the commit that wrote the
# frame. These arms are the failing case, the parse, and the waiver.
#
# The window has to be REAL history, so this builds a throwaway repository with real
# commits rather than pointing the checker at a scratch directory: check 8 reads the
# commit that last wrote the `.raw` out of git, so a frame that was never committed
# would leave it with nothing to measure and the arms would prove nothing. The shape
# reproduces booster's exactly — a screen-drawing commit lands, the bytes are
# re-recorded after it, and the record keeps naming the older build.

# prov_repo <dir> — a repo with: a declared source file, the frame committed at an
# early commit (ANCHOR_CANDIDATE), then a commit moving that source, then the frame
# re-recorded (the bytes' landing commit). Prints nothing; sets PROV_REPO.
prov_repo() {
  local d="$1"
  mkdir -p "$d/tests/unit" "$d/scripts/lib" "$d/src/ui" "$d/tests/integration/golden"
  git -C "$d" init -q
  git -C "$d" config user.name selftest
  git -C "$d" config user.email selftest@example
  cp "$CHECKER" "$d/tests/unit/"
  cp "$ROOT/scripts/lib/mainline.sh" "$d/scripts/lib/"
  cp "$DISTINCT_SRC" "$d/tests/integration/golden/"
  cp "$ROOT/Makefile" "$d/"
  printf '// synthetic source\n' > "$d/src/ui/ui_settings.c"
  write_frame "$d/tests/integration/golden/menu_frame_120.raw" 3 >/dev/null
  PROV_SHA="$(sha256_of "$d/tests/integration/golden/menu_frame_120.raw")"
  git -C "$d" add -A
  git -C "$d" commit -qm "prov: the build that is recorded as this screen's game_build"
  PROV_ANCHOR="$(git -C "$d" rev-parse HEAD)"
  # The screen-drawing commit: this is the one that makes the recorded build unable
  # to have produced the later pixels.
  printf '// synthetic source, moved\n' >> "$d/src/ui/ui_settings.c"
  git -C "$d" commit -qam "fix(ui): move the code that draws this screen"
  # The re-record: the frame is rewritten, so the bytes land here.
  write_frame "$d/tests/integration/golden/menu_frame_120.raw" 29 >/dev/null
  PROV_SHA2="$(sha256_of "$d/tests/integration/golden/menu_frame_120.raw")"
  git -C "$d" add -A
  git -C "$d" commit -qm "test(golden): re-record the frame, leaving game_build alone"
  PROV_LAND="$(git -C "$d" rev-parse HEAD)"
  PROV_REPO="$d"
  # The checker resolves an integration ref from the remotes; point it at this repo's
  # own history so check 8 has a line to judge reachability against.
  git -C "$d" update-ref refs/remotes/github/main "$PROV_LAND"
  git -C "$d" remote add github https://github.com/scotthawes/PSP-latro.git
}

# sha256_of <path> — the frame's digest, for the record's own sha256 field.
sha256_of() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | cut -d' ' -f1
  else
    shasum -a 256 "$1" | cut -d' ' -f1
  fi
}

# prov_record <path> <anchor> <sha> [waiver-json]
prov_record() {
  python3 - "$@" <<'PY'
import json, sys
path, anchor, sha = sys.argv[1:4]
rec = {
    "capture_mechanism": "synthetic (#1997 provenance arm)",
    "frame_index": 120,
    "rng_seed": 123456789,
    "tolerance": {"per_pixel_max_channel_diff": 8, "max_diff_pixel_ratio": 0.005},
    "screens": {"menu": {
        "subject": "menu (synthetic)",
        "sha256": sha,
        "game_build": "v0.0.0-0-g%s (RENDER_TEST=1 FRAMEBUFFER_DUMP=1)" % anchor[:8],
        "sources": ["src/ui/ui_settings.c"]}},
}
if len(sys.argv) > 4 and sys.argv[4]:
    rec["provenance_waivers"] = json.loads(sys.argv[4])
json.dump(rec, open(path, "w"), indent=2)
PY
}

S_PROV="$WORK/provenance"
prov_repo "$S_PROV"
prov_record "$S_PROV/tests/integration/golden/golden.json" "$PROV_ANCHOR" "$PROV_SHA2"

# prov_run — run the checker in the provenance repo, against its own committed frame.
prov_run() {
  OUT="$(python3 "$PROV_REPO/tests/unit/check_golden_fixtures.py" \
    --record "$PROV_REPO/tests/integration/golden/golden.json" \
    --golden-dir "$PROV_REPO/tests/integration/golden" 2>&1)"; RC=$?
}

# THE TEETH. Recorded build predates the commit that moved the code drawing this
# screen, and the bytes landed after it: the pixels are current, the label is stale.
prov_run
check "a record whose build predates a screen-drawing commit FAILS" "1" "$RC"
if printf '%s' "$OUT" | grep -q "CANNOT be the"; then
  ok "says the recorded build cannot have produced these bytes"
else
  bad "says the recorded build cannot have produced these bytes"; printf '%s\n' "$OUT" | tail -12
fi
if printf '%s' "$OUT" | grep -q "would overwrite a correct baseline"; then
  ok "says re-recording is the wrong fix (it would overwrite a correct baseline)"
else
  bad "says re-recording is the wrong fix"; printf '%s\n' "$OUT" | tail -6
fi
# The sha in a `git describe` string is preceded by `g`, which is not part of it. The
# record above is written in exactly that form, so reaching the provenance verdict at
# all proves the prefix was consumed: a parse that kept the `g` would fail every
# screen earlier, as "anchor does not exist in this repository", and the run would
# exit on check 5's verdict instead.
if printf '%s' "$OUT" | grep -q "does not exist in this repository"; then
  bad "the describe form was mis-parsed into a nonexistent anchor"
else
  ok "the describe form's 'g' prefix was parsed off, not compared as part of the sha (#1997)"
fi

# The same repo, anchored at the commit that wrote the bytes: nothing that draws the
# screen moved in the window, so the build could have produced them. This is the
# control for the arm above on identical history — same commits, same frame, one
# different number in the record.
prov_record "$PROV_REPO/tests/integration/golden/golden.json" "$PROV_LAND" "$PROV_SHA2"
prov_run
check "the same frame, anchored at the build that wrote it, PASSES" "0" "$RC"
if printf '%s' "$OUT" | grep -q "could have have produced\|could have produced these pixels"; then
  ok "says the recorded build could have produced these pixels"
else
  bad "says the recorded build could have produced these pixels"; printf '%s\n' "$OUT" | tail -8
fi

# And the waiver: back to the mislabelled anchor, but deferred. The gate must pass
# while still saying out loud that the label is wrong — that is what lets this land
# today, when clearing it needs a runtime, without going quiet.
prov_record "$PROV_REPO/tests/integration/golden/golden.json" "$PROV_ANCHOR" "$PROV_SHA2" \
  '{"menu": "selftest: deferred pending a re-record"}'
prov_run
check "a waived screen passes the gate" "0" "$RC"
if printf '%s' "$OUT" | grep -q "WAIVE menu"; then
  ok "the waived screen is reported as WAIVE, not as ok"
else
  bad "the waived screen is reported as WAIVE, not as ok"; printf '%s\n' "$OUT" | tail -8
fi
if printf '%s' "$OUT" | grep -q "not a passing golden"; then
  ok "says a waiver is a known mislabelling, not a passing golden"
else
  bad "says a waiver is a known mislabelling, not a passing golden"
fi

# A waiver naming a screen the record does not have is a stale entry: it would outlive
# a rename and silently stop qualifying anything.
prov_record "$PROV_REPO/tests/integration/golden/golden.json" "$PROV_ANCHOR" "$PROV_SHA2" \
  '{"no_such_screen": "selftest: stale entry"}'
prov_run
check "a waiver for a screen that does not exist fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "which golden.json does not record"; then
  ok "names the stale waiver"
else
  bad "names the stale waiver"; printf '%s\n' "$OUT" | head -5
fi

echo ""
echo "=== the frame-source closure (#2565) ==="
# A record describing the gate (>= 5 screens) must own every file a declared source
# reaches. Take one file out of the committed map and the check must name it, with the
# declared source that reached it; the committed map itself is the control arm.
CLOSURE_BAD="$WORK/closure-bad.json"
python3 - "$ROOT/tests/integration/golden/golden.json" "$CLOSURE_BAD" <<'CLOSURE_PY'
import json, sys
rec = json.load(open(sys.argv[1]))
for v in rec["screens"].values():
    v["sources"] = [f for f in (v.get("sources") or []) if f != "src/ui/panel.c"]
json.dump(rec, open(sys.argv[2], "w"), indent=2)
CLOSURE_PY
run_in "$CHECKER" "$CLOSURE_BAD" "$ROOT/tests/integration/golden"
check "a map with a hole fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "src/ui/panel.c is reached by a declared source"; then
  ok "names the hole and the declared source that reached it"
else
  bad "names the hole"; printf '%s\n' "$OUT" | grep -i "panel" | head -3
fi
# The header half of the same rule. `panel.c` above is reached by a CALL, which the
# `.c` scan sees; a header is reached by an INCLUDE, and the first version of this
# guard scanned comment/string-stripped text — where every `#include "x.h"` is
# `#include ""` — so the header half matched nothing and passed a map with 18 holes.
CLOSURE_HDR="$WORK/closure-header.json"
python3 - "$ROOT/tests/integration/golden/golden.json" "$CLOSURE_HDR" <<'CLOSURE_HDR_PY'
import json, sys
rec = json.load(open(sys.argv[1]))
for v in rec["screens"].values():
    v["sources"] = [f for f in (v.get("sources") or []) if f != "src/ui/panel.h"]
json.dump(rec, open(sys.argv[2], "w"), indent=2)
CLOSURE_HDR_PY
run_in "$CHECKER" "$CLOSURE_HDR" "$ROOT/tests/integration/golden"
check "a map that drops an included header fails" "1" "$RC"
if printf '%s' "$OUT" | grep -q "src/ui/panel.h is reached by a declared source"; then
  ok "names the header and the declared source that includes it"
else
  bad "names the header"; printf '%s\n' "$OUT" | grep -i "panel.h" | head -3
fi

# With a merge candidate, because a branch that re-records a golden anchors it to a
# branch commit: without one the checker fails those ANCHORS and the whole run exits 1,
# so asserting the global code here made the selftest fail on every such branch — which
# is how this case broke both open PRs the moment it landed on main (#2565 follow-up).
run_in "$CHECKER" "$ROOT/tests/integration/golden/golden.json" "$ROOT/tests/integration/golden" \
  --merge-candidate "$(git rev-parse HEAD)"
check "the committed map passes the closure" "0" "$RC"
if printf '%s' "$OUT" | grep -q "frame-source closure: every file a declared source reaches is owned"; then
  ok "says the closure is owned"
else
  bad "says the closure is owned"; printf '%s\n' "$OUT" | tail -5
fi

echo ""
echo "=== #2617: a map-only tree is judged on the map, not failed for frames ==="
# The committed record with the map kept and the frames absent is option 1's public
# shape. It used to fail with one "no frame at …" per screen, which reads as 25 lost
# files. The split says instead: the map was judged, the pixels were not.
#
# This uses a copy of the provenance repo because its paths ARE the committed record
# (REPO_ROOT is the copy's own directory), so `judging_committed_record` is true and
# the split applies. A synthetic --record/--golden-dir is still required to carry
# frames: a fixture with no frames is a broken fixture, and that arm (above) still fails.
S_MAP="$WORK/map-only"
cp -r "$S_PROV" "$S_MAP"
rm -f "$S_MAP/tests/integration/golden/"*_frame_*.raw \
      "$S_MAP/tests/integration/golden/"*_frame_*.png
prov_record "$S_MAP/tests/integration/golden/golden.json" "$PROV_ANCHOR" "$PROV_SHA2"
map_run() {
  OUT="$(python3 "$S_MAP/tests/unit/check_golden_fixtures.py" \
    --record "$S_MAP/tests/integration/golden/golden.json" \
    --golden-dir "$S_MAP/tests/integration/golden" 2>&1)"; RC=$?
}
map_run
check "a map-only record exits 0 after judging the map" "0" "$RC"
if printf '%s' "$OUT" | grep -q "map-only record"; then
  ok "says it found a map-only record"
else
  bad "says it found a map-only record"; printf '%s\n' "$OUT" | head -8
fi
if printf '%s' "$OUT" | grep -q "MAP VERIFIED, PIXELS NOT RECORDED"; then
  ok "says the map was verified and the pixels were not"
else
  bad "says the map was verified and the pixels were not"; printf '%s\n' "$OUT" | tail -8
fi
if printf '%s' "$OUT" | grep -q "no frame at"; then
  bad "a map-only tree is reported as 25 missing frames"
else
  ok "a map-only tree is not reported as missing frames"
fi
if printf '%s' "$OUT" | grep -q "Checking golden anchors"; then
  ok "the anchor half still ran (it needs the map, not the frames)"
else
  bad "the anchor half did not run"; printf '%s\n' "$OUT" | tail -8
fi
if printf '%s' "$OUT" | grep -q "No build/pixels pair was judged"; then
  ok "says check 8 was not judged rather than silently omitting it"
else
  bad "check 8's omission is silent"; printf '%s\n' "$OUT" | tail -8
fi

# THE TEETH: the map half must still bite where no frame exists. Break the map and the
# same map-only run fails — otherwise "the map is judgeable" would be a claim, not a check.
python3 - "$S_MAP/tests/integration/golden/golden.json" <<'MAP_BREAK_PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
del d["screens"]["menu"]["sources"]
json.dump(d, open(p, "w"), indent=2)
MAP_BREAK_PY
map_run
check "a broken map still fails on a map-only tree" "1" "$RC"
if printf '%s' "$OUT" | grep -q "declares no .sources."; then
  ok "names the map defect, not a missing frame"
else
  bad "names the map defect"; printf '%s\n' "$OUT" | head -8
fi

# And absent is the other side of the split: neither half is judgeable, so exit 3.
mv "$S_MAP/tests/integration/golden/golden.json" "$S_MAP/tests/integration/golden/moved.json"
OUT="$(python3 "$S_MAP/tests/unit/check_golden_fixtures.py" \
  --record "$S_MAP/tests/integration/golden/golden.json" \
  --golden-dir "$S_MAP/tests/integration/golden" 2>&1)"; RC=$?
check "an absent record exits 3 (nothing was judged)" "3" "$RC"
if printf '%s' "$OUT" | grep -q "neither the map nor frames are judgeable"; then
  ok "says neither half is judgeable"
else
  bad "says neither half is judgeable"; printf '%s\n' "$OUT" | head -8
fi

echo ""
echo "=== $tests checks: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ] || exit 1
