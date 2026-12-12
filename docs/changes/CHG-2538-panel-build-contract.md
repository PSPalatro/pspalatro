---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2538-panel-build-contract

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-21 |
| Last updated | 2026-10-21 |
| Owner | build agent |

## Context

The map's destination is a spec a build agent can execute. Four design documents hold the geometry,
the contents and the colours, and none of them holds the things a build actually turns on: what draws
over what, which inputs are locked and for how long, where the cursor may go, and what "done" means.

## Approach

`docs/design/specs/panel.md` is a **contract, not a fifth copy**. It states explicitly that where it
disagrees with a design document, the design document wins — because the failure this week was always a
fact stated twice and updated once.

What it adds:

- **draw order**, back to front, including the two overlays and the one screen (deck info) that covers
  the sidebar;
- **a state table** per phase, and the rule that 54 never shows two occupants at once;
- **two locks** with different lifetimes — the scoring lock ends when the scoring pass ends, the entry
  lock ends after a fixed 20 frames — and the decision that a press during entry is **queued**, not
  dropped, since entries are never skippable;
- **the focus graph**: three zones, no wrap, and "unavailable is not a stop";
- **the two transition durations** the design fixes, with `MOTION_SETTLE_CAP` left as a liveness guard;
- **acceptance**: overflow, the registry, occupancy, locks, goldens — with "cannot record goldens" called
  incomplete rather than green.

## Tasks

- [x] `docs/design/specs/panel.md` written as a build contract, not a design restatement
- [x] Indexed in `docs/README.md` ("Proposed")
- [x] Acceptance section names the five checks and refuses to call a golden-less build green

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
