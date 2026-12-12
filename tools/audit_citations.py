#!/usr/bin/env python3
"""Audit every `file:line` citation in the corpus against the source it names.

python3 tools/audit_citations.py [--root .] [--json]

The problem this exists to measure
---------------------------------
`scripts/check-doc-index.py` rule 6 asserts that a cited line falls INSIDE the
file. That passes for a citation pointing at the wrong line in the right file, so
a doc can drift arbitrarily far and the gate stays green. Measured while
building `tools/diagrams/card_system.py`: 9 of 13 hand-written citations were
wrong, including `draw_card()` at `src/card_render.c:59` when it is at `:234` —
and `docs/card_rendering.md` cites the same wrong line.

This audit asks the stronger question: does the line the citation names contain
the symbol the sentence attributes to it?

How it decides
--------------
A citation is `path/to/file.c:NNN`, optionally a range `:NNN-MMM`, optionally a
bare `:NNN` whose path was named earlier on the line. For each, the nearest
identifier to its left is taken as the claim -- the form the corpus actually
uses is "`game_set_card_hand_positions()` (`src/game.c:158`)" -- and that
identifier is searched for on the cited line.

Three verdicts:
  ok        the symbol is on that line
  DRIFT     the symbol is not on that line (the doc is wrong, the code moved,
            or the line number was never right)
  no-claim  no identifier near the citation, so there is nothing to check

`no-claim` is not a pass. It is a citation nobody can verify, listed so it can be
given one.
"""

import argparse
import json
import os
import re
import sys

# A citation is a real repo path followed by a line number, optionally a range.
# The path bar is what keeps this honest: without it, `§2:30`, `10:30`, `v0.14.2`
# and every markdown table cell all parse as citations (measured: 13,976 of them,
# against roughly 700 real ones). Bare `save.c:89` is allowed because the corpus
# uses that form, but it must be preceded by something that is not a digit or a
# version string.
CITE = re.compile(
    r"(?<![\w:])"
    r"(?P<path>(?:(?:src|docs|tools|tests|scripts|assets)/[\w./-]+"
    r"|[\w-]+)"
    r"\.(?:c|h|lua|py|mk|sh|json))"
    r":(?P<line>\d+)(?:-(?P<end>\d+))?"
)
BACKTICK = re.compile(r"`([^`]+)`")
IDENT = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]{3,})\b")
# tokens that are almost never the claim a citation is making
STOP = {"TRUE", "FALSE", "NOTE", "TODO", "None", "null", "true", "false",
        "this", "that", "with", "from", "line", "file", "the", "and", "for",
        "see", "src", "docs", "tools", "tests", "scripts", "Makefile"}
DIRS = ("src/", "docs/", "tools/", "tests/", "scripts/", "assets/")


def is_point_in_time(rel_doc, text):
    """Is this document a snapshot whose citations describe a past tree?

    Two ways to say so, and the second is the important one:

    1. **The document says it** — the marker `docs/audit/EDGE-642.md` and its
       siblings carry, added when the distinction was measured. The first audit
       reported 15 OUT-OF-RANGE and 9 MISSING and most were records being correct
       about history; counting them as drift produced a baseline nobody could act on.

    2. **It lives in `docs/archive/`.** The directory is the archive. A citation there
       is historical by construction, and annotating every file in it by hand would be
       the same work with more chances to miss one.

    Point-in-time is not "exempt". Non-ok citations are reported as `as-of` so the count
    is visible, and a document that is *not* a snapshot gets the strict verdict.
    """
    if rel_doc.startswith("docs/archive/"):
        return True
    return bool(re.search(r"citations are as-of|point-in-time record|"
                          r"as-of the (?:audit )?date", text, re.I))


def iter_md(root):
    for base, dirs, files in os.walk(root):
        # `.worktrees` holds sibling checkouts of THIS repo (#2631). Their docs are
        # copies, judged against this checkout's src/, so scanning them reports drift
        # that belongs to another tree — and the layout is the repo's own recommendation.
        dirs[:] = [d for d in dirs
                   if d not in (".git", "build", "node_modules", ".worktrees")]
        for f in files:
            if f.endswith((".md", ".markdown")):
                yield os.path.join(base, f)


def find_symbol_before(text, start):
    """The identifier the citation is attributing a line to.

    Strict adjacency only. The first run took any identifier within 90 chars,
    which reached back into earlier sentences — "re-`nm` the deployed ELF" became
    the claim for a citation 80 characters later, and "(util_boss.c:40-45 names"
    claimed `names`. Both were false hits. Window is 28 chars and the identifier
    must be the last thing before the citation, allowing only backticks, `()` and
    whitespace between them.

    Accepts the forms the corpus uses:
        `game_set_card_hand_positions()` (`src/game.c:158`)
        `game_loop.c:76`            <- no claim; reported as no-claim, not guessed
    """
    win = text[max(0, start - 28):start]

    # `draw_card(card)               [card_render.c:59]` — the form card_rendering.md
    # uses inside its ASCII flow diagram, where the citation is bracketed and the call
    # sits further left behind padding. This is the form that hid the original defect:
    # draw_card() cited at :59 when it is at :234, invisible to a gate that only checks
    # the line falls inside the file. The wider window is safe here because the `[`
    # anchor makes it unambiguous — prose reaching back this far is what the earlier
    # 90-character window got wrong on *unbracketed* citations.
    m = re.search(r"\[\s*$", win)
    if m:
        wide = text[max(0, start - 120):start]
        call = re.search(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\((?:[^()]*)\)?\s*\[\s*$", wide)
        if call:
            cand = call.group(1)
            if cand not in STOP:
                return cand

    # `symbol()` (`path:line`) — the corpus's dominant form. The identifier is
    # backticked, followed by `()` and then an opening paren wrapping the citation.
    m = re.search(r"`([A-Za-z_][A-Za-z0-9_]*)`\s*\(\)?\s*\(\s*$", win)
    if m:
        cand = m.group(1)
        if cand not in STOP:
            return cand

    # `symbol()` path:line — backticked call, citation not wrapped in parens
    m = re.search(r"`([A-Za-z_][A-Za-z0-9_]*)`\s*\(\)?\s*$", win)
    if m:
        cand = m.group(1)
        if cand not in STOP:
            return cand

    # an identifier immediately followed by () — the call being cited.
    # The closing paren is REQUIRED, not optional. The corpus writes citations
    # as `word (path:line)`, where the paren belongs to the citation, not to a
    # call — so `word (` claimed every English verb and noun that happened to
    # stand before a citation (measured: 22 of the 29 baselined rows, e.g.
    # "arranged (", "returns (", "deliberately ("). With the paren optional the
    # rule fired on prose; with it required it fires only on an actual `()` call
    # shape. See #2221.
    m = re.search(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(\s*\)\s*$", win)
    if m:
        cand = m.group(1)
        if cand not in STOP:
            return cand
    return None


def line_of(path, n, cache):
    key = (path, n)
    if key not in cache:
        try:
            with open(path, encoding="utf-8", errors="replace") as fh:
                lines = fh.read().split("\n")
            cache[key] = lines[n - 1] if 0 < n <= len(lines) else None
        except OSError:
            cache[key] = False
    return cache[key]


def audit(root):
    cache = {}
    results = []
    for doc in sorted(iter_md(root)):
        with open(doc, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        rel_doc = os.path.relpath(doc, root)
        snapshot = is_point_in_time(rel_doc, text)
        for m in CITE.finditer(text):
            path = m.group("path")
            if path.startswith(DIRS) or "/" in path:
                full = os.path.join(root, path)
            else:
                # a bare `save.c:89` must live at the repo root or in src/
                full = None
                for cand in (os.path.join(root, path),
                             os.path.join(root, "src", path)):
                    if os.path.isfile(cand):
                        full = cand
                        break
                if full is None:
                    continue
            if not os.path.isfile(full):
                results.append((rel_doc, path, m.group("line"), None,
                                "as-of" if snapshot else "MISSING"))
                continue
            n = int(m.group("line"))
            ln = line_of(full, n, cache)
            if ln is False:
                continue
            if ln is None:
                results.append((rel_doc, path, n, None, "as-of" if snapshot else "OUT-OF-RANGE"))
                continue
            sym = find_symbol_before(text, m.start())
            if not sym:
                results.append((rel_doc, path, n, None, "no-claim"))
                continue
            hit = sym.lower() in ln.lower()
            v = "ok" if hit else "DRIFT"
            if snapshot and v != "ok":
                v = "as-of"      # a point-in-time record citing code that moved
            results.append((rel_doc, path, n, sym, v))
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--limit", type=int, default=40)
    args = ap.parse_args()

    res = audit(args.root)
    tally = {}
    for r in res:
        tally[r[4]] = tally.get(r[4], 0) + 1

    if args.json:
        print(json.dumps([{"doc": d, "path": p, "line": n, "claim": c,
                           "verdict": v} for d, p, n, c, v in res], indent=1))
        return

    print(f"citations found: {len(res)}")
    for k in ("ok", "DRIFT", "OUT-OF-RANGE", "MISSING", "as-of", "no-claim"):
        print(f"  {k:14} {tally.get(k, 0)}")

    drift = [r for r in res if r[4] == "DRIFT"]
    if drift:
        print(f"\n── DRIFT: {len(drift)} citation(s) whose line does not hold what is claimed ──")
        seen = set()
        shown = 0
        for doc, path, n, sym, _ in drift:
            k = (doc, path, n, sym)
            if k in seen:
                continue
            seen.add(k)
            if shown >= args.limit:
                print(f"  ... and {len(drift) - shown} more")
                break
            shown += 1
            ln = line_of(os.path.join(args.root, path), n, {}) or ""
            print(f"  {doc}")
            print(f"      claims {sym}() at {path}:{n}")
            print(f"      line : {ln.strip()[:70]!r}")

    oth = [r for r in res if r[4] in ("OUT-OF-RANGE", "MISSING")]
    if oth:
        print(f"\n── unresolvable: {len(oth)} ──")
        for doc, path, n, sym, v in oth[:10]:
            print(f"  {v:12} {doc}: {path}:{n}")


if __name__ == "__main__":
    sys.exit(main())
