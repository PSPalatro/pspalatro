#!/usr/bin/env python3
"""Verify the committed golden fixtures are self-consistent and their anchors are real (#1511, #1534).

CI cannot compare the golden frames: the game needs the licensed `.love` archive
to boot past init, so the workflow's golden step SKIPs by design and no PR or
main push checks a single pixel. This check covers what needs no runtime:

  1. every screen recorded in `golden.json` has its committed `.raw`;
  2. each `.raw` is the full 480x272 RGBA frame (522240 bytes), not a truncated
     or partially-committed blob;
  3. each `.raw`'s sha256 equals the `sha256` recorded for it — the provenance
     pair the capture harness checks at capture time and nothing checks after;
  4. the set is mutually distinct, via the shipped `check_distinct.py`, so the
     gate cannot be comparing a screen against itself;
  5. **each golden's anchor commit is real and on the integration line**, and the
     recorded gate parameters match the gate the harness actually runs (#1534);
  6. **the commits since each anchor that touch that screen's declared sources
     are named** (#1600) — the report, not a gate;
  7. **each committed preview decodes to its own `.raw`** (#1728) — RGB for RGB,
     with no decoder but `zlib` and `struct`;
  8. **each recorded `game_build` could have produced the bytes committed beside
     it** (#1997) — the provenance pair the capture harness writes together must
     still agree about *when* the frame was rendered.

Check 5 is why this file grew. #1534 asked why the `settings` golden was 49%
wrong for forty commits while nothing tripped: the sweep does include the screen,
the harness does exit on the pixel ratio, and CI does run the comparison — but
the CI step SKIPs without the licensed archive, so the pixel verdict only ever
happens in a checkout that has a runtime. Nothing tracked *whether anyone had
run it*, or how old each golden's anchor was, so a stale golden was trusted
precisely because it was green.

What can be established without a runtime is the anchor's standing: the commit
each golden pins must exist here, and must be reachable from the integration
line. The record's own `provenance` documents why that matters — it had to be
re-anchored by hand because a previous record was tied to "a build of the
retired developer line whose commit no longer exists in this repository, so
nothing could verify it".

A missing integration ref and a diverged anchor are reported differently
(#1559): "could not judge" is not "not on the line", and a check that conflates
them answers nothing.

Which ref that is is *resolved*, not assumed (#1606). This check used to default
`--integration` to the name `github/main`, which made `make test` red in every
checkout whose remote for the canonical repository is named `origin` — the
board's default checkout, CI's `actions/checkout`, and therefore every parallel
worker's worktree — while the authoring lane stayed green. A remote's *name* is a
convention; its URL is the fact (docs/project/GIT_WORKFLOW.md, #1559), so the
default resolves the canonical repository by URL first and falls back to the
names the repo documents. When no integration ref resolves at all and none was
named explicitly, the anchors are skipped with a loud warning instead of failing
the suite: the check's own diagnostic already says a missing ref is not a
diverged anchor, and the exit code now agrees with that sentence. A ref *named
explicitly* that does not resolve is still a failure — the caller asked for it,
and silence there would hide a typo'd gate.

It still does NOT verify rendering, and says so: a frame that is wrong but
consistently recorded passes here exactly as it passes a tolerance comparison.
The per-screen *age* is printed on every run — that is the number the forty
commits never showed anyone.

Check 6 is the answer #1600 asked for, and it is deliberately **a report, not a
gate**. A golden whose anchor predates commits that touch its own screen is
*presumed stale* (that is what the forty commits were), and the honest question
is whether that should fail a build. It should not, here: the only way to clear
the failure is to re-record, and re-recording needs a runtime CI does not have —
so a hard gate would turn "this PR touched `ui_settings.c`" into a red job that
no CI run can ever clear, and the project would waive it every time. So the
commits since the anchor that touch the screen's declared `sources` are named,
with the re-record command, and nothing blocks. This is the middle ground
CHG-1600 records; making it fatal stays a process decision, with the waiver file
it would need.

`sources` is **curated per screen, not derived**: the port's draw path is not
statically the screen's file, so each screen declares the files whose change
moves *that screen's* frame. Shared draw infrastructure lives in the record's
`shared_infra` list (#2565/#2602) — shared files span screens, so scope claims the
screens whose closure reaches them rather than widening by declaration.
The closure check (``frame_source_closure``)
is the thing that says whether a file is in no bucket at all. Over-declaring is the
safe direction: a false positive costs a comparison, never a record. What the source map is *for* is the
screen-specific commit nobody re-recorded — `5c26290d`, which took the `settings`
frame 2,616 px out of tolerance, touched `src/ui/ui_settings.c` and nothing else
in that screen's list.

A declared source that names nothing is a failure, not a silence: it would print
"0 commits since its anchor touch it" for a screen whose file had been renamed
away, which reads like a verdict. So every source must be present in this tree
(a file, or a directory if the screen's code is honestly a directory).

Check 7 is #1728, and it is the same class as check 3 one artifact over. The
`.png` is documented in `tests/integration/golden/README.md` as the
"human-viewable preview (for @art-director / visual review)" — the only half of a
golden a human can read without a decoder — and until now nothing asserted it:
the harness compares captures with the `.raw`, and checks 1-4 compare the record
with the `.raw`. Two of the ten previews had drifted (194 and 484 differing RGB
pixels, each dated to a `.raw` re-record that skipped it), which left a document
that quietly misdescribes a shipping frame in the one review path it exists for.
`make test` was green throughout.

Three things about it are deliberate:

- **RGB, never RGBA.** The dump's alpha channel is 0 where the preview's is 255,
  so an RGBA equality would fail on all ten previews and be turned off. Alpha
  carries no information here: the frame is opaque on screen, and the preview
  encoder drops the channel. Compare the first three bytes of each pixel.
- **No Pillow.** The harness's preview writer is a PIL snippet wrapped in `|| true`,
  so it is best-effort by construction (a checkout without Pillow re-records the
  `.raw` and silently leaves the old preview behind) — but a *gate* that needs
  Pillow is a gate that reads "cannot judge" as "clean" on the machines that lack
  it. `zlib` + `struct` is enough for the PNG the harness writes, so the check has
  no dependency the interpreter does not already have, and it agrees with Pillow
  pixel-for-pixel on the committed set (measured).
- **It is a gate, not a report** — unlike check 6. Nothing about it needs a
  runtime: the `.raw` is the truth and the preview is derived from it, so the fix
  is a regeneration anyone can run. A preview that is missing, undecodable,
  the wrong size, or a different frame fails.

Check 8 is #1997, and it is the check that makes the other two readable. A
golden whose anchor is old may be DRIFTED (its screen moved, nobody re-recorded)
or MIS-RECORDED (the frame was re-recorded, the pixels are current, and the
`game_build` label was left naming the older build). Both print "presumed stale"
in check 6's report, and the two call for opposite responses: re-record the first,
and *do not* re-record the second — re-recording it would overwrite a correct
baseline and destroy the evidence that it was correct. So check 8 asks a question
that needs no runtime and no pixel: **could the recorded build have rendered these
bytes at all?** If a commit touching the screen's declared `sources` landed between
the recorded build and the commit that last wrote the `.raw`, it could not — the
recorded build's tree does not contain that code. That is fatal. If nothing that
draws the screen moved in the window, the old anchor is the normal, correct state
of a golden whose screen has not changed, and it passes — which is why this is not
"how old is the anchor", a number check 6 already prints on purpose.

It reads the `.raw` and not the `.png` deliberately. The `.raw` is the frame and
the artifact the harness writes `game_build` beside; on this tree the two are last
touched by the same commit for all eleven screens, so judging both would decide the
same eleven questions twice. If that ever stops being true the `.png`'s own
half-life is check 7's subject (it must decode to its `.raw`), and the divergence
shows up there as a pixel difference rather than as a second provenance verdict.

Known-mislabelled screens are listed in `golden.json`'s `provenance_waivers`, in
the record itself rather than here, so the list is reviewable beside the labels it
qualifies and a re-record retires its own entry. An empty object is the goal.

Written in Python rather than the sibling shell guards because the work is JSON,
byte counts and hashing, and `shasum`/`sha256sum` differ between this host and
the Linux runner.

Usage:
  check_golden_fixtures.py [--record PATH] [--golden-dir PATH] [--integration REF]
  (defaults: the committed record and fixtures; the integration ref is resolved —
   the canonical repository by URL, then `github/main`, then `origin/main` — and
   never read off one remote's *name*, #1606)
"""

import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import zlib

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GOLDEN_DIR = os.path.join(REPO_ROOT, "tests", "integration", "golden")
RECORD = os.path.join(GOLDEN_DIR, "golden.json")
SMOKE = os.path.join(REPO_ROOT, "tests", "integration", "ppsspp_headless_smoke.sh")
PORT_MAIN = os.path.join(REPO_ROOT, "src", "main.c")
WIDTH, HEIGHT = 480, 272
FRAME_BYTES = WIDTH * HEIGHT * 4

# The preview's colour types the decoder reads, and the RGB byte order it emits:
# the harness writes RGB (2) via `convert("RGB")`; RGBA (6) is accepted because the
# alpha channel is the trap, not the frame (#1728).
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PNG_CHANNELS = {2: 3, 6: 4}

# The anchor a golden's `game_build` carries. The capture harness records
# `git describe --tags --always` output (line 340 of ppsspp_headless_smoke.sh),
# so the live shape is `v<tag>-<distance>-g<sha>` — a distance from the last
# tag, not a commit count, which is why only its sha can be judged. The other
# shape, `v<count>_<sha>`, is what `make version` prints and does not currently
# appear in the record; a record written by hand in that form gets its count
# cross-checked against `git rev-list --count`. Both name a commit.
ANCHOR_DESCRIBE = re.compile(r"\bv[\d.]+-(\d+)-g([0-9a-f]{7,40})\b")
ANCHOR_COUNT_SHA = re.compile(r"\bv(\d+)_([0-9a-f]{7,40})\b")


def recorded_anchor_sha(game_build):
    """The commit a `game_build` string names, or None when it names none.

    The `g` in `v0.14.2-1303-gf8f93c59` is `git describe`'s marker, not part of
    the sha — the anchor is `f8f93c59`. Group 2 of both patterns is that sha, so
    the prefix is consumed rather than compared (#1997). Reading the wrong span
    here does not fail loudly: `git cat-file -e g<sha>` fails for every screen at
    once and reads like "no anchor exists here" rather than a parse error.
    """
    if not game_build:
        return None
    m = ANCHOR_DESCRIBE.search(game_build) or ANCHOR_COUNT_SHA.search(game_build)
    return m.group(2) if m else None


def build_number_screens(record):
    """Screens whose frame draws the derived build number (#2567).

    The build number is `git rev-list --count HEAD`, so a commit-count change moves
    these frames even when no declared source changed. One list in golden.json keeps
    the scope derivation and the staleness reports from naming different screens.
    """
    if not isinstance(record, dict):
        return []
    screens = record.get("screens") or {}
    raw = record.get("build_number_screens")
    if not isinstance(raw, list):
        return []
    return [name for name in raw if isinstance(name, str) and name in screens]


def build_number_screen_problems(record):
    """Validate the optional build_number_screens map field (#2567)."""
    raw = record.get("build_number_screens")
    if raw is None:
        return []
    if not isinstance(raw, list) or not all(isinstance(n, str) and n for n in raw):
        return ["`build_number_screens` must be a list of screen names"]
    problems = []
    screens = record.get("screens") or {}
    seen = set()
    for name in raw:
        if name in seen:
            problems.append("`build_number_screens` names %s twice" % name)
        seen.add(name)
        if name not in screens:
            problems.append("`build_number_screens` names %r, which golden.json does not record"
                            % name)
    return problems

# How many commits of one screen's source drift are named before the report says
# "… and N more" (#1600). The count is always the whole truth; the list is a
# pointer to the commits, not a substitute for reading them.
MAX_DRIFT_SHOWN = 5

# The integration line has ONE owner: scripts/lib/mainline.sh (#2462). This check
# used to carry its own candidate list (canonical remote by URL, then github/main,
# then origin/main) and its own shadow rule — two implementations of one doctrine,
# free to drift. It now asks the resolver and reads its record; the URL test and the
# precedence live there, where every other caller also reads them (#1606, #2328).
MAINLINE_LIB = os.path.join(REPO_ROOT, "scripts", "lib", "mainline.sh")
DEFAULT_BRANCH = "main"


def fail(msg):
    print("  FAIL %s" % msg)
    return 1


NOT_RECORDED_RC = 3


def record_state(golden_dir):
    """recorded | map-only | absent — the same three states as scripts/lib/golden-record.sh (#2617)."""
    if not os.path.exists(os.path.join(golden_dir, "golden.json")):
        return "absent"
    try:
        names = os.listdir(golden_dir)
    except OSError:
        names = []
    return "recorded" if any(n.endswith(".raw") for n in names) else "map-only"


def judging_committed_record(args):
    """True when this run is judging the tree's committed record, not a synthetic fixture."""
    return (os.path.abspath(args.record) == os.path.abspath(RECORD)
            and os.path.abspath(args.golden_dir) == os.path.abspath(GOLDEN_DIR))


def not_recorded(golden_dir, screens=None):
    """Print the third state and return its exit code: no assertion was made (#2617)."""
    state = record_state(golden_dir)
    expected = len(screens or {})
    print("NOT RECORDED HERE: check-golden-fixtures made no assertion — the golden record "
          "is not in this tree.")
    if state == "map-only":
        print("  map:    %s is present (%d screens) — the map is judgeable."
              % (os.path.join(golden_dir, "golden.json"), expected))
        print("  frames: 0 of %d '<screen>_frame_120.raw' anchors present — pixels are not."
              % expected)
    else:
        print("  map:    %s is absent — neither the map nor frames are judgeable."
              % os.path.join(golden_dir, "golden.json"))
    print("  This is not a broken tree: the frames are captures of game art, so they are not")
    print("  published. Nothing here was verified, and nothing here failed.")
    print("  To record: put a licensed copy at 'Balatro V0.11/game.love'")
    print("  (tests/integration/golden/README.md, 'Running it locally'), then")
    print("  'make golden-update GOLDEN_UPDATE_ARGS=--all'.")
    print("  exit 3 = not recorded here · 1 = judged and failed · 2 = could not run")
    return NOT_RECORDED_RC


def print_map_only_header(golden_dir, screens):
    """Say which half of the record this run judges, before judging it (#2617).

    The header is printed where the frames would have been checked, so the split is
    visible in the output rather than inferred from the absence of 25 `ok` lines.
    """
    print("  NOTE map-only record (#2617): the map is judgeable; the frames are not in this tree.")
    print("    map:    %s — %d screen(s). Declared sources, closure, anchors,"
          % (os.path.join(golden_dir, "golden.json"), len(screens)))
    print("            sweep coverage and the gate parameters are judged below.")
    print("    frames: 0 of %d '<screen>_frame_120.raw'. Checks 1-4 (bytes, sha256,"
          % len(screens))
    print("            distinctness), 7 (previews) and 8 (build/pixels provenance) do NOT run.")
    print("            Nothing here fails for want of a frame; a pixel verdict needs the frames.")


def git(*args):
    """Run git in the repository this check belongs to; (stdout, returncode)."""
    proc = subprocess.run(["git"] + list(args), cwd=REPO_ROOT,
                          capture_output=True, text=True)
    return proc.stdout.strip(), proc.returncode


def mainline_record(*args):
    """(state, name, full, source, reason) from the shared resolver.

    The record is tab-separated and every field is positional, so an empty name or
    full ref (the MISSING state has both) still lands in the right slot.
    """
    if not os.path.exists(MAINLINE_LIB):
        return "MISSING", "", "", "", "scripts/lib/mainline.sh is missing — cannot resolve the integration line"
    proc = subprocess.run(["bash", MAINLINE_LIB, "integration"] + list(args),
                          cwd=REPO_ROOT, capture_output=True, text=True)
    fields = (proc.stdout.rstrip("\n").split("\t") + [""] * 5)[:5]
    return tuple(fields)


def choose_integration(explicit):
    """Pick the ref to judge the anchors against — by asking the resolver.

    Returns (full_ref, name, source, tried, shadow_note), the shape the report
    below was written against. `full_ref` is None when nothing resolved; `source`
    then carries the refusal reason (which names the candidates tried).
    `shadow_note` is the resolver's one documented shadow refusal (#1470).
    """
    rec = mainline_record(explicit) if explicit else mainline_record()
    state, name, full, source, reason = rec
    if state == "OK" and full:
        return full, name, source, [name], None
    if state == "SHADOWED":
        # The record still names the remote-tracking ref, but a gate must not judge
        # through a name a local branch has taken (#1470).
        return None, name or explicit, reason, [name or explicit], reason
    tried = [name] if name else []
    return None, name or explicit, reason, tried, None


def source_problems(name, declared):
    """Problems with one screen's declared `sources`, or [] when it is usable (#1600).

    A source that names nothing is worse than a missing one: the drift report
    would print "0 commits since its anchor touch its declared sources" for a
    screen whose file had been renamed away, and that reads like a verdict. So
    every entry must be a repo-relative path that is present in this tree.
    """
    if declared is None:
        return ["%s: the record declares no `sources`, so the commits since its anchor cannot be "
                "attributed to the code that draws it and nothing would ever report it going "
                "stale (#1600)" % name]
    if not isinstance(declared, list):
        return ["%s: `sources` is a %s, not a list of repo paths (#1600)"
                % (name, type(declared).__name__)]
    if not declared:
        return ["%s: `sources` is empty, so nothing is watched for this screen (#1600)" % name]

    problems = []
    for entry in declared:
        if not isinstance(entry, str) or not entry.strip():
            problems.append("%s: `sources` carries %r, which is not a repo path" % (name, entry))
            continue
        rel = entry.strip()
        if os.path.isabs(rel) or rel.startswith("..") or "/../" in rel:
            problems.append("%s: `sources` names %r — sources are repo-relative paths, and this "
                            "one points outside the tree" % (name, rel))
            continue
        if not os.path.exists(os.path.join(REPO_ROOT, rel)):
            problems.append("%s: `sources` names %r, which is not in this tree — a source matching "
                            "no file silently stops watching the screen (#1600)" % (name, rel))
    return problems


# ── the frame-source closure (#2565) ────────────────────────────────────────
# Declaring what draws a screen is only half a rule: nothing said which files MUST
# be declared, so three files a screen's own code reaches were owned by nobody
# (`ui/panel.c`, `hand_layout.c`, `game.c`) and a derived scope silently skipped the
# screens they move. #2565 measured it: a change moved `pause` (5,116 px) and
# `deck_info` (1,819 px) and the scope compared neither, because no screen declares
# the files that move them and neither is in the compare path's core set.
#
# The closure is the other half. A `src/` file is a frame source if a declared
# source reaches it: a `.c` whose top-level functions a declared source calls, or a
# `.h` a declared source includes. One hop, deliberately: two would pull in the
# whole tree through `global.h`, and the point is to catch a file a screen's own
# code uses, not to build a call graph. It is a net, not a proof — a file reached
# only through a function pointer escapes it — and its failure direction is safe:
# naming a file that turns out not to matter costs a comparison, never a record.

# A record that describes fewer screens than this is a fixture, not the map (#2565).
CLOSURE_MIN_SCREENS = 5

FRAME_SYMBOL_RE = re.compile(
    r"\b(graphics_|ui_draw|ui_build|ui_button|ui_label|ui_image|ui_zstack|ui_hbox|ui_vbox"
    r"|draw_|sprite_|card_draw|game_draw)")
# A file that paints through no draw call can still move a frame by writing a card's
# transform — `game.c` positions the played and scored rows and references no draw
# symbol, which is why the `no_frame` claim is checked against this too. The list is
# not a proof of "cannot paint" (a pure-geometry file like `hand_layout.c` writes
# nothing and is caught by being called instead); it rejects the claims the source
# can refute, and the rest is a judgement recorded in the data where it can be read.
WRITES_FRAME_RE = re.compile(
    r"\.draw\.(final_[xy]|angle|scale|alpha|x|y)\s*=|_spring\.target\s*=")
INCLUDE_RE = re.compile(r'#include\s+"([^"]+)"')
DEF_RE = re.compile(r'^[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{', re.M)


def strip_comments_and_strings(text):
    """C source without comments or string literals, so a name in a comment is not a call."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    return re.sub(r'"(\\.|[^"\\])*"', '""', text)


def src_files():
    """Every src/**/*.c|h in the tree, repo-relative, sorted."""
    out = []
    for dirpath, _dirs, files in os.walk(os.path.join(REPO_ROOT, "src")):
        for f in files:
            if f.endswith((".c", ".h")):
                out.append(os.path.relpath(os.path.join(dirpath, f), REPO_ROOT))
    return sorted(out)


def include_reaches(includer, inc, target):
    """Whether `includer`'s `#include "inc"` resolves to `target` (a repo-relative path).

    Both builds put `src/` and the repo root on the include path, and every source in
    this tree is compiled from its own directory — so an include resolves against the
    includer's directory, the repo root, and `src/`. Testing only the includer's
    directory missed every `#include "ui/panel.h"`: the closure said 25 headers were
    owned and they were in no bucket at all (#2565 review).
    """
    inc = inc.strip()
    here = os.path.dirname(includer)
    for cand in (os.path.join(here, inc), inc, os.path.join("src", inc)):
        if os.path.normpath(cand) == target:
            return True
    return False


def frame_source_closure(screens, shared_infra, no_frame):
    """The closure, split into what is owned and what is not.

    Returns (unowned, pulled_by): `unowned` is every file in the closure that is
    neither declared by a screen nor on one of the two exemption lists, and
    `pulled_by` names, for each, the declared source that reaches it — the
    evidence a fix needs.
    """
    declared = {f for v in screens.values() for f in ((v or {}).get("sources") or [])}
    exempt = set(shared_infra) | set(no_frame)
    texts, raw = {}, {}
    for f in src_files():
        with open(os.path.join(REPO_ROOT, f), encoding="utf-8", errors="ignore") as fh:
            text = fh.read()
        raw[f] = text  # includes live in string literals; the stripped text has them as ""
        texts[f] = strip_comments_and_strings(text)

    unowned, pulled_by = {}, {}
    for f, text in texts.items():
        if f in declared or f in exempt:
            continue
        # #2602: one reachability view. screens_reaching() is the same helper the
        # golden scope uses, so the checker and scope cannot disagree about an
        # indirectly included header or a called function.
        if not screens_reaching(screens, f):
            continue
        if f.endswith(".h"):
            why = None
            for df in sorted(declared):
                if df not in raw:
                    continue
                for m in INCLUDE_RE.finditer(raw[df]):
                    if include_reaches(df, m.group(1), f):
                        why = "included by %s" % df
                        break
                if why:
                    break
            unowned[f] = why or "reached by the include closure of a declared source"
        else:
            why = None
            for fn in sorted(set(DEF_RE.findall(text))):
                pat = re.compile(r"(?<![\w.>])%s\s*\(" % re.escape(fn))
                hit = sorted(df for df in declared if df in texts and pat.search(texts[df]))
                if hit:
                    why = "%s() called by %s" % (fn, hit[0])
                    break
            unowned[f] = why or "called by a declared source"
    for f, why in unowned.items():
        pulled_by[f] = why
    return sorted(unowned), pulled_by


def include_closure(roots):
    """Every repo-relative path in the recursive `#include "..."` closure of roots."""
    seen = set()
    stack = [r.strip() for r in roots if isinstance(r, str) and r.strip()]
    while stack:
        p = stack.pop()
        if p in seen or not os.path.exists(os.path.join(REPO_ROOT, p)):
            continue
        seen.add(p)
        try:
            with open(os.path.join(REPO_ROOT, p), encoding="utf-8", errors="ignore") as fh:
                text = fh.read()
        except OSError:
            continue
        for m in INCLUDE_RE.finditer(text):
            inc = m.group(1).strip()
            here = os.path.dirname(p)
            for cand in (os.path.normpath(os.path.join(here, inc)),
                         os.path.normpath(inc),
                         os.path.normpath(os.path.join("src", inc))):
                if os.path.exists(os.path.join(REPO_ROOT, cand)):
                    stack.append(cand)
                    break
    return seen


def screens_reaching(screens, target):
    """Screens whose declared sources reach `target` (#2602).

    Headers are reached through the recursive include closure; `.c` files through
    the one-hop top-level call relation used by the fixture closure. A screen
    that declares `target` itself always reaches it.
    """
    decl_by_screen = {k: [s.strip() for s in ((v or {}).get("sources") or []) if isinstance(s, str)]
                      for k, v in screens.items()}
    if target.endswith((".h", ".hpp")):
        return sorted(k for k, sources in decl_by_screen.items()
                      if target in include_closure(sources))
    target_path = os.path.join(REPO_ROOT, target)
    if not os.path.exists(target_path):
        return []
    try:
        with open(target_path, encoding="utf-8", errors="ignore") as fh:
            target_text = strip_comments_and_strings(fh.read())
    except OSError:
        return []
    patterns = [re.compile(r"(?<![\w.>])%s\s*\(" % re.escape(fn))
                for fn in sorted(set(DEF_RE.findall(target_text)))]
    texts = {}
    reach = set()
    for name, sources in decl_by_screen.items():
        if target in sources:
            reach.add(name)
            continue
        for src in sources:
            if src not in texts:
                try:
                    with open(os.path.join(REPO_ROOT, src), encoding="utf-8", errors="ignore") as fh:
                        texts[src] = strip_comments_and_strings(fh.read())
                except OSError:
                    texts[src] = ""
            if any(pat.search(texts[src]) for pat in patterns):
                reach.add(name)
                break
    return sorted(reach)


def propose_owners(screens, target):
    """The screens that should own `target`: every screen declaring a source that reaches it.

    Derived from the same evidence the guard uses, so the proposal and the verdict
    cannot disagree about why a file is unowned. Over-declaring is the safe
    direction (a false positive costs a comparison, never a record), which is why
    this returns the union of the callers' screens rather than picking one.
    """
    return screens_reaching(screens, target)


def closure_problems(screens, shared_infra, no_frame):
    """Every file a declared source reaches that no bucket owns, and every
    `no_frame` claim that does not hold (#2565).

    The `no_frame` claim is policed rather than trusted: a file listed there must
    reference no frame symbol, because "this cannot move a frame" is a judgement
    the source can check. A `hand_layout.c` in that list would fail here, which is
    the point — it moves the hand and must be declared.
    """
    problems = []
    for f in sorted(no_frame):
        path = os.path.join(REPO_ROOT, f)
        if not os.path.exists(path):
            problems.append("`no_frame` names %r, which is not in this tree" % f)
            continue
        with open(path, encoding="utf-8", errors="ignore") as fh:
            text = strip_comments_and_strings(fh.read())
        hit = FRAME_SYMBOL_RE.search(text) or WRITES_FRAME_RE.search(text)
        if hit:
            problems.append("`no_frame` names %s, which references %r — a file that paints or "
                            "positions cannot be exempt from the map; declare it for the screens "
                            "it moves or put it on `shared_infra`" % (f, hit.group(0)))

    unowned, pulled_by = frame_source_closure(screens, shared_infra, no_frame)
    for f in unowned:
        problems.append("%s is reached by a declared source (%s) and is in no bucket — declare it "
                        "for the screens it moves, or add it to `shared_infra` (scope by closure) "
                        "or `no_frame` (references no frame symbol)" % (f, pulled_by[f]))
    return problems


def source_drift(anchor, integration, paths):
    """The commits in `<anchor>..<integration>` touching `paths`, newest first.

    Returns None when git itself failed (the map was not judged), which is not
    the same as empty output: "nothing has touched this screen since its anchor"
    is a fact worth printing, and is only true if the query ran.
    """
    out, rc = git("log", "--no-merges", "--format=%h\t%s",
                  "%s..%s" % (anchor, integration), "--", *paths)
    if rc != 0:
        return None
    touched = []
    for line in out.splitlines():
        short, _, subject = line.partition("\t")
        if short.strip():
            touched.append((short.strip(), subject.strip()))
    return touched


def bytes_landing_commit(golden_dir, name, frame_index):
    """The commit that last wrote this screen's committed `.raw`, or None.

    None means git could not name it — a `.raw` that is not in this repository's
    history, which is "nothing was established", never "nothing is wrong" (#1997).
    The path is derived from `--golden-dir`, not hardcoded: the selftest judges a
    synthetic fixture in a scratch checkout, and a hardcoded path would silently
    answer for the REAL goldens in this tree while the arms believed they were
    measuring their own.
    """
    path = os.path.join(golden_dir, "%s_frame_%d.raw" % (name, frame_index))
    rel = os.path.relpath(os.path.abspath(path), REPO_ROOT)
    if rel.startswith(".."):
        return None  # outside this repository: nothing here to judge against
    out, rc = git("log", "-1", "--format=%H", "--", rel)
    return out.strip() if rc == 0 and out.strip() else None


def rerecord_command(screen, sweep, update_var):
    """The re-record invocation for one screen, derived from the Makefile (#1602).

    `golden-update` forwards $(GOLDEN_UPDATE_ARGS), so a trailing `GOLDEN_SCREENS=`
    assignment is ignored and the script would re-record every screen; the variable
    is named explicitly because the checker cannot know it is called that.
    """
    target = "%s:%s" % (screen, sweep.get(screen, "<RENDER_TEST_SCREEN>"))
    if update_var:
        return "make golden-update %s='--screens \"%s\"'" % (update_var, target)
    return "bash scripts/golden-update.sh --screens \"%s\"" % target


def decode_png(path):
    """Decode an 8-bit, non-interlaced RGB/RGBA PNG to (width, height, rgb bytes).

    Standard library only — `zlib` for the IDAT stream, `struct` for the chunk
    headers — because a gate must not depend on Pillow being installed to judge a
    committed file (#1728). It reads exactly the shape the harness's preview writer
    produces; anything else raises ValueError with the reason, and a caller that
    cannot decode a preview must report that, never skip it.
    """
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:8] != PNG_SIGNATURE:
        raise ValueError("not a PNG (signature missing)")
    pos, idat, header, saw_iend = 8, bytearray(), None, False
    while pos + 8 <= len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        crc = data[pos + 8 + length:pos + 12 + length]
        if len(body) != length or len(crc) != 4:
            raise ValueError("chunk %r is truncated" % ctype)
        (recorded_crc,) = struct.unpack(">I", crc)
        if zlib.crc32(ctype + body) & 0xFFFFFFFF != recorded_crc:
            raise ValueError("chunk %r has a bad CRC" % ctype)
        pos += 12 + length
        if ctype == b"IHDR":
            if length != 13:
                raise ValueError("IHDR is %d bytes, not 13" % length)
            header = struct.unpack(">IIBBBBB", body)
        elif ctype == b"IDAT":
            idat += body
        elif ctype == b"IEND":
            saw_iend = True
            break
    if header is None:
        raise ValueError("no IHDR chunk")
    width, height, depth, color, _compression, _filter, interlace = header
    if depth != 8:
        raise ValueError("bit depth %d — only 8 is read" % depth)
    if color not in PNG_CHANNELS:
        raise ValueError("colour type %d — only RGB (2) and RGBA (6) are read" % color)
    if interlace:
        raise ValueError("interlaced PNG")
    if not saw_iend:
        raise ValueError("no IEND chunk (truncated file)")
    if not width or not height:
        raise ValueError("degenerate %dx%d image" % (width, height))
    try:
        raw = zlib.decompress(bytes(idat))
    except zlib.error as exc:
        raise ValueError("IDAT does not decompress: %s" % exc)
    channels = PNG_CHANNELS[color]
    stride = width * channels
    if len(raw) != (stride + 1) * height:
        raise ValueError("IDAT holds %d bytes, expected %d"
                         % (len(raw), (stride + 1) * height))

    out = bytearray(height * stride)
    previous = bytearray(stride)
    for y in range(height):
        offset = y * (stride + 1)
        ftype = raw[offset]
        line = bytearray(raw[offset + 1:offset + 1 + stride])
        if ftype == 1:  # Sub
            for i in range(channels, stride):
                line[i] = (line[i] + line[i - channels]) & 0xFF
        elif ftype == 2:  # Up
            for i in range(stride):
                line[i] = (line[i] + previous[i]) & 0xFF
        elif ftype == 3:  # Average
            for i in range(stride):
                left = line[i - channels] if i >= channels else 0
                line[i] = (line[i] + ((left + previous[i]) >> 1)) & 0xFF
        elif ftype == 4:  # Paeth
            for i in range(stride):
                a = line[i - channels] if i >= channels else 0
                b = previous[i]
                c = previous[i - channels] if i >= channels else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pred) & 0xFF
        elif ftype != 0:  # None
            raise ValueError("scanline %d has filter type %d" % (y, ftype))
        out[y * stride:(y + 1) * stride] = line
        previous = line

    if channels == 3:
        return width, height, bytes(out)
    rgb = bytearray()
    for i in range(0, len(out), 4):
        rgb += out[i:i + 3]
    return width, height, bytes(rgb)


def preview_verdict(preview_path, raw):
    """Judge one preview against its `.raw`: (ok, message).

    RGB for RGB, and only RGB: the dump's alpha is 0 where the preview's is 255,
    so RGBA equality would fail on every preview by construction (#1728).
    """
    try:
        width, height, preview_rgb = decode_png(preview_path)
    except (OSError, ValueError) as exc:
        return False, ("preview %s is not a readable PNG (%s) — a preview nothing can "
                       "decode is a preview nothing can check"
                       % (os.path.basename(preview_path), exc))
    if (width, height) != (WIDTH, HEIGHT):
        return False, ("preview %s is %dx%d, expected %dx%d — it is not this screen's "
                       "frame" % (os.path.basename(preview_path), width, height, WIDTH, HEIGHT))
    raw_rgb = bytes(b for i in range(0, len(raw), 4) for b in raw[i:i + 3])
    differing = worst = 0
    for i in range(0, len(preview_rgb), 3):
        pixel, want = preview_rgb[i:i + 3], raw_rgb[i:i + 3]
        if pixel != want:
            differing += 1
            worst = max(worst, max(abs(pixel[k] - want[k]) for k in range(3)))
    if differing:
        return False, ("preview %s decodes to %d differing RGB pixel(s) of %d (worst channel "
                       "diff %d) — the committed .png does not show the frame its .raw holds, "
                       "so the one human-readable half of this golden misdescribes a shipping "
                       "frame. Regenerate it from the committed .raw with the encoder the "
                       "harness already uses (tests/integration/ppsspp_headless_smoke.sh, the "
                       "--update-golden preview path), or re-record the screen where a runtime "
                       "exists (#1728)"
                       % (os.path.basename(preview_path), differing, WIDTH * HEIGHT, worst))
    return True, ("preview decodes to its .raw (%d pixels, 0 differing RGB)"
                  % (WIDTH * HEIGHT))


def main(argv=None):
    parser = argparse.ArgumentParser(add_help=True)
    parser.add_argument("--record", default=RECORD)
    parser.add_argument("--golden-dir", default=GOLDEN_DIR)
    parser.add_argument("--integration", default=None,
                        help="the integration ref to judge the anchors against. "
                             "Default: the canonical repository resolved by URL, then "
                             "github/main, then origin/main (#1606). A ref named here "
                             "that does not resolve is a failure; the default finds "
                             "nothing and the anchors are skipped with a warning")
    parser.add_argument("--propose", action="store_true",
                        help="print the classification the closure asks for, and exit 0 (#2565). "
                             "Each unowned file is listed with the screens that declare a caller "
                             "of it, so closing the gap is a paste rather than an investigation")
    parser.add_argument("--merge-candidate", default=None,
                        help="the commit under test (#1912). An anchor that is not on the "
                             "integration line is still ACCEPTED if it is an ancestor of "
                             "this, because a golden re-recorded on a feature branch names "
                             "a commit that only reaches the integration line after the "
                             "merge this check gates, and a commit cannot name itself. "
                             "Omit it and the strict integration-line requirement stands, so "
                             "the default behaviour is unchanged and an anchor on neither "
                             "line still fails")
    args = parser.parse_args(argv)
    merge_candidate = args.merge_candidate
    if merge_candidate:
        # Resolved the same way the anchor's own existence is, so an unresolvable merge
        # candidate cannot silently disable the check — it would accept every anchor as
        # "on the line under test", which is the opposite of what was asked for.
        _, has_commit = git("rev-parse", "--verify", "%s^{commit}" % merge_candidate)
        if has_commit != 0:
            fail("--merge-candidate %s does not resolve to a commit. An unresolvable merge "
                 "candidate must not silently disable the check: it would accept every anchor "
                 "as 'on the line under test'" % merge_candidate)
            return 1
    record_path, golden_dir = args.record, args.golden_dir

    if not os.path.exists(record_path):
        # #2617 prototype: an absent record is not a broken one. It is "not recorded here".
        # A caller naming its own --record/--golden-dir is a test fixture, not this tree.
        if judging_committed_record(args):
            return not_recorded(golden_dir)
        return fail("no fixture record at %s" % record_path)

    with open(record_path) as fh:
        record = json.load(fh)
    screens = record.get("screens") or {}
    frame_index = record.get("frame_index")
    if not screens:
        return fail("%s records no screens" % record_path)
    if not isinstance(frame_index, int):
        return fail("%s has no integer frame_index" % record_path)

    if args.propose:
        unowned, pulled_by = frame_source_closure(screens, record.get("shared_infra") or [],
                                                  record.get("no_frame") or [])
        if not unowned:
            print("every file a declared source reaches is already owned")
            return 0
        for f in unowned:
            print("%s  <- %s" % (f, pulled_by[f]))
        print("")
        print("%d file(s) in no bucket. For each: declare it for the screens below, or add it to "
              "`shared_infra` if its closure spans screens, or to `no_frame` if it references no "
              "frame symbol." % len(unowned))
        for f in unowned:
            owners = propose_owners(screens, f)
            print("  %-42s %s" % (f, ", ".join(owners) if owners else "(no caller's screen found — judge it)"))
        return 0

    # #2617: the record has three states, and this check is split with them. The MAP is
    # judgeable without a frame — declared sources, closure, anchors, sweep coverage and
    # the gate parameters are all git/text facts. The PIXELS are not: checks 1-4 (bytes,
    # sha256, distinctness), 7 (previews) and 8 (could the recorded build have produced
    # the bytes) need the `.raw` and its preview. A tree that ships the map and not the
    # frames (option 1's public shape) used to fail as though 25 frames had been lost;
    # it is now judged on the half it has and told which half it does not.
    #
    # Only the committed record is treated this way. A caller naming its own
    # --record/--golden-dir is a synthetic fixture, and a fixture with no frames is a
    # broken fixture: it still fails.
    committed = judging_committed_record(args)
    state = record_state(golden_dir) if committed else "recorded"
    map_only = committed and state == "map-only"
    if map_only:
        print_map_only_header(golden_dir, screens)

    rc = 0
    if not map_only:
        for name in sorted(screens):
            raw_path = os.path.join(golden_dir, "%s_frame_%d.raw" % (name, frame_index))
            if not os.path.exists(raw_path):
                rc |= fail("%s: no frame at %s" % (name, os.path.basename(raw_path)))
                continue

            with open(raw_path, "rb") as fh:
                blob = fh.read()
            if len(blob) != FRAME_BYTES:
                rc |= fail("%s: %d bytes, expected %d — truncated or partial commit"
                           % (name, len(blob), FRAME_BYTES))
                continue

            digest = hashlib.sha256(blob).hexdigest()
            recorded = (screens[name] or {}).get("sha256")
            if not recorded:
                rc |= fail("%s: record carries no sha256" % name)
                continue
            if digest != recorded:
                rc |= fail("%s: sha256 %s… does not match the record's %s… — the pair was "
                           "committed inconsistently; re-capture with `make golden-update` "
                           "rather than editing either half" % (name, digest[:12], recorded[:12]))
                continue
            print("  ok   %s: %d bytes, sha256 matches the record" % (name, len(blob)))

    if rc:
        return rc

    if not map_only:
        # Pairwise distinctness: reuse the shipped tool, which reads the same files.
        distinct = subprocess.run(
            [sys.executable, os.path.join(golden_dir, "check_distinct.py")] + sorted(screens),
            capture_output=True, text=True)
        sys.stdout.write(distinct.stdout)
        sys.stderr.write(distinct.stderr)
        if distinct.returncode != 0:
            return fail("check_distinct.py exited %d — two goldens are byte-identical, so the "
                        "gate is comparing a screen against itself" % distinct.returncode)

        print("  ok   %d screens mutually distinct" % len(screens))

        # ── check 7: each preview decodes to its .raw (#1728) ────────────────────
        # Runtime-free, and a gate rather than a report (unlike check 6 below): the
        # .raw is the truth and the preview is derived from it, so a drifted preview
        # is a defect whose fix needs no runtime. The preview is the only half of a
        # golden a human can read, and nothing asserted it before this.
        print("")
        print("--- Checking each preview decodes to its .raw (#1728) ---")

        for name in sorted(screens):
            raw_path = os.path.join(golden_dir, "%s_frame_%d.raw" % (name, frame_index))
            preview_path = os.path.join(golden_dir, "%s_frame_%d.png" % (name, frame_index))
            if not os.path.exists(raw_path):
                continue  # already failed above: there is nothing to compare against
            if not os.path.exists(preview_path):
                rc |= fail("%s: no preview at %s — the human-readable half of this golden is "
                           "missing, and the harness's writer is best-effort, so a re-record in a "
                           "checkout without Pillow leaves this behind (#1728)"
                           % (name, os.path.basename(preview_path)))
                continue
            with open(raw_path, "rb") as fh:
                blob = fh.read()
            if len(blob) != FRAME_BYTES:
                continue  # already failed above: a truncated frame is not a comparison
            verdict, message = preview_verdict(preview_path, blob)
            if verdict:
                print("  ok   %s: %s" % (name, message))
            else:
                rc |= fail("%s: %s" % (name, message))

        if rc:
            return rc

    # ── check 6: the declared per-screen sources (#1600) ─────────────────────
    # Validated before the anchors because the drift report below is only
    # meaningful per screen if each screen declared what draws it: a screen with
    # no usable source list is a screen nothing can report on. Runtime-free, so
    # it runs in CI and in a checkout that has no integration ref alike.
    print("")
    print("--- Checking the declared per-screen sources (#1600) ---")

    sources = {}
    for name in sorted(screens):
        declared = (screens[name] or {}).get("sources")
        problems = source_problems(name, declared)
        if problems:
            for problem in problems:
                rc |= fail(problem)
            continue
        sources[name] = [entry.strip() for entry in declared] if isinstance(declared, list) else []
        print("  ok   %s: %d declared source(s)" % (name, len(sources[name])))

    # #2567: the build-number screens are named once, in golden.json, so the scope
    # derivation and this report cannot disagree about which frames the commit-count
    # label moves.
    label_problems = build_number_screen_problems(record)
    for problem in label_problems:
        rc |= fail(problem)
    label_screens = set(build_number_screens(record))
    if not label_problems and "build_number_screens" in record:
        print("  ok   build-number screens: %s" % ", ".join(sorted(label_screens)))

    # #2565: the other half of the rule — which files must BE declared. A file a
    # declared source reaches and no bucket owns is a hole in the map, and a hole
    # is a screen the compare path can silently skip.
    shared_infra = record.get("shared_infra") or []
    no_frame = record.get("no_frame") or []
    if len(screens) < CLOSURE_MIN_SCREENS:
        # The closure judges the MAP. A record with one or two screens is a fixture for
        # another half of this check — the anchors, the previews, a fake repository —
        # and its `src/` tree is not the map's. Saying so beats judging it: the real
        # record carries 25 screens, and its buckets are what the closure reads.
        print("  skip frame-source closure: this record describes %d screen(s), and the closure "
              "judges the map (>= %d)" % (len(screens), CLOSURE_MIN_SCREENS))
    else:
        closure = closure_problems(screens, shared_infra, no_frame)
        for problem in closure:
            rc |= fail(problem)
        if not closure:
            print("  ok   frame-source closure: every file a declared source reaches is owned "
                  "(%d shared-infra, %d no-frame)" % (len(shared_infra), len(no_frame)))

    if rc:
        return rc

    # ── check 8: the recorded build must be one that COULD have produced the bytes ──
    # #1997. Checks 1-7 judge each half of the golden separately and never ask
    # whether the two halves agree about *when* the frame was made. That is what
    # let booster's record name a build 154 commits older than the `.png` it
    # describes, and it is invisible to every check above: the anchor is a real
    # ancestor of main (so check 5 passes), the sha256 matches the committed
    # bytes (check 3), and the preview decodes to them (check 7).
    #
    # The question this asks is NOT "is the anchor old" — an old anchor is the
    # normal, correct state of a golden whose screen has not moved, and #1600
    # already reports that as drift on purpose. It is: **could this build have
    # produced these bytes at all?** If code that draws the screen changed between
    # the recorded build and the commit that last wrote the `.raw`, then the
    # recorded build's tree did not contain that code, so it cannot be the build
    # that rendered the frame — whatever its sha256 says.
    #
    # That distinction is the whole point, and it is what the record could not
    # previously express:
    #
    #   - DRIFTED — anchor is old, no screen-drawing commit since: the pixels are
    #     stale relative to the source and need a re-record. Reported by check 6.
    #   - MIS-RECORDED — a screen-drawing commit landed *and* the bytes were
    #     rewritten while `game_build` still names the pre-change build: the
    #     pixels are current and the label lies. Re-recording would destroy a
    #     correct baseline, which is the mistake this check exists to prevent.
    #
    # Only the second is fatal here. Both print "presumed stale" in the ledger,
    # which is why the two were indistinguishable until now.
    print("")
    print("--- Checking the recorded build could have produced the committed bytes (#1997) ---")

    # #2617: this check reads the commit that last wrote each `.raw`, so with no frame
    # in the tree there is nothing to read. The waiver list below is still judged — it
    # is part of the map and a stale entry is a real defect — but no provenance pair
    # is, and saying nothing would let "could not judge" read as "sound".
    if map_only:
        print("  NOT RECORDED: no '<screen>_frame_120.raw' is in this tree, so the commit that")
        print("  last wrote each frame cannot be read. No build/pixels pair was judged here;")
        print("  this half of the check made no assertion and is not a pass (#2617).")

    # Grandfathered entries, named in the record rather than in this file, so the
    # list of known-mislabelled screens is reviewable in the same place as the
    # labels themselves and a re-record retires its own entry. Keyed by screen;
    # each value must say why it is deferred. An empty list is the goal.
    waivers = record.get("provenance_waivers") or {}
    if waivers and not isinstance(waivers, dict):
        rc |= fail("`provenance_waivers` is a %s, not an object keyed by screen name"
                   % type(waivers).__name__)
        return rc
    for screen in waivers:
        if screen not in screens:
            rc |= fail("`provenance_waivers` names %r, which golden.json does not record — a "
                       "waiver for a screen that does not exist is a stale entry that would "
                       "hide a rename (#1997)" % screen)
    if rc:
        return rc

    unproven = []
    unjudged = []
    for name in ([] if map_only else sorted(screens)):
        entry = screens[name] or {}
        anchor = recorded_anchor_sha(entry.get("game_build"))
        landing = bytes_landing_commit(golden_dir, name, frame_index)
        if not anchor:
            # Check 5 reports an unparseable build string as a failure; do not
            # pile a second verdict about the same string on top of it.
            continue
        if not landing:
            # Not a failure — a `.raw` outside this repository (or with no readable
            # history) leaves nothing to compare. But it is NOT a pass either, and
            # saying nothing would make "could not judge" read exactly like "the
            # provenance is sound", which is the confusion this check exists to end.
            unjudged.append(name)
            print("  SKIP %s: the commit that last wrote this screen's .raw could not be read, "
                  "so whether the recorded build could have produced these bytes was NOT "
                  "judged (#1997)" % name)
            continue

        if anchor == landing:
            print("  ok   %s: game_build names %s, the very commit that wrote these bytes"
                  % (name, anchor[:8]))
            continue

        # Is the recorded build in the landing commit's history at all? run_setup
        # is not: its record half was clobbered by a later merge (#1719's class),
        # so it names a commit that is not an ancestor of the bytes it describes.
        _, anc_rc = git("merge-base", "--is-ancestor", anchor, landing)
        if anc_rc != 0:
            if name in waivers:
                print("  WAIVE %s: game_build %s is not an ancestor of the commit that wrote "
                      "these bytes (%s) — deferred: %s"
                      % (name, anchor[:8], landing[:8], waivers[name]))
                unproven.append((name, "anchor off the bytes' own history"))
                continue
            rc |= fail("%s: game_build names %s, which is NOT an ancestor of %s — the commit "
                       "that last wrote this screen's bytes. The record's build and its pixels "
                       "come from different histories, so the pixels were not rendered by the "
                       "build the record names (#1997). This is the clobbered-record shape "
                       "(#1719): re-record the screen, or restore the record half"
                       % (name, anchor[:8], landing[:8]))
            continue

        # The decisive question: did anything that draws this screen change in the
        # window between the recorded build and the bytes? `sources` is the curated
        # per-screen map (check 6), so this is measured against the same list the
        # drift report uses rather than a second, independent notion of the screen.
        touched = source_drift(anchor, landing, sources.get(name, []))
        if touched is None:
            rc |= fail("%s: could not read the history between the recorded build %s and the "
                       "commit that wrote these bytes (%s), so whether that build could have "
                       "produced them was NOT judged — and 'not judged' is not 'correct' "
                       "(#1997)" % (name, anchor[:8], landing[:8]))
            continue

        if not touched:
            # The honest pass: the anchor is behind, but nothing that draws this
            # screen moved in between, so this build really could have rendered
            # these bytes. This is the state most re-recorded screens are in.
            gap, _ = git("rev-list", "--count", "%s..%s" % (anchor, landing))
            print("  ok   %s: game_build %s is %s commit(s) behind %s — the commit that wrote "
                  "these bytes — but nothing that draws this screen changed in between, so "
                  "the recorded build could have produced these pixels"
                  % (name, anchor[:8], gap or "?", landing[:8]))
            continue

        # A screen-drawing commit landed between the two, and the bytes were
        # rewritten at the end of that window. The recorded build's tree predates
        # the change, so it is not the build that drew them.
        detail = "; ".join("%s %s" % (s, subj[:56]) for s, subj in touched[:3])
        if name in waivers:
            print("  WAIVE %s: game_build %s is %s behind the bytes' commit AND %d commit(s) "
                  "that draw this screen landed in between (%s) — deferred: %s"
                  % (name, anchor[:8], landing[:8], len(touched), detail, waivers[name]))
            unproven.append((name, "%d screen-drawing commit(s) inside the window" % len(touched)))
            continue
        rc |= fail("%s: game_build names %s, but %d commit(s) that draw this screen landed "
                   "between that build and %s — the commit that last wrote these bytes. The "
                   "recorded build's tree does not contain that code, so it CANNOT be the "
                   "build that rendered this frame, whatever the recorded sha256 matches (#1997). "
                   "The pixels here are re-recorded and the label is stale — re-recording again "
                   "would overwrite a correct baseline. Fix the LABEL (re-record, or set "
                   "game_build to the build that actually drew it); do not just re-record"
                   % (name, anchor[:8], len(touched), landing[:8]))

    if unproven:
        print("")
        print("  NOTE %d screen(s) carry a build that cannot have produced their committed bytes, "
              "deferred by `provenance_waivers` in golden.json:" % len(unproven))
        for name, why in unproven:
            print("         %-10s %s" % (name, why))
        print("         Each needs a `make golden-update` re-record in a worktree with a deployed")
        print("         runtime, which this environment does not have. Until then the entry is a")
        print("         known mislabelling, not a passing golden.")

    if rc:
        return rc

    # ── check 5: the anchors, and the gate parameters the record claims ───────
    print("")
    print("--- Checking golden anchors (#1534) ---")

    integration, integration_name, source, tried, shadow_note = choose_integration(args.integration)
    if integration is None and args.integration:
        # A ref the caller named that does not resolve is a failure — silence here would
        # hide a typo'd gate. Distinct from "not on the line": nothing was judged.
        rc |= fail("could not judge the anchors: %s. A missing integration ref is not a "
                   "diverged anchor — nothing was established about these goldens" % source)
        return rc
    if integration is None:
        # No ref was named and none resolves. This check's own diagnostic says a missing
        # integration ref is not a diverged anchor, so the exit code agrees with it: a
        # checkout with no line to judge against is skipped, loudly, rather than failing
        # `make test` on a remote's *name* (#1606).
        print("  WARN %s — SKIPPING the anchor comparison." % source)
        print("       A missing integration ref is not a diverged anchor: no golden is reported "
              "bad here, and nothing was established about them either.")
        print("       fix: `git fetch` a remote that points at the canonical repository "
              "(github.com/scotthawes/PSP-latro), or pass --integration <ref> to judge a "
              "specific line")
        if shadow_note:
            print("  WARN %s" % shadow_note)
    else:
        tip, _ = git("rev-parse", integration)
        if not tip:
            rc |= fail("could not judge the anchors: %s resolved but has no commit"
                       % integration_name)
            return rc
        print("  integration: %s (%s) @ %s — %s"
              % (integration_name, integration, tip[:8], source))
        if shadow_note:
            print("  WARN %s" % shadow_note)

    # The anchor loop below is what the skip above skips: an absent integration ref empties
    # the iteration, so the runtime-free checks after it (sweep coverage, the recorded
    # tolerance/ratio, the seed) still run and still fail for their own reasons.
    ledger = []
    drift = []
    build_label_drift = {}
    for name in (sorted(screens) if integration else []):
        game_build = ((screens[name] or {}).get("game_build") or "").strip()
        if not game_build:
            rc |= fail("%s: record carries no game_build, so its anchor is unrecorded — the "
                       "number of commits it is behind cannot be stated" % name)
            continue

        m = ANCHOR_DESCRIBE.search(game_build)
        describe = bool(m)
        if not m:
            m = ANCHOR_COUNT_SHA.search(game_build)
        if not m:
            rc |= fail("%s: game_build %r names no commit — an anchor that cannot be resolved "
                       "is an anchor nothing can check" % (name, game_build[:60]))
            continue

        recorded_count, sha = m.group(1), m.group(2)

        # The commit must exist here. This is the rot the record's own provenance
        # documents: a golden anchored to a commit that "no longer exists in this
        # repository" could not be verified at all.
        _, exists_rc = git("cat-file", "-e", "%s^{commit}" % sha)
        if exists_rc != 0:
            rc |= fail("%s: anchor commit %s does not exist in this repository — the golden's "
                       "provenance cannot be verified (re-record with `make golden-update "
                       "GOLDEN_UPDATE_ARGS='--screens \"%s:%d\"'`, the form the ledger below "
                       "derives from the recipe — `GOLDEN_SCREENS=` is IGNORED, #1602)"
                       % (name, sha, name, frame_index))
            continue

        # And it must be on the integration line, so the frame it pins is a frame
        # the line can produce — OR on the line being tested (#1912).
        #
        # A golden re-recorded on a feature branch names a commit that only becomes an
        # ancestor of the integration line *after* the merge this check gates, and a
        # commit cannot name itself (amending the anchor in changes its sha). So
        # demanding reachability from the integration ref made `make pre-merge-check`
        # red for a correct change, and green only once the merge had already
        # happened — the gate could not be satisfied by the work it was gating.
        #
        # The fix keeps the teeth for the case this was written for (#1252/#1339: a
        # golden recorded on a line the repo does not build from) and relaxes only
        # the self-reference. An anchor on HEAD is on the line under test, by
        # definition — it is the branch being merged. An anchor on neither is still a
        # diverged anchor and still fails, and it is reported as such rather than
        # being quietly accepted.
        _, anc_rc = git("merge-base", "--is-ancestor", sha, integration)
        on_tested_line = False
        if anc_rc != 0:
            # --merge-candidate is the commit under test. Naming it explicitly is what
            # makes this safe: without it, HEAD is whatever the caller happens to have
            # checked out, which for a detached or unrelated checkout would accept
            # anchors nobody is proposing to merge.
            if merge_candidate:
                _, head_rc = git("merge-base", "--is-ancestor", sha, merge_candidate)
                on_tested_line = (head_rc == 0)
        if anc_rc != 0 and not on_tested_line:
            if merge_candidate:
                rc |= fail("%s: anchor %s is on neither %s nor the line under test (%s) — this "
                           "golden was recorded on a line the repo does not build from "
                           "(#1252/#1339). Re-anchor it before trusting a comparison against it"
                           % (name, sha, integration_name, merge_candidate))
            else:
                rc |= fail("%s: anchor %s is NOT an ancestor of %s — this golden was recorded on a "
                           "line the repo does not build from (#1252/#1339). Re-anchor it before "
                           "trusting a comparison against it" % (name, sha, integration_name))
            continue

        # How far behind the integration line this anchor sits. For an anchor accepted
        # only because it is on the line under test, that count is negative-ahead: the
        # anchor is not yet on the integration line, which is reported rather than
        # folded into a positive staleness number that would read as "old".
        behind, _ = git("rev-list", "--count", "%s..%s" % (sha, integration))
        ledger.append((int(behind or 0), name, game_build, sha, describe))

        # Check 6, the half that answers #1600: the commits since this anchor
        # that touch this screen's own code. Reported, never judged — see the
        # note in the report below.
        touched = source_drift(sha, integration, sources.get(name, []))
        if touched is None:
            rc |= fail("%s: git could not read the history since anchor %s, so the commits that "
                       "touch this screen's declared sources were not judged" % (name, sha))
            continue
        drift.append((len(touched), int(behind or 0), name, touched))

        # #2567: the commit-count label moves these frames even with no source
        # change. Compare the anchor's commit count with the tip's, so a changed
        # build number is reported for the same screen and reason as the scope
        # derivation uses.
        if name in label_screens:
            anchor_count, _ = git("rev-list", "--count", "%s^{commit}" % sha)
            tip_count, _ = git("rev-list", "--count", "%s^{commit}" % integration)
            if anchor_count and tip_count and anchor_count != tip_count:
                build_label_drift[name] = (anchor_count, tip_count)

        if describe:
            # The number in a describe string is a distance from the last tag, not a
            # commit count: reportable, not checkable. Only the sha is judged.
            print("  ok   %s: anchor %s (git-describe string, distance from the last tag) — "
                  "%s commits behind" % (name, sha, behind))
        else:
            real, _ = git("rev-list", "--count", "%s^{commit}" % sha)
            if real and real != recorded_count:
                rc |= fail("%s: game_build says v%s but %s has %s commits — the recorded build "
                           "string and the anchor disagree" % (name, recorded_count, sha, real))
                continue
            print("  ok   %s: anchor %s (build %s) — %s commits behind"
                  % (name, sha, recorded_count, behind))

    if rc:
        return rc

    # The sweep is what decides whether a golden is ever compared: a screen the
    # record knows but no sweep captures can never be judged (#1534). Derive the
    # map from the Makefile rather than keeping a second copy here.
    sweep = {}
    makefile = os.path.join(REPO_ROOT, "Makefile")
    if os.path.exists(makefile):
        m_sweep = re.search(r"^GOLDEN_ALL_SCREENS\s*\?=\s*(.+)$", open(makefile).read(), re.M)
        if m_sweep:
            for pair in m_sweep.group(1).split():
                if ":" in pair:
                    sname, _, sidx = pair.partition(":")
                    sweep[sname] = sidx
    if sweep:
        uncovered = [n for n in sorted(screens) if n not in sweep]
        if uncovered:
            rc |= fail("golden.json records %s but no sweep captures %s — those goldens can "
                       "never be compared, so nothing would notice them going stale "
                       "(GOLDEN_ALL_SCREENS in the Makefile)" % (", ".join(uncovered),
                                                                "them" if len(uncovered) > 1 else "it"))
        else:
            print("  ok   every recorded screen is in the default sweep (%d screens)"
                  % len(sweep))
    else:
        print("  NOTE GOLDEN_ALL_SCREENS not found in the Makefile — sweep coverage not checked")

    # The re-record command this check prints must be the one the Makefile
    # actually forwards. `golden-update:` passes $(GOLDEN_UPDATE_ARGS) through to
    # the script, so `make golden-update GOLDEN_SCREENS=…` is silently IGNORED
    # (the script then falls back to GOLDEN_ALL_SCREENS — every screen). Read the
    # variable out of the recipe instead of hardcoding a second copy of it.
    update_var = None
    if os.path.exists(makefile):
        m_fwd = re.search(r"bash scripts/golden-update\.sh\s+\$\((\w+)\)",
                          open(makefile).read())
        if m_fwd:
            update_var = m_fwd.group(1)
    if not update_var:
        print("  NOTE could not read the re-record variable from the Makefile's golden-update "
              "recipe — use `bash scripts/golden-update.sh --screens <screen>:<RENDER_TEST_SCREEN>`")

    if rc:
        return rc

    # The ledger: printed every run, because "how old is this golden" is the
    # question the forty commits never answered.
    if ledger:
        ledger.sort(reverse=True)
        oldest = ledger[0]
        described = [e for e in ledger if e[4]]
        print("")
        print("  anchors (oldest first):")
        for behind, name, build, sha, was_describe in sorted(ledger, reverse=True):
            print("    %-10s %6s commits behind  %s" % (name, behind, build[:40]))
        cmd_screen = "%s:%s" % (oldest[1], sweep.get(oldest[1], "<RENDER_TEST_SCREEN>"))
        if update_var:
            cmd = "make golden-update %s='--screens \"%s\"'" % (update_var, cmd_screen)
        else:
            cmd = "bash scripts/golden-update.sh --screens \"%s\"" % cmd_screen
        print("  NOTE oldest anchor: %s, %s commits behind %s. Nothing here compared a pixel: "
              "re-record with `%s` in a worktree with a runtime, and expect the anchor to read "
              "0 behind afterwards." % (oldest[1], oldest[0], integration_name, cmd))
        if described:
            print("  NOTE %d anchor(s) record a `git describe` string, whose number is a "
                  "distance from the last tag rather than a commit count — only their shas "
                  "are judged here." % len(described))

    # The source-drift report (#1600). This is the answer to "should an anchor
    # that predates a change to its own screen fail the build?": no — it is
    # printed, per screen, with the commits and the re-record command, and the
    # run stays green. The re-record needs a runtime CI does not have, so a gate
    # here would be red for every UI PR with no way for CI to clear it, and the
    # waiver file it would need does not exist. Option 1 (a hard failure) is the
    # honest end state if the project ever pays that cost per UI change.
    if drift:
        stale = [d for d in drift if d[0] or d[2] in build_label_drift]
        # #2025: "presumed stale" is reported identically for a screen that needs
        # re-recording and one whose pixels check 8 already proved honest. The two
        # call for OPPOSITE actions — re-record the first, and re-recording the
        # second would overwrite a correct baseline. So a bare count of nine reads
        # as nine problems when it may be none. Carry each screen's check-8 verdict
        # onto its own line, and put the actionable count in the summary.
        unproven_names = {n for n, _ in unproven}
        actionable = [d for d in stale if d[2] not in unproven_names]
        settled = [d for d in stale if d[2] in unproven_names]
        print("")
        print("  declared sources since each anchor (#1600 — reported, never a gate):")
        for touches, _behind, name, touched in sorted(drift, key=lambda d: (-d[0], -d[1], d[2])):
            label_gap = build_label_drift.get(name)
            if not touches and not label_gap:
                print("    %-10s 0 commits since its anchor touch its declared sources" % name)
                continue
            if not touches:
                print("    %-10s build number changed since its anchor (%s -> %s) — PRESUMED STALE"
                      " (the commit-count label moves this frame, #2567)"
                      % (name, label_gap[0], label_gap[1]))
                print("                 re-record with `%s` where a runtime exists"
                      % rerecord_command(name, sweep, update_var))
                continue
            settled_here = name in unproven_names
            label_note = (", and its build number changed (%s -> %s)" % label_gap
                          if label_gap else "")
            print("    %-10s %d commit(s) since its anchor touch its declared sources — %s%s"
                  % (name, touches,
                     "PRESUMED STALE, but check 8 already settled it (pixels honest — do NOT re-record)"
                     if settled_here else "PRESUMED STALE — needs a re-record",
                     label_note))
            if settled_here:
                continue
            for short, subject in touched[:MAX_DRIFT_SHOWN]:
                if len(subject) > 74:
                    subject = subject[:73].rstrip() + "…"
                print("                 %s %s" % (short, subject))
            if touches > MAX_DRIFT_SHOWN:
                print("                 … and %d more" % (touches - MAX_DRIFT_SHOWN))
            print("                 re-record with `%s` where a runtime exists"
                  % rerecord_command(name, sweep, update_var))
        print("")
        if stale:
            print("  NOTE %d of %d screens are presumed stale (#1600/#2567): a commit since the anchor "
                  "touched the code that draws the screen, or the build number moved a "
                  "build-number screen, and no re-record followed. The anchor "
                  "being older is not the claim — the commit or the build number is. Nothing here "
                  "fails a build; a "
                  "re-record needs a runtime CI does not have, so the report is the whole "
                  "mechanism." % (len(stale), len(drift)))
            # #2025: the count above is not the number of problems. Check 8 (#1997)
            # already decided %d of them — the recorded build cannot have drawn
            # those bytes, so the pixels are current and re-recording would destroy
            # the evidence. Only %d actually need a runtime.
            print("  NOTE of those %d, check 8 (#1997) already settled %d as pixels-honest "
                  "(do NOT re-record) and %d still need a re-record."
                  % (len(stale), len(settled), len(actionable)))
        else:
            print("  NOTE no screen's declared sources have moved since its anchor (#1600) — for "
                  "those screens the age in the ledger above is the only staleness signal left.")

    # The record must describe the gate the harness runs, not a gate of its own:
    # a tolerance that drifts from the harness turns a ratio the gate enforces
    # into a verdict nobody re-derived (#1534).
    if os.path.exists(SMOKE):
        smoke = open(SMOKE).read()
        m_tol = re.search(r"^TOLERANCE=(\d+)$", smoke, re.M)
        m_ratio = re.search(r"^TOLERANCE_RATIO=([0-9.]+)$", smoke, re.M)
        tol = (record.get("tolerance") or {})
        if m_tol and tol.get("per_pixel_max_channel_diff") != int(m_tol.group(1)):
            rc |= fail("the record's per-pixel tolerance (%s) is not the harness's (%s) — the "
                       "record would describe a gate nobody runs"
                       % (tol.get("per_pixel_max_channel_diff"), m_tol.group(1)))
        if m_ratio and tol.get("max_diff_pixel_ratio") != float(m_ratio.group(1)):
            rc |= fail("the record's pixel ratio (%s) is not the harness's (%s)"
                       % (tol.get("max_diff_pixel_ratio"), m_ratio.group(1)))
        if m_tol and m_ratio:
            print("  ok   gate parameters match the harness (tolerance %s, ratio %s)"
                  % (m_tol.group(1), m_ratio.group(1)))
    else:
        print("  NOTE %s not found — gate parameters not compared" % SMOKE)

    if os.path.exists(PORT_MAIN):
        main_c = open(PORT_MAIN).read()
        m_seed = re.search(r"game_util_rng_seed\((\d+)u?\)", main_c)
        if m_seed and record.get("rng_seed") is not None \
                and int(record["rng_seed"]) != int(m_seed.group(1)):
            rc |= fail("the record's rng_seed (%s) is not the seed the port fixes (%s) — the "
                       "frames were not captured under the determinism the record claims"
                       % (record.get("rng_seed"), m_seed.group(1)))
        elif m_seed:
            print("  ok   rng_seed matches the port's fixed seed (%s)" % m_seed.group(1))

    if rc:
        return rc

    print("")
    if map_only:
        print("  NOTE MAP VERIFIED, PIXELS NOT RECORDED (#2617): every map check above was")
        print("  judged — the declared sources, the closure, %s, sweep coverage and the"
              % ("the anchors" if integration
                 else "NO anchors (no integration ref resolves — see the WARN above)"))
        print("  gate parameters. No '.raw' or '.png' is in this tree, so no frame's bytes,")
        print("  sha256, preview or build/pixels pair was judged. This run is a verdict on the")
        print("  map only: `make golden-test` in a worktree with the frames and a runtime is")
        print("  still the only pixel verdict.")
        print("  To record: put a licensed copy at 'Balatro V0.11/game.love'")
        print("  (tests/integration/golden/README.md, 'Running it locally'), then")
        print("  'make golden-update GOLDEN_UPDATE_ARGS=--all'.")
    elif integration:
        print("  NOTE fixtures verified, every preview decoded to its .raw, anchors judged, source "
              "drift reported, and no frame was compared against a build here. `make golden-test` "
              "in a worktree with a deployed runtime is still the only pixel verdict.")
        print("  NOTE on acting on the drift report above: a screen it names presumed stale is one "
              "to re-record ONLY if its recorded build could have produced its committed bytes — "
              "which check 8 (#1997) now answers per screen, and answers differently for each. "
              "Where check 8 said ok, the pixels are honest and the anchor is merely old: "
              "re-record it. Where check 8 failed or waived, the pixels are believed current and "
              "the LABEL is stale, so re-recording would overwrite a correct baseline — the fix "
              "there is to re-anchor, not to re-record.")
    else:
        print("  NOTE fixtures verified, every preview decoded to its .raw, NO anchor was judged "
              "(no integration ref resolves in this checkout — see the WARN above), and no frame "
              "was compared against a build here. Source drift is not reported either: it is "
              "measured from each anchor, and no anchor was judged. This run is not a verdict on "
              "the anchors: `make golden-test` in a worktree with a deployed runtime is still the "
              "only pixel verdict.")
    return 0


if __name__ == "__main__":
    sys.exit(main())