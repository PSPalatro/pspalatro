---
type: doc
status: done
area: project
tags: [build, make]
---

# CHG-2291-stale-dep-files

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Fallout of #2284: deleting `src/ui/ui_card.c` broke every incremental tree — the previous build's `src/main.d` names the deleted file as a prerequisite of `src/main.o`, and `make clean` (PSPSDK `build.mak`) never removed `.d` files, so the stale reference survived cleaning. Only workaround was manual `find -delete`. Same shape for any future source or header deletion.

## Approach

Two lines in the root Makefile, both standard: `DEPFLAGS = -MMD -MP` so new depfiles carry a phony empty rule per prerequisite (prevents recurrence, covers headers too), and `EXTRA_CLEAN += $(OBJS:.o=.d)` — the extension point PSPSDK's `clean` already honors — so `make clean` heals trees holding pre-MP depfiles. `tests/unit/Makefile` uses no depfiles, untouched.

## Tasks

- [x] Add -MP + EXTRA_CLEAN depfiles
- [x] Fault-injection proof (exact issue error → healed both ways) + full build; land via PR

## Verification

- [x] Build passes (`make clean && make`) — EBOOT clean; fault-injection reproduces the exact issue error on a stale `.d`, then heals via phony rule AND via `make clean` (1→0 `.d` files), rebuild green (see below)
- [x] Tests pass (`make test`) — n/a to host tests (separate makefile, no depfiles); CI Unit Tests job covers
- [ ] Visual verification (if UI change) — n/a, build-system only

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
