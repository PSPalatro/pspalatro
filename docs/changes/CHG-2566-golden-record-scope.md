---
type: doc
status: done
area: project
tags: [chg, golden, tests]
---

# CHG-2566-golden-record-scope

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

The compare path derives its screens (`golden-fast.sh`: diff ∩ declared sources, plus a
core backstop); the record path did not. With no `--screens`, `golden-update.sh` recorded
all 25 screens and captured each twice, so a one-screen change paid ~50 captures.

## Approach

- A shared derivation, `scripts/golden-scope.sh`, pure over a changed-file list so a
  selftest can pin it. `--core` is the compare path's backstop; the record path omits it —
  a re-record of a screen whose frame did not move only churns a good anchor.
- `golden-update.sh`: no flags → derive; `--all` → every screen, explicitly; `--print-only`
  → the set and reasons without a capture; empty set → a sentence and exit 0.
- Shared infra or an untracked source still widens to all, with the reason printed.
- Verification per screen is untouched (#1542).

## Tasks

- [x] `scripts/golden-scope.sh` with `--core`, `--changed-file`, `--untracked-file`
- [x] `golden-update.sh` derives by default, `--all` explicit, `--print-only`, empty set reported
- [x] `tests/unit/check_golden_scope.sh` + `checks/golden-scope.mk` (7 cases)

## Verification

- [x] `bash tests/unit/check_golden_scope.sh` — 7/7
- [ ] `make edit-gate`
- [ ] A scoped `golden-update` on a real change, once the capture harness is free (another
      session was recording when this landed)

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
