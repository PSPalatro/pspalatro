#!/usr/bin/env python3
"""check-doc-index.py — the documentation corpus stays reachable, marked and linked (GH #1561).

WHY THIS EXISTS
Measured on github/main at 8a33d199 (2026-09-19): docs/ held 253 markdown
documents, 2 of them were named by the entry point (docs/README.md), 248 carried
no status marker, and 5 relative links resolved to nothing — including three
copies of a supersede banner pasted onto documents it was never true of
(docs/design/component-library.md calls itself "single source of truth for every
reusable UI element" while its own first lines said the content below it was
historical). No check failed on any of that.

A document nothing indexes is unreachable however good it is, and a document that
does not say whether it is current cannot be used at all. Both are cheap to
assert, and both rot silently without an assertion — which is the whole reason
the corpus reached that state.

CHECKS
  1. coverage — every .md under docs/ is either linked from the entry point or
     named by the index of one of the dated-record corpora
  2. corpus coverage — every file inside a corpus is named by that corpus's own
     index, so "it is indexed" is a fact rather than a declaration. When a file is
     not named, the two counts are printed beside it (files the corpus holds vs
     files the index names): #1615 reached main as 173 rows against 174 records, and
     the reader who has to do that arithmetic is the reader this line is for (#1639).
     The change-record index has two sources (#2479): `INDEX.md` and one
     `rows/*.row` fragment per change, read here as one logical table.
  3. markers — every non-corpus document, and each corpus's index, leads a line
     with a status marker (Current / Reference / Historical / Proposed /
     Superseded) within its first MARGIN lines. One exception, MARKER_EXEMPT:
     the change-record index may hold rows and a pointer, because check-chg-record.sh
     judges what a branch adds there line by line.
  4. links — every relative link in a live document (docs/ outside the corpora,
     and the root *.md files) resolves
  5. discoverability — the repository root README links the entry point, so a
     reader who clones the repo can find the documentation map at all
  6. dead repo paths — every backticked `docs/`, `src/`, `scripts/`, `tests/`,
     `tools/`, `assets/` or `specs/` path in a live document resolves. A path
     that is deliberately absent (a build output, a retired name a document records
     on purpose, or a game-derived path no public tree carries) is either listed in
     ABSENT below or refused by the game-asset guard's own rule table
     (`scripts/check-no-game-assets.sh`, read through `scripts/lib/guard_rules.py`),
     and the line naming it must still say why it is absent — an exemption without
     that prose is a reader being misled politely. The derived set is NOT mirrored
     here: the guard is the authority on what a public tree refuses, and a second
     hand-kept copy of its groups is what let a 44th rule open a doc hole silently.
     A path carrying a line suffix (`src/game.c:120`,
     `src/ui/ui.c:1790-1793`) is read as one token: the file half resolves like any
     other path, and the line half has to be inside the file (see LINE NUMBERS
     below). A code location written without a directory prefix (`input_shop.c:371`)
     is read the same way once the basename names a file in the tree; a basename
     that names none here is not a repo path and is left alone (LINE NUMBERS below).
  7. table structure — every row of a pipe table carries the same number of cells
     as that table's header, so a mangled row cannot pass a green gate. Measured
     on github/main while landing #1871: an edit doubled the leading `|` on six
     rows across two index files, rewriting two pre-existing rows as collateral,
     and this checker reported `docs corpus ok` throughout — the index row stayed
     findable by substring and the link target still resolved (#1882).
8. wikilinks — every Obsidian `[[…]]` in a live document resolves, read the
     way Obsidian reads it: from the VAULT ROOT rather than the referring
     document, with the `.md` suffix optional, and a bare name matched on
     basename anywhere in the tree. A wikilink inside backticks is code, not a
     link, and is not read as one. Rule 6 cannot see these at all — it matches
     `[…](…)` — so the seven links repointed when `research/` was retired
     (#1897) could have broken silently, and were checked by hand instead. The
     corpus holds 937 of them, and 5 were verified as prose or a dated record
     before the rule went in.
  9. section references — every `§N` tied to an explicit document target on its
     line resolves against that target's numbered headings (`## N.` /
     `### N.M`, depth <= 3), and fails when the heading is missing or appears
     twice (#2559 item 5). A bare `§N` with no target on the line is checked
     against its own document when that document has the number, and otherwise
     left alone: prose often names its target in an earlier sentence.

Template placeholders (a link target containing [ or <) are ignored: they name a
file that does not exist yet by design.

LINE NUMBERS
A citation is bounded here, not located. Check 6 asserts the file exists and that
the line or range it names is inside that file; it cannot say whether the line
still holds the code the citation was written about, because every edit above a
citation drifts it. A rule for *that* would fire on commits that changed nothing
about the document and teach contributors to bypass the lane, so the bound is the
monotone half of the class: it goes red only when the file no longer has the line
at all, which is the state a reader cannot recover from (GH #1611 measured the
three that had reached it). Cite the symbol where one will do —
`ui_update_sidebar_data()`, `game_shop_buy_voucher()` — because a symbol survives a
reformat and a line number does not.

A location written without a directory prefix (`input_shop.c:371`) carries no
directory to resolve, so it is read against every file in the tree with that
basename: the line has to be inside at least one of them. Measured on github/main
after this rule landed (2026-09-19) the live corpus held 352 of them. 238 named a
basename that resolves (54 distinct names) and the line half is asserted on those;
114 named one that is nowhere in this tree, every one of them a `.lua` name from the
LÖVE sources (`card.lua`, `game.lua`, `moveable.lua`) — references to the reference
game, not to this repo, so they are left alone. A basename that names more than one
file (`main.c` names two here) is bounded against both instead of skipped: the
assertion is "the line is inside one of them", it cannot fire on a file that has the
line, and it fires only when no file of that name does — the same monotone half the
prefixed form asserts.

Still invisible: a bare `:123` continuation that gives no path of its own, a
location written without backticks, a location whose basename this tree does not
have (the `.lua` names above — there is nothing to bound it against), and a
basename whose extension is outside the ones read here (`.c`, `.h`, `.lua`, `.py`,
`.sh`, `.md`).

EXEMPT
docs/changes/, docs/audit/ and docs/pipeline/ are append-only dated-record
corpora: the date of a record is its status, so their files carry no per-file
marker. Their indexes are checked instead (2), which is what keeps individual
audits reachable rather than merely filed.

USAGE
  python3 scripts/check-doc-index.py            # gate form: 0 clean, 1 violations
  python3 scripts/check-doc-index.py --warn     # worklist form: prints, exits 0

EXIT
  0 — clean (or --warn)
  1 — at least one violation
  2 — usage/IO error, or the entry point is missing (fails closed: an unreadable
      corpus is not a clean corpus)

A `--root <dir>` points the check at another tree, which is how
tests/unit/check_doc_index_selftest.sh proves each rule still bites rather than
trusting that the corpus happens to be clean.
"""

from __future__ import annotations

import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
import guard_rules  # noqa: E402  (the parser is shared with tools/export_public_tree.py)

# The guard whose rule table answers "is this path derived?" (see check 6). A tree
# without it cannot classify a game-derived absence, so that is could-not-audit
# (exit 2), never a pass.
GUARD = "scripts/check-no-game-assets.sh"

MARKER = re.compile(
    r"^\s*(?:>\s*)?[-*>#\s]*\*\*(Current|Reference|Historical|Proposed|Superseded)\b",
    re.IGNORECASE,
)
MARGIN = 12  # a marker must lead a line within this many lines of the file top

CORPORA = {
    "docs/changes": "docs/changes/INDEX.md",
    "docs/audit": "docs/audit/README.md",
    "docs/pipeline": "docs/pipeline/README.md",
}
# One file is exempt from the marker rule: the change-record index is a table plus the
# pointer that sends a reader to the row fragments (#2479). It carries no status of its
# own — the rows are the status. check-chg-record.sh judges what a branch adds there by
# kind: a row must carry the table's column count, prose need not.
MARKER_EXEMPT = {"docs/changes/INDEX.md"}

# Change-record ids that more than one DISTINCT record already claims,
# grandfathered by EXACT claimant set (#1979). A new duplicate id is always a
# finding; a grandfathered id that grows or changes its set is a finding too,
# which is why the value is the set of filenames rather than a bare id — a
# bare-id allowlist would grandfather the collision instead of the history
# behind it.
#
# Re-file an id out of this table when its duplicate is resolved, as #1978 did
# for 1545 (CHG-1545-boss-rule-parity became CHG-1976-boss-rule-parity): the id
# leaves the table when the corpus stops containing the collision, not when
# someone edits the table.
#
# These four are the original counter-numbered collision this project is named
# for — two genuinely distinct records under one id, each row naming both files
# in one cell ("A.md / B.md"). Ids 001/003 are deliberately absent: each is ONE
# record filed in both docs/changes/ and docs/changes/archived/, which is a
# duplicate *filing*, not a double-claimed id, and the id is not contested. The
# walk groups by filename, so a record in two directories is one claimant and
# never reaches this rule. Filing that duplication is a separate piece of work.
GRANDFATHERED_IDS = {
    "005": {"CHG-005-run-setup-layout.md", "CHG-005-sprite-poc.md"},
    "006": {"CHG-006-asset-pipeline-standardisation.md",
            "CHG-006-shop-item-disappear.md"},
    "007": {"CHG-007-sprite-loop.md", "CHG-007-joker-blank-squares.md"},
    "008": {"CHG-008-asset-storage-org.md", "CHG-008-pause-overlay.md"},
}
ENTRY = "docs/README.md"
LINK = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")
# An Obsidian wikilink. The alias and the heading are both optional and neither
# is part of the target: `[[docs/README|the map]]` and `[[docs/README#A
# heading]]` both name `docs/README`. A target carrying neither separator is the
# whole string.
#
# Resolution follows Obsidian, not the markdown link rule beside it, and the two
# genuinely differ — this is why the class was invisible for as long as it was:
#   - the target is read from the VAULT ROOT, not from the referring document, so
#     `docs/ASSETS.md` writing `[[docs/texture-mapping]]` resolves while the
#     relative reading would not;
#   - a bare name is matched on basename, anywhere in the vault, so
#     `[[HOME]]` means `HOME.md` regardless of where the link sits;
#   - a `.md` suffix is optional on the way in and must not be required on the
#     way out.
# A wikilink inside backticks is code, not a link — Obsidian renders `[[wikilinks]]`
# literally, and docs/project/quality.md states that house rule. Reading those is
# how a structural check turns into noise nobody trusts, so the code-span filter
# runs first and those are not links at all.
WIKILINK = re.compile(r"\[\[([^\]|#]+)(?:#[^\]|]*)?(?:\|[^\]]*)?\]\]")
CODE_SPAN = re.compile(r"`[^`]*`")
TEMPLATE_CHARS = "[]{}<>"
# A whole backticked repo path — the form a reader cannot click and cannot resolve. The
# optional `:NNN` / `:NNN-MMM` suffix is part of the token, not a separate concern: a code
# location is a path reference that also promises a line (see LINE NUMBERS in the header).
#
# The dotfile directories are here for the same reason as the rest, and the reason is
# `AGENTS.md:112`: it cited `.opencode/agent/classifier_instructions.md`, which does not
# exist, and nothing noticed. A dead path outside this set is structurally invisible to
# this rule — not excused, simply unread. A repository-level dotfile directory is exactly
# where a stale tool-instruction path lives, so the set is not limited to `src/`.
REPO_PATH = re.compile(
    r"`((?:docs|src|scripts|tests|tools|assets|specs|\.[A-Za-z0-9_-]+)/[A-Za-z0-9_./-]+)"
    r"(?::(\d+)(?:-(\d+))?)?`"
)

# The same code location written without a directory prefix (`input_shop.c:371`, `main.c:329`).
# A basename does not identify a file, so this is only read as a location when the tree has a file
# of that name at all — and a basename carrying two of them is bounded against both, because the
# assertion is "the line is inside one of them" and it cannot fire on a file that has the line
# (see LINE NUMBERS in the header). The extensions are the ones this corpus cites; a location
# carrying another one is not read.
BARE_LOCATION = re.compile(r"`([A-Za-z0-9_-]+\.(?:c|h|lua|py|sh|md)):(\d+)(?:-(\d+))?`")
# Directories a basename is not looked up in: the checkout metadata, build output, and the unpacked
# LÖVE sources (untracked, produced by scripts/unpack_all_love.sh — a citation to one of those names
# is a citation to the reference game). Excluding them keeps the verdict the same whether or not a
# machine has unpacked the archive.
BASENAME_SKIP = {".git", "build", "Balatro V0.11"}

# Paths that are deliberately absent from the tree, so a live document may name
# them. Every entry is here for one of two reasons, and the line naming it must
# say which (ABSENT_CUE): the reader has to be told that the path is generated or
# retired, or the name reads as a live one that happens to be missing. Adding an
# entry is a deliberate act; a curated list is what keeps the class from spreading.
#
# NOT here: the game-derived groups (#2609/#2633). They are read from the guard's
# rule table through guard_rules.explains_absence(), so a new guard rule teaches
# this checker about the path it removes in the same commit — a hand-kept mirror
# was the state that silently reopened the hole.
ABSENT = {
    # build outputs — produced by a build, never committed
    "src/main.o": "the unity object (Makefile OBJS), built from src/main.c + the source set",
    "src/main.d": "the generated dependency file (docs/ASSETS.md)",
    "src/generated/": "retired in CHG-1072 — the carrays build into build/generated/ (docs/ASSETS.md)",
    "assets/anim_frames.bin": "baked by `make bake`, never committed (docs/ASSETS.md)",
    # retired names a document records on purpose, so old → new stays mappable
    # Matt Pocock skill setup: the pre-v1.3.2 tracker path. Live documents name it
    # to say where the tracker used to be, or name the public repository's path.
    "docs/issue-tracker.md": "moved to docs/agents/issue-tracker.md by the Matt Pocock "
                             "skill setup (docs/README.md)",
    "assets/svg/": "retired — assets/generated/svg/ (docs/ASSETS.md)",
    "assets/textures/": "retired as a repo path — assets/originals/textures/ (docs/ASSETS.md)",
    "assets/textures_generated/": "retired — assets/generated/svg-out/ (docs/ASSETS.md)",
    "assets/atlases/": "retired — assets/originals/atlases/ (docs/ASSETS.md)",
    "assets/ui_components/": "retired — assets/generated/ui/ (docs/ASSETS.md)",
    "src/ui/ui_card.c": "retired — procedural renderer with no callers, removed (#2284); atlas path only (docs/card_rendering.md §9)",
    "tools/svg2psp.py": "dead Morton-4x4 swizzle toolchain (docs/ASSETS.md)",
    "tools/prototype/assets/": "game-derived sprite sheets for the collection prototype, "
                               "gitignored and generated outside the repo (#2856)",
    "scripts/build-assets.sh": "dead Morton-4x4 swizzle toolchain (docs/ASSETS.md)",
    "scripts/svg-to-psp.sh": "dead Morton-4x4 swizzle toolchain (docs/ASSETS.md)",
    # dotfile directories, all named by a document that says why they are gone.
    # These entered the set when REPO_PATH learned to read dotfile paths at all
    # (see above), which is the only reason they were not caught before.
    ".opencode/skills/": "retired with the opencode platform (#1384) — recoverable "
                         "from history (docs/project/REFERENCES.md)",
    ".opencode/agent/classifier_instructions.md": "retired with the opencode platform "
                                                  "(#1384) (docs/project/REFERENCES.md)",
    ".github/workflows/": "no workflow file is committed; CI is refused account-wide "
                          "(docs/STATUS.md)",
    ".github/workflows/ci.yml": "no workflow file is committed; CI is refused "
                                "account-wide (docs/STATUS.md)",
    # #2614: the public tracker's template config is created at the move, in the new
    # repository. This file is named by the migration checklist as work to do, not as
    # a file this repo has; remove this entry if the config is ever committed here.
    ".github/ISSUE_TEMPLATE/config.yml": "not committed — created in the public "
                                         "repository at the move (#2614, "
                                         "docs/public/tracker-migration.md)",
}
# What a line has to say for an allow-listed path to be accepted: that the path is
# generated, a build output, retired, or gone. Same idea as check-context.sh's
# retirement cue, and only ever consulted for a path that is already in ABSENT.
# "disabled" and "off" are here because a retired *capability* reads as absent the
# same way a retired file does — docs/archive/ORIENTATION-v1.6.md writes "CI
# disabled per CHG-1025" and is plainly saying the workflow is gone, not live.
ABSENT_CUE = re.compile(
    r"(generat|\bbuilt\b|build output|retir|remov|delet|dead|no longer|renam|moved|previously|absent"
    r"|never committed|not committed|disabled|\boff\b|turned off|shut down)",
    re.IGNORECASE,
)


def repo_root(cli: str | None = None) -> str:
    """The tree to check: --root when given (the self-test points it at a fixture)."""
    if cli:
        return os.path.abspath(cli)
    here = os.path.dirname(os.path.abspath(__file__))
    return os.path.dirname(here)


def read(path: str) -> str:
    with open(path, encoding="utf-8", errors="replace") as fh:
        return fh.read()


def line_count(path: str) -> int:
    """How many lines a reader sees: a trailing newline opens no further line."""
    text = read(path)
    if not text:
        return 0
    return len(text.split("\n")) - (1 if text.endswith("\n") else 0)


def is_exempt(rel: str) -> bool:
    """True for a document inside a dated-record corpus (its index is checked instead)."""
    return any(rel == d or rel.startswith(d + "/") for d in CORPORA)


# ── the change index is a LOGICAL table with more than one source (#2479) ─────
#
# `docs/changes/INDEX.md` is one table every lane appended a row to, so two lanes
# in flight conflicted on it deterministically. The repository's `merge=union`
# driver fixed that only locally: GitHub's merge commit does not run repository
# merge drivers, so the server still produced a conflict and the row had to be
# resolved by hand — a hand-resolved index is content no gate has seen (#1657,
# #1615).
#
# A change now writes its row to `docs/changes/rows/<record>.row` instead: one
# file per change, named for the record it describes. Two lanes add two different
# files, which git merges without a conflict at all. The committed table keeps the
# historical rows (their descriptions exist nowhere else — see CHG-1657), and the
# gates read the two sources as one index, so "every record is named by its index"
# and "no record has two rows" are unchanged rules over a wider set.
ROW_DIR = "rows"
ROW_SUFFIX = ".row"


def index_sources(root: str, corpus_dir: str, index_rel: str) -> list[tuple[str, str]]:
    """The index's sources as (label, text): the table, then its fragments sorted.

    Only the change corpus has fragments; the other corpora answer with one source.
    """
    sources = [(index_rel, read(os.path.join(root, index_rel)))]
    frag_dir = os.path.join(root, corpus_dir, ROW_DIR)
    if corpus_dir == "docs/changes" and os.path.isdir(frag_dir):
        for name in sorted(os.listdir(frag_dir)):
            if name.endswith(ROW_SUFFIX):
                rel = f"{corpus_dir}/{ROW_DIR}/{name}"
                sources.append((rel, read(os.path.join(root, rel))))
    return sources


def _wikilink_resolves(root: str, target: str, by_basename: dict[str, list[str]]) -> bool:
    """True when Obsidian would resolve `target` — vault-root first, basename second.

    Mirrors what the vault actually does, and nothing more. The two readings a
    reader would guess (document-relative, or `.md` mandatory) are both wrong
    here, and a check that guessed either would report the whole corpus broken.
    """
    clean = target.strip().rstrip("/")
    if not clean or TEMPLATE_CHARS[:2] in clean:  # a template placeholder, not a name
        return True
    if (os.path.isdir(os.path.join(root, clean))
            or os.path.isfile(os.path.join(root, clean))
            or os.path.isfile(os.path.join(root, clean + ".md"))):
        return True
    if "/" not in clean:
        # basename_index keys on the filename as written, so `[[README]]` needs
        # the extension-less half too — Obsidian accepts both.
        if by_basename.get(clean) or by_basename.get(clean + ".md"):
            return True
    return os.path.isfile(os.path.join(root, clean.rsplit("/", 1)[0],
                                       clean.rsplit("/", 1)[-1] + ".md"))


def check_wikilinks(root: str, rel: str, text: str,
                    by_basename: dict[str, list[str]]) -> list[str]:
    """Rule 8 — every Obsidian wikilink in a live document resolves.

    The markdown link rule above cannot see these: it reads `[…](…)`, and a
    wikilink is `[[…]]`. So the seven links repointed when `research/` was
    retired (#1897) could have broken silently, and were verified by hand
    instead. Vault-root resolution, the optional `.md` suffix and the
    backtick-is-code rule are Obsidian's, not this checker's invention.
    """
    problems: list[str] = []
    body = CODE_SPAN.sub("x", text)  # `[[x]]` in code is a literal, not a link
    for lineno, line in enumerate(body.split("\n"), 1):
        for target in WIKILINK.findall(line):
            if _wikilink_resolves(root, target, by_basename):
                continue
            problems.append(
                f"broken wikilink: {rel}:{lineno} names [[{target.strip()}]], which "
                f"resolves to nothing in the vault — Obsidian reads these from the "
                f"vault root, not from this document, and the .md suffix is optional "
                f"on the way in (#1897)")
    return problems


# 7. table structure. A table is a run of consecutive lines that all start with a
# pipe; its cell count is the header's, and every row must agree. The row shape
# that matters is a doubled leading `||`, which is what an edit produces when it
# rewrites a row it has already rewritten — the classic form of the defect.
FENCE = re.compile(r"^\s*(?:```|~~~)")
SEP_CELL = re.compile(r"^:?-{2,}:?$")


def _unfenced_lines(text: str) -> list[tuple[int, str]]:
    """(lineno, line) for every line outside a fenced code block, 1-indexed.

    A pipe row inside a fence is sample output or a literal, not a table: the
    corpus quotes pipe tables inside fences in several places, and reading those
    as markup is how a structural check turns into noise nobody trusts.
    """
    out: list[tuple[int, str]] = []
    fenced = False
    for lineno, line in enumerate(text.split("\n"), 1):
        if FENCE.match(line):
            fenced = not fenced
            continue
        if not fenced:
            out.append((lineno, line))
    return out


def _cells(line: str) -> list[str]:
    """The cells of a pipe row, with the outer delimiters dropped.

    Only meaningful for a line that is a row at all: a line with no pipe is a
    paragraph, a single leading pipe is a list bullet, and a line whose pipes
    are all inside backticks is prose about pipes. A row needs a closing pipe too,
    so a lone `|` in running text is never read as a one-cell table.

    Two kinds of pipe are not cell edges and are folded away first: one inside a
    code span, and one the author escaped as `\\|` (docs/skill_gaps.md writes a
    bit-pattern as `A<<24 \\| B<<16`, and counting that pipe as a delimiter reports
    a table defect that is not there).
    """
    stripped = line.strip()
    if not stripped.startswith("|"):
        return []
    body = re.sub(r"`[^`]*`", "x", stripped)  # a pipe inside code is not a cell edge
    body = body.replace("\\|", "x")           # nor is an escaped one
    if not body.endswith("|"):
        return []
    inner = body[1:-1]
    return [c for c in inner.split("|")]


def _is_separator(cells: list[str]) -> bool:
    return bool(cells) and all(SEP_CELL.match(c.strip()) for c in cells)


# #2222: the drift that predates the rule. Rows are `doc|path|line|symbol`, the same
# tuple the check reports. A row in here is REPORTED, not enforced, so a first run
# measures the corpus instead of failing it; a row outside it BLOCKS, so the corpus
# cannot grow. Generated by the documented command when the rule landed; shrink it as
# citations are fixed.
CLAIM_BASELINE = frozenset([
    ("docs/archive/visual-animation-audit.md", "game_state.c", 56, "anim_init"),
    ("docs/archive/visual-animation-audit.md", "draw_core.c", 780, "anim_update"),
])


# #2222: what a point citation claims. A citation preceded by an identifier claims
# that identifier is on that line. Rule 6 bounds the line to the file and stops there
# — its own opening comment says the assertion is "the line is inside one of them" and
# "it cannot fire on a file that has the line". That is right for a range, which names
# a span, and wrong for a point citation, which names exactly one line.
#
# Measured: docs/card_rendering.md cites `draw_card()` at src/card_render.c:59. It is
# at :234. Nothing noticed, because nothing looked.
#
# The claim is the identifier immediately before the citation, by the adjacency rules
# tools/audit_citations.py already uses: a short window, and only the forms the corpus
# actually writes. A citation with no identifier in that window has no claim to check
# and is reported as no-claim rather than guessed at.
# Paths that are never line-claimed: the reference game's own unpacked sources, and the
# checkout metadata and build output the corpus mentions only in prose.
CLAIM_SKIP = ("Balatro V0.11", "/build/", ".git/", "node_modules")
CLAIM_WINDOW = 28
CLAIM_STOP = {"TRUE","FALSE","NOTE","TODO","None","null","true","false","this","that",
              "with","from","line","file","the","and","for","see","src","docs","tools",
              "tests","scripts","Makefile"}
CLAIM_LOCATION = re.compile(
    r"(?<![\w:])"
    r"(?P<path>(?:(?:src|docs|tools|tests|scripts|assets)/[\w./-]+|[\w-]+)"
    r"\.(?:c|h|lua|py|mk|sh|json)):"
    r"(?P<line>\d+)(?:-(?P<end>\d+))?"
)


def _cited_claim(text: str, start: int) -> str | None:
    """The identifier the citation attributes the line to, or None."""
    win = text[max(0, start - CLAIM_WINDOW):start]
    m = re.search(r"`([A-Za-z_][A-Za-z0-9_]*)`\s*(?:\(\)?\s*)?$", win)
    if m and m.group(1) not in CLAIM_STOP:
        return m.group(1)
    # An identifier followed by () — and the closing paren is required. The
    # corpus writes citations as `word (path:line)`, where the paren belongs to
    # the citation, so `word (` claimed prose (measured: 22 of the 29 baselined
    # rows). Mirrors tools/audit_citations.py; see #2221.
    # (Note: this used to read `\x08` — a literal backspace — where `\b` belongs,
    # so these two rules silently never fired and only the backticked rule ran.)
    m = re.search(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(\s*\)\s*$", win)
    if m and m.group(1) not in CLAIM_STOP:
        return m.group(1)
    return None


def check_tables(rel: str, text: str) -> list[str]:
    """Rule 7 — every row of a pipe table carries its header's cell count.

    A table is a header row, an optional `|---|---|` separator, and its data rows,
    run together with no blank line between them. The separator is what makes a
    run of pipes a table rather than a list, so a block without one is left alone:
    this asserts agreement inside a table, not that a table exists.
    """
    problems: list[str] = []
    block: list[tuple[int, list[str]]] = []

    def flush() -> None:
        if len(block) >= 2 and _is_separator(block[1][1]):
            want = len(block[0][1])
            for lineno, cells in block:
                if len(cells) != want:
                    problems.append(
                        f"mangled table: {rel}:{lineno} has {len(cells)} cell(s) "
                        f"where its table's header has {want} — a row that does not "
                        f"match the header renders as a broken table in Obsidian "
                        f"(#1882)")
        block.clear()

    for lineno, line in _unfenced_lines(text):
        cells = _cells(line)
        if not cells:
            flush()
            continue
        block.append((lineno, cells))
    flush()
    return problems


# #2559 item 5: section references (`§N`) must resolve to one heading in the
# target document. Only numbered headings at outline depth <= 3 are section
# headings; deeper `#### 6. Upper shelf` entries are list-like element labels
# under `## 2. Build` and would make every §6 ambiguous.
_SECTION_HEADING = re.compile(r"^(#{1,6})\s+(.+?)\s*$")
_SECTION_NUM = re.compile(r"^(\d+[a-z]?(?:\.\d+)*)[.\s:]")
_SECTION_REF = re.compile(r"§\s*(\d+[a-z]?(?:\.\d+)*)")
_MD_LINK = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")
_MD_SPAN = re.compile(r"`([^`]+\.md)`")


def check_section_refs(root: str, live_docs: list[str], read_fn) -> list[str]:
    headings_cache: dict[str, dict[str, list[tuple[int, str]]]] = {}

    def headings(rel: str) -> dict[str, list[tuple[int, str]]]:
        if rel not in headings_cache:
            table: dict[str, list[tuple[int, str]]] = {}
            for lineno, line in _unfenced_lines(read_fn(os.path.join(root, rel))):
                m = _SECTION_HEADING.match(line)
                if not m or len(m.group(1)) > 3:
                    continue
                num = _SECTION_NUM.match(m.group(2).strip())
                if not num:
                    continue
                table.setdefault(num.group(1), []).append((lineno, m.group(2).strip()))
            headings_cache[rel] = table
        return headings_cache[rel]

    def resolve(src_rel: str, token: str) -> str | None:
        raw = token.split("#", 1)[0].split("|", 1)[0].strip()
        if not raw or raw.startswith(("http://", "https://", "mailto:")):
            return None
        if any(c in raw for c in TEMPLATE_CHARS):
            return None
        candidates = [os.path.normpath(os.path.join(os.path.dirname(src_rel), raw))]
        if raw.startswith("docs/") or raw in ("README.md", "GLOSSARY.md", "HOME.md"):
            candidates.insert(0, os.path.normpath(raw))
        for cand in candidates:
            for option in (cand, cand + ".md"):
                if option.endswith(".md") and os.path.isfile(os.path.join(root, option)):
                    return option
        return None

    problems: list[str] = []
    for rel in live_docs:
        for lineno, line in _unfenced_lines(read_fn(os.path.join(root, rel))):
            events: list[tuple[int, int, str, str]] = []  # pos, order, kind, value
            order = 0
            for m in _MD_LINK.finditer(line):
                target = resolve(rel, m.group(1))
                if target:
                    events.append((m.start(), order, "strong", target))
                    order += 1
            for m in _MD_SPAN.finditer(line):
                target = resolve(rel, m.group(1))
                if target:
                    events.append((m.start(), order, "weak", target))
                    order += 1
            for m in _SECTION_REF.finditer(line):
                events.append((m.start(), order, "ref", m.group(1)))
                order += 1
            events.sort()
            target = rel
            target_kind = "self"
            for _pos, _ord, kind, value in events:
                if kind in ("strong", "weak"):
                    target_kind = kind
                    target = value
                    continue
                use_target = target
                # A backticked changelog path is often a note, not the section
                # owner (`See CHG-x.md; §1–§6 unchanged`). Prefer the current
                # document when it is the unambiguous owner; markdown links bind.
                if target_kind == "weak" and len(headings(rel).get(value, [])) == 1:
                    use_target = rel
                entries = headings(use_target).get(value, [])
                if not entries:
                    if target_kind != "self":
                        problems.append(
                            f"missing section: {rel}:{lineno} cites §{value}, but "
                            f"{use_target} has no heading numbered {value}")
                elif len(entries) > 1:
                    where = ", ".join(str(n) for n, _ in entries)
                    problems.append(
                        f"ambiguous section: {rel}:{lineno} cites §{value}, which "
                        f"matches {len(entries)} headings in {use_target} (lines {where}) "
                        f"— a section number appears once")
    return problems


def basename_index(root: str) -> dict[str, list[str]]:
    """Every file in the tree keyed by basename, so a prefix-less location can be read at all.

    A basename is not unique here (`main.c` names two files), so the file half of a prefix-less
    location is the list of files carrying that name, not one path.
    """
    found: dict[str, list[str]] = {}
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in BASENAME_SKIP]
        for name in filenames:
            found.setdefault(name, []).append(
                os.path.relpath(os.path.join(dirpath, name), root))
    return found


# #2114. A version constant a document states must match the #define it names.
#
# docs/feature-parity.md advertised SAVE_VERSION 13 while src/game_types.h said
# 14, and the row cited game_types.h:1546 -- a line holding a comment about
# stakes. Every existing rule passed: the path resolved, the line was inside the
# file, the document was indexed and marked. Nothing in the corpus could see that
# the sentence was FALSE, because a bound check asks "is this line in range?"
# and the question here is "is this line what the document claims it is?".
#
# So this is not a citation check. It reads the number the document asserts and
# the number the source defines, and fails when they differ. Narrow on purpose: it
# fires only on the explicit `NAME <number>` spelling, so it cannot misread prose
# that merely mentions a version. Adding a constant here is one line; adding prose
# the checker cannot parse is not this rule's problem.
# The backticks are OPTIONAL and must be: the parity table writes
# `| SAVE_VERSION 14, min 8 (...) |` with the number bare in a cell.
# Requiring them was a check that could not see the very defect it was
# written for -- it passed the file the issue is about.
DECLARED_CONSTANT = re.compile(r"`?\b([A-Z][A-Z0-9_]{2,})\s+(\d+)\b`?")

# Where each constant is defined. Keyed by the name the document spells.
CONSTANT_SOURCES = {"SAVE_VERSION": "src/game_types.h"}


def check_declared_constants(root: str, docs: list[str]) -> list[str]:
    problems: list[str] = []
    for name, source in CONSTANT_SOURCES.items():
        src_path = os.path.join(root, source)
        if not os.path.exists(src_path):
            continue
        defined = None
        for line in read(src_path).split("\n"):
            m = re.match(rf"#define\s+{name}\s+(\d+)\b", line)
            if m:
                defined = m.group(1)
                break
        if defined is None:
            continue
        for rel in docs:
            if is_exempt(rel):
                continue
            for lineno, line in enumerate(read(os.path.join(root, rel)).split("\n"), 1):
                for cited, value in DECLARED_CONSTANT.findall(line):
                    if cited != name or value == defined:
                        continue
                    problems.append(
                        f"stale constant: {rel}:{lineno} states `{name} {value}` "
                        f"but {source} defines it as {defined} -- the document "
                        f"quotes a number the code has moved past")
    return problems


def check_cited_claims(root, rels, read, baseline):
    """A point citation preceded by an identifier must name a line holding it.

    Rule 6 above bounds a cited line to the file that names it. This rule asks the
    question the corpus has been making silently: if an identifier sits directly in
    front of the citation, the reader is being told it is on that line, and that is
    checkable.

    Ranges are exempt — they name a span, and a span is where the line-inside-the-file
    assertion is the honest one. Citations with no identifier in the window have no
    claim to check and are reported as no-claim, never guessed at.

    Baseline rows are reported: the first run is a measurement. Anything else blocks.
    """
    problems = []
    reported = 0
    for rel in rels:
        text = read(os.path.join(root, rel))
        for m in CLAIM_LOCATION.finditer(text):
            if m.group("end"):
                continue  # a range: named as a span, not a point
            path = m.group("path")
            if any(x in path for x in CLAIM_SKIP):
                continue
            full = None
            for cand in (os.path.join(root, path),
                         os.path.join(root, "src", path)):
                if os.path.isfile(cand):
                    full = cand
                    break
            if full is None:
                continue
            n = int(m.group("line"))
            try:
                with open(full, encoding="utf-8", errors="replace") as fh:
                    lines = fh.read().split("\n")
            except OSError:
                continue
            sym = _cited_claim(text, m.start())
            if not sym:
                continue  # no claim to check; reported by the audit, not guessed at
            if n < 1 or n > len(lines):
                # Rule 6 bounds only a citation written with a directory prefix or in
                # backticks (REPO_PATH / BARE_LOCATION). A bare basename without them
                # is invisible to both, so this rule bounds it too.
                problems.append(
                    "out-of-range citation: " + rel + " claims `" + sym + "` at "
                    + path + ":" + str(n) + ", but " + path + " has "
                    + str(len(lines)) + " line(s) — cite the symbol, or point at a line "
                    "that exists")
                continue
            if not sym:
                continue
            line = lines[n - 1]
            if sym.lower() in line.lower():
                continue
            key = (rel, path, n, sym)
            if key in baseline:
                reported += 1
                continue
            problems.append(
                "drifted citation: " + rel + " claims `" + sym + "` at "
                + path + ":" + str(n) + ", but that line reads `"
                + line.strip()[:70] + "` — cite the symbol, or point at the line that "
                "does the job now")
    if reported:
        print(f"  note  {reported} citation(s) in the pre-existing drift baseline; "
              "see docs/ for the list")
    return problems


def main() -> int:
    argv = sys.argv[1:]
    warn_only = "--warn" in argv
    root_arg = None
    if "--root" in argv:
        i = argv.index("--root")
        if i + 1 >= len(argv):
            print("usage: check-doc-index.py [--warn] [--root <dir>]", file=sys.stderr)
            return 2
        root_arg = argv[i + 1]
    known = {"--warn", "--root", root_arg}
    unknown = [a for a in argv if a not in known]
    if unknown:
        print(f"usage: {os.path.basename(sys.argv[0])} [--warn] [--root <dir>]",
              file=sys.stderr)
        return 2

    root = repo_root(root_arg)
    entry_path = os.path.join(root, ENTRY)
    if not os.path.exists(entry_path):
        print(f"FATAL: the entry point {ENTRY} does not exist", file=sys.stderr)
        return 2

    # The game-derived rule table, read from the guard rather than mirrored here. A
    # tree that cannot answer "is this path derived?" has not been judged, so its
    # absence is could-not-audit — never a pass (the guard's own contract, #2462).
    try:
        guard = guard_rules.parse_rule_table(read(os.path.join(root, GUARD)))
        guard_rules.assert_canary(guard)
    except (OSError, guard_rules.Unauditable) as exc:
        print(f"FATAL: cannot read the game-asset guard's rule table ({GUARD}): {exc}",
              file=sys.stderr)
        return 2
    entry = read(entry_path)

    docs = [os.path.join(dp, f)[len(root) + 1:]
            for dp, _, fns in os.walk(os.path.join(root, "docs"))
            for f in fns if f.endswith(".md")]
    docs = sorted(docs)
    root_md = sorted(f for f in os.listdir(root)
                     if f.endswith(".md") and os.path.isfile(os.path.join(root, f)))

    problems: list[str] = []
    indexed = 0

    # 6b (precondition). An ABSENT entry the guard already refuses is a second copy of
    # the guard's answer: the derived groups are read from its table, and a hand-kept
    # mirror is exactly the drift this removed. Report the duplicate so the mirror
    # cannot be reintroduced one path at a time.
    for path in sorted(ABSENT):
        rule = guard.explains_absence(path)
        if rule is not None:
            problems.append(
                f"redundant ABSENT entry: `{path}` is already refused by the guard "
                f"({rule.label}, {GUARD}) — the derived set is read from the guard's rule "
                f"table, so hand-listing it here is the second copy that drifts; remove the entry")

    # 9. a version the document states is the version the code defines (#2114).
    problems += check_declared_constants(root, docs)

    # 1 + 3. coverage and markers for everything outside the corpora. The entry
    # point is the index itself: it is named by nothing here, and the root README
    # is what makes it discoverable (check 5).
    for rel in docs:
        if is_exempt(rel):
            continue
        if rel != ENTRY:
            if f"]({rel[len('docs/'):]})" not in entry:
                problems.append(f"unreachable: {rel} is named by no index "
                                f"(add its row to {ENTRY})")
            else:
                indexed += 1
        head = read(os.path.join(root, rel)).split("\n")[:MARGIN]
        if not any(MARKER.match(line) for line in head):
            problems.append(f"unmarked: {rel} leads no line with a status marker "
                            f"in its first {MARGIN} lines")

    # 3 (cont). each corpus index is itself a document and must be marked and named.
    for index_rel in CORPORA.values():
        if index_rel not in MARKER_EXEMPT:
            head = read(os.path.join(root, index_rel)).split("\n")[:MARGIN]
            if not any(MARKER.match(line) for line in head):
                problems.append(f"unmarked: {index_rel} leads no line with a status marker")
        if f"]({index_rel[len('docs/'):]})" not in entry:
            problems.append(f"unreachable: {index_rel} is named by no index")

    # 2. every file in a corpus is named by that corpus's index.
    for corpus_dir, index_rel in CORPORA.items():
        # #2479: the change index is the table PLUS its per-change row fragments.
        # A record whose row is a fragment is indexed; without this, every change
        # that followed the new rule read as "unindexed".
        body = "\n".join(text for _, text in index_sources(root, corpus_dir, index_rel))
        files: list[str] = []
        for dp, _, fns in os.walk(os.path.join(root, corpus_dir)):
            for f in sorted(fns):
                if not f.endswith(".md") or f == os.path.basename(index_rel):
                    continue
                files.append(os.path.join(dp, f)[len(root) + 1:])
        unindexed = [rel for rel in files if os.path.basename(rel) not in body]
        for rel in unindexed:
            problems.append(f"unindexed: {rel} is not named by {index_rel}")
        # The two counts, named in the same breath as the defect. The state #1615 put
        # main in was "173 rows against 174 records", and a reader who has to run that
        # arithmetic themselves is a reader this line exists to spare (#1639).
        if unindexed:
            problems.append(
                f"corpus tally: {corpus_dir} holds {len(files)} file(s), "
                f"{index_rel} names {len(files) - len(unindexed)} of them "
                f"— {len(unindexed)} unnamed")

    # 2b. no corpus index names the same record twice (#1657, widened by #2479).
    #
    # docs/changes/INDEX.md carries `merge=union` (.gitattributes) so that two lanes
    # appending a row no longer conflict on a local rebase. Union only ever ADDS: a
    # lane that edited a row already on main would keep both versions with no conflict
    # marker, which is silent corruption rather than a merge to resolve. Main has
    # carried that state twice (1059 and 1549), so this is a detector for a real
    # signature, not a hypothetical one.
    #
    # #2479 adds a second source — docs/changes/rows/*.row, one row per change —
    # so the duplicate scan must span both. A row in the table and a fragment for the
    # same record is exactly the "both sources kept a version" state, and it is also
    # what a lane produces if it writes the fragment AND still appends a row. The
    # rule is over the logical table, so it does not care which source a row came
    # from.
    #
    # Keyed on the CHG column (the record filename), NOT the leading id: one issue
    # whose work lands in two changes gets two records under one id by design
    # (CHG-1545-boss-rule-parity / CHG-1545-boss-rules; check-chg-record.sh rule 2a
    # sends the second to a derived issue, and both rows are legitimate). Two rows
    # naming the same FILE are not.
    for corpus_dir, index_rel in CORPORA.items():
        index_path = os.path.join(root, index_rel)
        if not os.path.exists(index_path):
            continue
        seen: dict[str, tuple[str, int]] = {}
        header_pipes = None
        for label, text in index_sources(root, corpus_dir, index_rel):
            if label.endswith(ROW_SUFFIX):
                nrows = sum(1 for ln in text.splitlines() if ln.lstrip().startswith("|"))
                if nrows != 1:
                    problems.append(
                        f"malformed fragment: {label} holds {nrows} row(s) "
                        f"— one change holds one row")
            for lineno, line in enumerate(text.splitlines(), 1):
                if not line.lstrip().startswith("|"):
                    # A fragment is ONE row, so anything else in it is a defect the
                    # table has no equivalent for: a fragment that grew a header or a
                    # note would be silently skipped by every row rule below.
                    if label.endswith(ROW_SUFFIX) and line.strip():
                        problems.append(
                            f"malformed fragment: {label}:{lineno} is not a table row "
                            f"— a {ROW_SUFFIX} file holds exactly one `| … |` line")
                    continue
                if header_pipes is None:
                    header_pipes = line.strip().strip("|").count("|") + 1
                cells = [c.strip() for c in line.strip().strip("|").split("|")]
                if not cells or set(cells[0]) <= set("-: "):
                    continue  # the header separator row
                if label.endswith(ROW_SUFFIX) and len(cells) != header_pipes:
                    problems.append(
                        f"malformed fragment: {label} has {len(cells)} column(s); "
                        f"the table header has {header_pipes}")
                # the CHG cell is the one holding a CHG-*.md reference
                ref = next((c for c in cells if re.search(r"CHG-\d+-\S*\.md", c)), None)
                if not ref:
                    continue
                if ref in seen:
                    prev_label, prev_line = seen[ref]
                    if prev_label == label:
                        where = f"(lines {prev_line} and {lineno})"
                    else:
                        where = f"({prev_label}:{prev_line} and {label}:{lineno})"
                    problems.append(
                        f"duplicate row: {label} names {ref} twice {where} "
                        f"— a record has one row")
                else:
                    seen[ref] = (label, lineno)

    # 2c. one record per change-record id, across the WHOLE corpus (#1979).
    #
    # 2b above keys on the record FILE, so it enforces one row per record. This
    # keys on the id, and the id is the thing that carries the uniqueness rule:
    # the record id *is* the issue number, so two records under one id means one
    # issue is claimed twice (check-chg-record.sh rule 2, #1551). That rule is
    # branch-local BY DESIGN — it only judges the records this branch adds, so
    # the historical counter-numbered series cannot make every branch red — which
    # is exactly why a duplicate that already landed was invisible: id 1545 sat
    # on two records until #1965 found it and #1978 re-filed one of them.
    #
    # Read from the corpus FILES rather than from INDEX rows, so a duplicate
    # record is caught even if its row is missing or merged into another row's
    # cell — the 005-008 rows name both files in one cell ("A.md / B.md"), which
    # is why 2b cannot see them: it reads that cell as a single key.
    for corpus_dir, index_rel in CORPORA.items():
        corpus_path = os.path.join(root, corpus_dir)
        if not os.path.isdir(corpus_path):
            continue
        by_id: dict[str, set[str]] = {}
        for dirpath, _dirnames, filenames in os.walk(corpus_path):
            for name in filenames:
                m = re.fullmatch(r"CHG-(\d+)-(\S+?)\.md", name)
                if m:
                    by_id.setdefault(m.group(1), set()).add(name)
        for rec_id, refs in sorted(by_id.items(), key=lambda kv: int(kv[0])):
            if len(refs) < 2:
                continue
            allowed = GRANDFATHERED_IDS.get(rec_id)
            if allowed is not None and refs == allowed:
                continue
            if allowed is None:
                why = ("it is not in GRANDFATHERED_IDS — a new duplicate id is "
                       "always a finding")
            else:
                why = (f"GRANDFATHERED_IDS holds {sorted(allowed)} for it, so the "
                       f"claimant set changed — grandfather the exact set, or "
                       f"re-file one of them")
            problems.append(
                f"duplicate id: {corpus_dir} has {len(refs)} records under id "
                f"{rec_id} ({', '.join(sorted(refs))}) — one issue holds one "
                f"record, and the id is the issue number; {why}")

    # 4. relative links resolve — in live documents only. A dated record names the
    # paths that existed when it was written; that a path has since moved is not a
    # defect in the record, so the corpora are exempt.
    link_targets = [d for d in docs if not is_exempt(d)] + root_md
    for rel in link_targets:
        base = os.path.dirname(os.path.join(root, rel))
        for target in LINK.findall(read(os.path.join(root, rel))):
            if target.startswith(("http://", "https://", "mailto:", "#")):
                continue
            if any(c in target for c in TEMPLATE_CHARS):
                continue
            clean = target.split("#", 1)[0]
            if not clean:
                continue
            if not os.path.exists(os.path.normpath(os.path.join(base, clean))):
                problems.append(f"broken link: {rel} -> {target}")

    # 6. backticked repo paths in live documents resolve, or the document says why
    # they do not. The links above are the class a reader can click; this is the
    # class a reader is merely misled by — "the grid is built in `src/ui/ui_grid.c`"
    # sends them nowhere when that file has moved, and nothing failed on it. A token
    # that also names a line (`src/ui/ui.c:1790-1793`) is bounded as well: the file
    # half resolves here, the line half is compared against the file's length.
    by_basename = basename_index(root)
    lengths: dict[str, int] = {}
    for rel in link_targets:
        reported: set[str] = set()
        beyond: set[tuple[str, int, int]] = set()
        bare_beyond: set[tuple[str, int, int]] = set()
        for line in read(os.path.join(root, rel)).split("\n"):
            # The cue has to come from the prose *around* the path: `src/generated/`
            # is itself spelled "generated", so a line that only names it would
            # otherwise supply its own reason for being absent.
            residue = REPO_PATH.sub("", line)
            for path, first, last in REPO_PATH.findall(line):
                if path in reported:
                    continue
                full = os.path.join(root, path)
                if not os.path.exists(full):
                    reported.add(path)
                    # Curated first (build outputs, retired names), then the guard's
                    # table (game-derived: absent by design, supplied by the derivation).
                    # The guard is consulted, not copied, so its next rule lands here too.
                    reason = ABSENT.get(path)
                    if reason is None:
                        rule = guard.explains_absence(path)
                        if rule is not None:
                            reason = (f"game-derived — the guard refuses it ({rule.label}, "
                                      f"#2609); `make assets-from-game` writes it locally")
                    if reason is None:
                        problems.append(
                            f"dead path: {rel} names `{path}`, which does not exist — point at "
                            f"the file that does the job now, say in prose that it is gone, or, "
                            f"if a public tree deliberately carries no copy, let the guard's "
                            f"rule table name it ({GUARD}) or add it to ABSENT in this script")
                    elif not ABSENT_CUE.search(residue):
                        problems.append(
                            f"unmarked dead path: {rel} names `{path}` without saying why it is "
                            f"absent ({reason}) — an allow-listed name has to read as "
                            f"absent, or it is a live path to the reader")
                    continue
                # The line half. A citation past the end of the file it names resolves
                # to nothing, and nothing else in the corpus notices (#1611).
                # findall() hands back '' for a group that did not participate.
                if not first or not os.path.isfile(full):
                    continue
                a = int(first)
                b = int(last) if last else a
                if (path, a, b) in beyond:
                    continue
                beyond.add((path, a, b))
                n = line_count(full)
                if b > n:
                    cited = f"{path}:{a}" + (f"-{last}" if last else "")
                    problems.append(
                        f"stale line: {rel} cites `{cited}`, past the end of {path} (the file "
                        f"has {n} line(s)) — cite the symbol, or point at the line that does "
                        f"the job now")

            # The same bound for a location written without a directory prefix. There is no
            # directory to resolve, so the assertion is the weaker monotone one: the line has to
            # be inside at least one file carrying that basename. A basename that names no file in
            # this tree is not a path claim at all — `card.lua:64` is the reference game's source,
            # which is not here — and is left alone.
            for base, first, last in BARE_LOCATION.findall(line):
                candidates = by_basename.get(base)
                if not candidates:
                    continue
                a = int(first)
                b = int(last) if last else a
                if (base, a, b) in bare_beyond:
                    continue
                bare_beyond.add((base, a, b))
                for c in candidates:
                    if c not in lengths:
                        lengths[c] = line_count(os.path.join(root, c))
                longest = max(lengths[c] for c in candidates)
                if b > longest:
                    cited = f"{base}:{a}" + (f"-{last}" if last else "")
                    if len(candidates) == 1:
                        where = f"{candidates[0]} (the file has {longest} line(s))"
                    else:
                        where = ("every file with that name (" + ", ".join(
                            f"{c} {lengths[c]} lines" for c in candidates) + ")")
                    problems.append(
                        f"stale line: {rel} cites `{cited}`, past the end of {where} — cite the "
                        f"symbol, or point at the line that does the job now")

    # 6b. a point citation's claim. Same live-document scope and the same
    # dated-record exemption as every other rule that reads a document.
    problems.extend(check_cited_claims(root, link_targets, read,
                                       CLAIM_BASELINE))

    # 7. table structure — in live documents, for the same reason as the links
    # above: a dated record's tables were right when it was written, and a mangled
    # row in a live document is a broken table a reader has to notice for
    # themselves.
    for rel in link_targets:
        problems.extend(check_tables(rel, read(os.path.join(root, rel))))

    # 8. wikilinks — Obsidian's `[[…]]`, which the markdown link rule cannot see.
    # Same exemption: a dated record named a document that existed when it was
    # written, and correcting history is not what a dated corpus is for.
    for rel in link_targets:
        problems.extend(check_wikilinks(root, rel, read(os.path.join(root, rel)),
                                         by_basename))

    # 9 (#2559): section references against the target document's headings.
    problems.extend(check_section_refs(root, link_targets, read))

    # 5. the entry point is reachable from the repository front page.
    if "docs/README.md" not in read(os.path.join(root, "README.md")):
        problems.append("undiscoverable: the root README.md does not link docs/README.md, "
                        "so a reader who clones the repo never reaches the documentation map")

    if problems:
        label = "warn" if warn_only else "FAIL"
        print(f"[{label}] docs corpus: {len(problems)} problem(s)")
        for p in problems:
            print(f"  · {p}")
        if warn_only:
            return 0
        print(f"\n  {indexed} document(s) reachable from {ENTRY}.")
        print("  Rules: docs/README.md; the checks are in this file's header.")
        return 1

    print(f"docs corpus ok: {indexed} document(s) reachable from {ENTRY}, "
          f"all marked, every link resolves, every backticked repo path resolves")
    return 0


if __name__ == "__main__":
    sys.exit(main())
