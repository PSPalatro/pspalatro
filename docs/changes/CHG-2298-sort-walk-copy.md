---
type: doc
status: done
area: project
tags: [tests, test-debt]
---

# CHG-2298-sort-walk-copy

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Same vein as #2296. `ui_sort_layer_walk` (`src/ui/ui_builders.c:185`) has been outside the `#ifndef HOST_TEST` guard since #2057, yet the test tree treated it as unavailable — and every suite told a different wrong story (wrong file `ui.c`, "HOST_TEST-excluded tail", three stale line numbers). `test_blinds_builder.c` carried a `weak` verbatim 15-line copy while `BLB_SRCS` already links the real function: shadowed, unreachable.

## Approach

Delete the dead copy (replace with a pointer comment); correct the false premise in the 6 stubbing suites that state one, to the true sentence (defined in `ui_builders.c` outside the guard since #2057; this suite does not link that file). Keep all stubs — whether unlinked suites should link `ui_builders.c` is the deferred #2057 dependency decision. Bare stubs with no false claim untouched. The mutation check from the plan ran FIRST and inverted the finding (see Verification): the coverage gap it exposed is filed separately, not smuggled in.

## Tasks

- [x] Mutation check before deleting (both mutants) + report on issue
- [x] Delete dead copy; correct 6 stale comments; full build + run green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, test-only comment/code deletion; production untouched

## Mutation check (ran before any deletion)
- Real sort with recursion removed → `test_blinds_builder` (126 checks) PASS
- Real sort fully neutered → `test_blinds_builder`, `test_booster_open`, `test_ui_builders`, `test_collection_runinfo_focus` all PASS
- Conclusion: no host suite asserts layer ordering. Reported on #2298; coverage gap filed separately.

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
