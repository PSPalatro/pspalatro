---
type: doc
status: done
area: project
tags: [test, harness, selftest]
---

# CHG-2258-harness-arg-control

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

#2252 shipped the relative-HOME fix with manual verification only: nothing in `tests/unit/` drove the harness's arg path, so a revert would pass silently. This adds the missing control.

## Approach

New `tests/unit/check_golden_home_selftest.sh` in the repo's selftest shape (`set -eu`, mktemp fixture, checks/failures counters, wired as its own `check-golden-home-selftest` target in `run:`). It drives the shipped harness with a relative `--home` and observes the export via `bash -x` — deliberately not via a probe child, because the first surviving children need an emulator or a `python3` that itself dies under a hermetic HOME on shimmed machines (measured during development: dyld abort). Five cases: absolute export, hermeticity (under the calling dir), revert-fails (surgery-verified), missing-`--home` errors, all green.

## Tasks

- [x] Write the control; prove it fails on the pre-fix harness shape
- [x] Wire `check-golden-home-selftest` into `tests/unit/Makefile` (`run:` + `.PHONY`, one rule per target per #2159)
- [x] `check-gate-wiring` passes; full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (selftest shell + Makefile wiring + record only)
- [x] Tests pass (`make test`) — new control 5/5; `check-gate-wiring` 35/35; full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, no UI touched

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
