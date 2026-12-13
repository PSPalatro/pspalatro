---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2524-golden-row

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-21 |
| Last updated | 2026-10-21 |
| Owner | build agent |

## Context

#2522 shipped the gate verdict table, and the run that shipped it showed 23 rows with
**no golden row**. The golden step's `stale` outcome prints its own warning rather than
going through `fail()`, so it recorded nothing — the one step whose "STALE (not a pass)"
wording took #2480 to get right was the one the summary did not surface.

## Approach

One record call beside the existing warning, in the `stale` arm of the golden step's
state switch. The verdict and the exit code do not change: `stale` was already a finding
that does not fail the merge, and it still is. This is reporting only.

The test gained the assertion that would have caught it: the gate must contain a golden
row record, because the step that prints its own line is exactly the step a `pass()`/
`fail()`-only summary misses.

## Tasks

- [x] `verdict_summary_record findings "golden anchors stale …"` in the `stale` arm
- [x] `tests/unit/check_gate_summary.sh` asserts the gate records a golden row

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (reporting only)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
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
