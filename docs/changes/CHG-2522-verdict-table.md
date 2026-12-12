---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2522-verdict-table

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The gate prints roughly 3,000 lines on a clean run, and the lines that decide whether the
branch may merge are scattered through them. Twice in one session a red step was only
found because the log was grepped: `make test`, and a `❌ FAIL: cppcheck` 250 lines up.
A gate read by its tail is a gate you are guessing about.

## Approach

A row is recorded where the verdict is **decided**, and the table prints last.

- **The seam is `pass()`/`fail()`** — every step already reports through those two calls,
  so a new check gets a row for free and the summary cannot become a second list to
  maintain.
- **The collector lives in the verdict module**, beside the state vocabulary it formats, so
  a row and a state cannot drift.
- **`skipped` renders rather than being absent** — a short table must not read as a clean
  one.
- **The exit code is repeated in the table**, so the table and the process status cannot
  disagree.
- **The table prints last**, so `tail` is a correct way to read a gate run and a pasted
  result carries its own verdict.

## Tasks

- [x] `verdict_summary_reset/record/print` in `scripts/lib/verdict.sh`
- [x] `pass()`/`fail()` in the gate record a row; the table prints before the exit
- [x] `tests/unit/check_gate_summary.sh` — every state, a finding does not hide rows,
      skipped appears, the exit code repeats, and the table is last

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
