---
type: doc
status: done
area: project
tags: [licence, provenance, legal]
---

# CHG-2615-licence-artefacts

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

#2615 decided the licence position: **all rights reserved, stated explicitly**, with no
open-source licence text. The repository had been carrying GPLv3 since `53e6b8c7`, and the
research behind #2608 showed the grant was the one claim the evidence could not support — the C
port is documented as a line-by-line translation of the game's extracted Lua, so a licence that
asserts the whole tree is one work the author may license is an authorship claim in stronger
words than the history allows.

The decision also settles that the evidence publishes while the legal argument does not: readers
get a checkable per-path provenance record, counsel gets the analysis. Withdrawing the claim
therefore means deleting the file that makes it, not editing it into a narrower grant — a
carve-out inside GPLv3 still asserts the whole-work authorship the history contradicts.

## Approach

Four artefacts, one branch, no `src/` change.

- **`PROVENANCE.md`** at the root, generated from the #2607 measurement. One row per path group,
  marked derived / ours / generated, each carrying the commit or generator that shows it. Split
  into what ships, what is removed before publication, what a build takes from the reader's own
  copy, and the port's own status. Derived groups are written as plain text rather than code
  spans on purpose: `check-doc-index.py` resolves every backticked repo path, and #2609 deletes
  those paths, so a code span would be a reference that breaks by design.
- **`NOTICE`**: one page — what the tree contains, what it does not, that the GPLv3 grant is
  withdrawn, and that the reader supplies `game.love` and runs `make assets-from-game`.
- **`README.md`**: GPLv3 badge and its line removed; §License replaced with the all-rights-
  reserved terms, the withdrawal stated, and the two things the terms do not claim (Balatro, and
  the port's derivative status); the header legal notice corrected to say what the fixed tree
  supports instead of "no copyrighted assets".
- **`LICENSE`**: deleted. The GPLv3 text granted rights the author may not hold, so withdrawing
  the claim means withdrawing the file.

`tests/gates/path-map.overlay.toml` gains `NOTICE` and `PROVENANCE.md` as `build = false` root
files and keeps the `LICENSE` entry, with a comment: the deletion is a changed path, and an
unnamed root-level path is a coverage gap.

The rights holder is **The PSPalatro authors**, filled by the maintainer on 2026-11-29; the draft
would not invent one, and that was the one thing blocking merge.

## Tasks

- [x] Branch `docs/2615-licence-artefacts` from `origin/main`, change record scaffolded
- [x] `PROVENANCE.md` written from the #2607 table, portable (no absolute path, no session id, no handle)
- [x] `NOTICE` written
- [x] `README.md`: badge removed, legal notice corrected, §License replaced
- [x] `LICENSE` deleted
- [x] Path map updated for the added and deleted root files
- [x] Maintainer fills the rights holder before merge — chose *The PSPalatro authors*

## Verification

- [x] `make check-docs-portable` — ok, 799 file(s) under `docs/`
- [x] `make check-docs` — 148 documents reachable, all marked, every link and backticked path resolves
- [x] `make edit-gate` — verdict ok, 7 paths, build: no, 0 suites
- [x] `python3 tools/scrub_docs.py`'s own scanner run by hand over `PROVENANCE.md` and `NOTICE` — clean
- [ ] Build and suites — not run: no `src/`, `tests/unit` or asset change. Deliberately not the
      landing gate either, for the same reason (no frame can move)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The one irreversible-looking edit is the `LICENSE` deletion. A reviewer who wants it undone
  needs a new licence decision, not a revert: git history keeps the text, and the terms statement
  says the grant is withdrawn.
- The README legal notice and §License describe the tree **after** #2609 removes the derived art.
  At this commit the derived files are still tracked — including the gameplay screenshot embedded
  at the top of `README.md` — so both statements become true when those exclusions land. The PR
  says so, because a reviewer reading the header notice beside that embed is right to ask.
- `CONTRIBUTING.md` is untouched: the 2025-10-05 takedown disclosure stays as it is (decision 5).
  Its "Copyrighted assets" section still contradicts itself — it forbids Balatro textures and
  then says committed textures live in `assets/` — and that repair belongs to the exclusion
  ticket, which is also where the broken user-provided path is fixed.
- The rights holder is *The PSPalatro authors*, chosen by the maintainer; inventing a name would be a
  claim this session cannot check.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
