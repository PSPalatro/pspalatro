#!/usr/bin/env python3
"""guard_rules — the game-derived rule table, read out of the guard's own source.

WHY THIS EXISTS
`scripts/check-no-game-assets.sh` is the authority on what a public tree may carry
(#2609). Two other gates need the same answer and must not restate it:

  * `tools/export_public_tree.py` decides which paths leave the export, so a second
    copy of the list there would under-refuse quietly the moment a rule changed;
  * `scripts/check-doc-index.py` decides whether a document may name a path that is
    not in the tree — a derived path is absent by design, and the doc gate used to
    keep a hand-written mirror of the guard's groups (the shape this repo keeps
    paying for: two places deciding one thing, with nothing failing when they part).

So the parser lives here once. It is a *parser*, not a second table: the rules are
`classify()`'s `case` arms, read from the guard script's text. Anything it cannot
read confidently is `Unauditable` — never an empty table, because a table that
matched nothing would report a clean export (or a clean corpus) of the whole art
set. Both callers replay the guard's own canary for that reason.

WHAT IS READ
  * the live `case` arms in `classify()`, comments stripped first, so the #2617
    arm — deliberately commented out — cannot become live by accident;
  * that commented arm separately, in `deferred`, so the export can name the
    group it is holding at the door;
  * the `CANARY_DERIVED` / `CANARY_OURS` paths the guard pins.

BASH SEMANTICS, NOT PATHLIB
A `case` pattern's `*` matches `/` too, so matching is `fnmatchcase` against the
lowercased path (the guard lowercases first; `assets/PIC1.PNG` and a future
`assets/pic1.png` are one file). `a/{b,c}/d` brace-expands before matching.

USAGE
    from guard_rules import parse_rule_table, assert_canary, Unauditable
    table = parse_rule_table(Path("scripts/check-no-game-assets.sh").read_text())
    assert_canary(table)                 # the guard's own two-path check, replayed
    table.classify("assets/originals/atlases/Jokers_0_0.png")   # -> Rule | None
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from fnmatch import fnmatchcase

# The group #2617 has not decided yet. Named here because the parser needs it to
# tell a live goldens arm from the commented one; nothing in this module makes a
# decision about it.
GOLDEN_DIR = "tests/integration/golden/"


class Unauditable(Exception):
    """The rule table could not be read, or failed the guard's own canary."""


@dataclass(frozen=True)
class Rule:
    pattern: str   # lowercased bash `case` glob, as the guard matches it
    klass: str     # DERIVED | GENERATED — the guard's class word
    label: str     # the guard's own rule string, printed in the manifest


@dataclass
class RuleTable:
    rules: list[Rule] = field(default_factory=list)
    deferred: list[Rule] = field(default_factory=list)   # the commented #2617 arm
    goldens_live: bool = False                           # the arm has been uncommented
    canary_hit: str = ""
    canary_miss: str = ""
    source_ref: str = ""
    source_blob: str = ""

    def classify(self, path: str, include_deferred: bool = False) -> Rule | None:
        low = path.lower()
        for rule in self.rules + (self.deferred if include_deferred else []):
            if _matches(low, rule.pattern):
                return rule
        return None

    def explains_absence(self, path: str) -> Rule | None:
        """The rule that explains why `path` is not in the tree, or None.

        Two shapes, because a document names both:
          * the path itself is refused (`assets/PIC1.PNG`, or anything under a
            directory rule — `*` spans `/`, so `assets/originals/atlases/x/y.png`
            is refused by `assets/originals/atlases/*`);
          * the path names a directory the table empties, written with its
            trailing slash: `docs/images/`, whose only rule is
            `docs/images/*.png`. Reading that as "no rule names it" would put a
            directory of refused screenshots back on the hand-kept list.
        """
        hit = self.classify(path)
        if hit is not None or not path.endswith("/"):
            return hit
        low = path.lower()
        return next((r for r in self.rules if r.pattern.startswith(low)), None)


ARM_RE = re.compile(r"([^\n;{}]+?)\)\s*printf\s+'([^']*)'")
CANARY_RE = re.compile(r"""^CANARY_(DERIVED|OURS)=["']\$\(classify\s+'([^']+)'\)["']""", re.M)
PATTERN_OK = re.compile(r"^[a-z0-9_./*?\[\]-]+$")


def _matches(path_lower: str, pattern: str) -> bool:
    """Bash `case` matching: no path awareness, so `*` crosses `/`."""
    return fnmatchcase(path_lower, pattern)


def _join_continuations(text: str) -> str:
    """A bash pattern list may wrap after a `|`; glue it back so one arm is one line."""
    out: list[str] = []
    for line in text.splitlines():
        if out and out[-1].rstrip().endswith("|"):
            out[-1] = out[-1].rstrip() + line.strip()
        else:
            out.append(line)
    return "\n".join(out)


def _brace_expand(pattern: str) -> list[str]:
    """`a/{b,c}/d` -> `a/b/d`, `a/c/d`. Bash case patterns brace-expand before matching."""
    m = re.search(r"\{([^{}]*)\}", pattern)
    if not m:
        return [pattern]
    out: list[str] = []
    for alt in m.group(1).split(","):
        out.extend(_brace_expand(pattern[:m.start()] + alt + pattern[m.end():]))
    return out


def _rules_from_arm(patterns: str, printf_arg: str) -> list[Rule]:
    klass, _, label = printf_arg.partition("|")
    if not klass or not label:
        raise Unauditable(f"rule arm has no class|label: printf '{printf_arg}'")
    label = label.strip()
    if label.endswith("\\n"):        # the printf escape, not part of the rule
        label = label[:-2].rstrip()
    out: list[Rule] = []
    for pat in patterns.split("|"):
        pat = pat.strip().lower()
        if not pat:
            continue
        for expanded in _brace_expand(pat):
            if not PATTERN_OK.match(expanded):
                raise Unauditable(
                    f"refusing to interpret a rule pattern that is not a plain glob: {expanded!r}")
            out.append(Rule(expanded, klass, label.strip()))
    return out


def parse_rule_table(text: str) -> RuleTable:
    """Read the guard's classify() arm table out of the script's own source.

    Comments are stripped first, so the #2617 arm — deliberately commented out — is read by
    a separate pass and cannot become live by accident. Anything unexpected is an error: a
    misparsed table that matched nothing would report a clean export of the entire art set.
    """
    m = re.search(r"^classify\(\)\s*\{", text, re.M)
    if not m:
        raise Unauditable("the guard has no classify() function — rule table not found")
    close = re.compile(r"^\}", re.M).search(text, m.end())
    if not close:
        raise Unauditable("classify() has no closing brace at column 0 — cannot read the table")
    body = text[m.end():close.start()]

    live = _join_continuations(
        "\n".join(line for line in body.splitlines() if not line.lstrip().startswith("#")))

    table = RuleTable()
    for patterns, printf_arg in ARM_RE.findall(live):
        table.rules.extend(_rules_from_arm(patterns, printf_arg))
    if not table.rules:
        raise Unauditable("the rule table parsed empty — refusing to export an unguarded tree")

    # Goldens: either the arm is live (the decision landed) or it is a commented arm (#2617).
    if any(r.pattern.startswith(GOLDEN_DIR) for r in table.rules):
        table.goldens_live = True
    else:
        commented = []
        for line in body.splitlines():
            s = line.strip()
            if s.startswith("#"):
                commented.append(s.lstrip("#").strip())
        pending: str | None = None
        label_line: str | None = None
        for s in commented:
            if GOLDEN_DIR.rstrip("/") not in s:
                continue
            if "printf '" in s:
                label_line = s.split("printf '", 1)[1].rsplit("'", 1)[0]
            else:
                pending = s.rstrip(";").strip().rstrip(")").strip()
        if pending and label_line:
            table.deferred = _rules_from_arm(pending, label_line)

    for which, path in CANARY_RE.findall(text):
        if which == "DERIVED":
            table.canary_hit = path
        else:
            table.canary_miss = path
    if not table.canary_hit or not table.canary_miss:
        raise Unauditable(
            "the guard's canary paths (CANARY_DERIVED / CANARY_OURS) are missing — the table "
            "cannot be trusted without the check the guard itself runs")
    return table


def canary_report(table: RuleTable) -> str:
    """The guard's canary, replayed, as the two lines a failure prints."""
    hit = table.classify(table.canary_hit)
    miss = table.classify(table.canary_miss)
    return (
        f"    {table.canary_hit} -> {hit.label if hit else '<no rule>'}   "
        "(want a DERIVED rule)\n"
        f"    {table.canary_miss} -> {miss.label if miss else '<none>'}   (want no rule)"
    )


def assert_canary(table: RuleTable) -> None:
    """Both canary directions: a derived path must be refused, one of ours must not.

    The false-positive arm is the one most likely to go wrong, so it is asserted
    rather than assumed — the guard runs the same two paths at startup.
    """
    if table.classify(table.canary_hit) is None or table.classify(table.canary_miss) is not None:
        raise Unauditable(
            "the sourced rule table fails the guard's canary — refusing to report a pass:\n"
            + canary_report(table))
