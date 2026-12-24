---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2559-implementation-findings

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

Four design contradictions were found while building, and all four were fixed in passing. The fixes
live on `main` as a diff, which means the specifications still read as though they were always right —
and the next reader re-derives the mistake.

## Approach

A **one-line note beside the sentence that was wrong**, saying what the build found. Not a separate
errata file, which drifts from the specs it describes.

- `sidebar.md` §7: "keeps 358 px" vs "gains 18" — the panel's shrink pays for content, so the play
  area is 376 and `CANVAS_X` is 104. The sentence that said "keeps 358" is gone.
- `sidebar.md` §7.1: "32 is invisible in game" vs "the border takes the top slot's occupant" read as a
  contradiction until 54 was understood to take turns.
- `ingame.md` §8: "play zone" and "hand zone" named a phase that does not exist — the action bar and
  the hand are never on screen together.
- `panel.md` §2: the general rule the four share — **a region is not specified until its contents
  are**. "Empty in this phase" is a state; "the hand" is not a specification.

## Tasks

- [x] `sidebar.md` §7 and §7.1 annotated
- [x] `ingame.md` §8 annotated
- [x] `panel.md` §2 carries the general rule
- [x] Tooling issues left in #2559 — different audience, different lifetime

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]

## Follow-on — the preflight's verdict row (22 Oct)

The harness preflight added above printed `CLEAR`, exited 0, and the gate still reported
**COULD NOT AUDIT**, blocking every branch that ran it — including a docs-only one that
captures nothing.

`verdict_state()` maps a `(check, exit code)` pair to a state, and an **unknown check name
falls through to `error` for every exit code**, including 0. `check-capture-harness` was
added to the gate without a row in `scripts/lib/verdict.sh`.

Two rows: `0 → ok`, `2 → could-not-audit` (BUSY, or no licensed archive). Verified
directly: `verdict_state check-capture-harness 0` → `ok`; `2` → `could-not-audit`.

Found by the #2549 implementer, whose gate was the first to use the check — not by review
of the change that introduced it.

## Follow-on — golden-update screen argument validation (24 Dec)

The retro finding in #2559 still applied to `scripts/golden-update.sh`:
repeated `--screens` flags silently overrode earlier ones, `--all` plus
`--screens` silently chose `--all`, and a mistyped `name:id` pair was captured
under the wrong screen name and "verified" against its own capture.

- `golden-update.sh` now rejects a second `--screens` flag and `--all` combined
  with `--screens`.
- Every pair is checked against `GOLDEN_ALL_SCREENS`: unknown screen, missing or
  non-numeric slot, and wrong slot id are refused with the expected id named.
- Added `tests/unit/check_golden_update_args.sh` + checks fragment covering all
  four refusal cases and the valid `menu:0 title:4` print-only selection.
- Plan: `docs/plans/2559-golden-update-args.md`.

## Follow-on — status auto-repair and tracker doc (24 Dec)

Two more retro items from #2559 were still live:

- `scripts/pre-commit-checks.sh` now repairs a stale `docs/STATUS.md` before
  evaluating the `doc-status --check` bound (runs `scripts/doc-status.py`,
  stages the regenerated file, then runs the check; if `gh`/network is
  unavailable the check still fails closed).
- `docs/agents/issue-tracker.md` now gives the numeric REST id lookup
  (`gh api repos/scotthawes/PSP-latro/issues/N --jq .id`), explains why the
  GraphQL node id from `gh issue view --json id` is rejected (HTTP 422), and
  states that a sub-issue has exactly one parent.

The section-reference rule is also now in `scripts/check-doc-index.py` (rule 9):
a `§N` tied to an explicit target on its line resolves against numbered headings
at outline depth <= 3 and fails when missing or duplicated; bare self-document
references are checked when the number exists there. Current-corpus findings
were fixed: `background_animation.md` had two `### 2.10` headings (second moved
to `2.13`), `ARCHITECTURE.md` had duplicate `## 14`/`## 15` headings (second
pair renumbered `16`/`17`), and `docs/plans/2554-locks-and-drop.md` pointed at
the old `panel.md` §6.4 (now §6). `check_doc_index_selftest.sh` gained missing
and ambiguous section fixtures.
