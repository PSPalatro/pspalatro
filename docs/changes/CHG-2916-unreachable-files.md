---
type: doc
status: in-progress
area: project
tags: [cleanup,release]
---

# CHG-2916-unreachable-files

Issue: https://github.com/scotthawes/PSP-latro/issues/2916

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Second pass of the sweep, re-run on the tree after #2914 — the first pass kept
`.maestro/` by counting an inbound reference from a script nobody called, so the rule
is now stated properly: a file is used when something reaches it from an **entry
point** (a Makefile target, a hook, CI, or a doc a human follows).

Of the 25 files with no inbound mention at all, 20 are reached through an entry point.
Five are not.

## Removed

| File | Why |
|---|---|
| `scripts/add-frontmatter-all.sh` | one-off frontmatter migration; `check-doc-index.py` now enforces the shape |
| `templates/issue.md`, `templates/issue-note.md` | issue templates for the retired tracker; GitHub reads `.github/ISSUE_TEMPLATE/` |
| `tests/font_5x7_data.h` | defines an array no translation unit includes |
| `tests/font_test_game.c` | dev-only harness; its own header says "include in main.c during development only" and nothing does |

## Kept, because an entry point reaches them

| Files | Entry point |
|---|---|
| `tests/unit/test_colors.c`, `test_particles_preamble.h`, `dispatch_renew_control.py`, three `check_*_selftest.sh` | `tests/unit/Makefile` targets, including `-include` |
| `assets/runtime/fonts/font_3x6.fnt/.png` | `FONT_FILES = $(wildcard assets/runtime/fonts/font_*.*)` — the deploy set |
| `scripts/golden-require-record.sh` | a `Makefile` target |
| `semgrep-rules/no-unbounded-strcpy.yml` | `semgrep --config semgrep-rules` runs the directory |
| `assets/generated/specs/joker_card.spec*.{json,txt}` | `tools/sprite_loop.py`'s `--analyze` / `--spec` workflow |
| `tools/prototype/*.html` | linked from the design wireframes and `docs/plans/` |
| `scripts/scrape-guidb.py`, `scripts/mr.py` | provenance of committed scraper output (#2607) and the #2098 reachability measurement |
| `.clangd`, `.github/ISSUE_TEMPLATE/agent-task.md` | tool config, and a template GitHub reads by convention |

## Verification

- [x] `check-doc-index.py` — corpus green
- [x] `scripts/check-context.sh` — references valid
- [x] `scripts/check-no-game-assets.sh` — none game-derived
- [x] `make edit-gate` — build ok; exit 3 for the five deleted non-code paths
- [ ] Visual verification — N/A

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The pattern the two passes taught: most "unused" files in this repo are referenced
through a mechanism a text search cannot see — a wildcard, a `-include`, a directory
argument, or GitHub's own template convention. The five that went are the ones with
no such mechanism above them.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
