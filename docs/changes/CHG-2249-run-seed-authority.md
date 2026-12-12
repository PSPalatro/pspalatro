---
type: doc
status: done
area: project
tags: [rng, determinism, qa]
---

# CHG-2249-run-seed-authority

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`game_init_logic()` seeded the RNG from the wall clock (or the sticky QA override) on every call — including every `game_restart_game()`. So a seed set at run start could not survive a restart: SEED then WARP dealt different hands across identical runs. The run-start path (`game_start_run()`) already seeded coherently from `run.seed`; the init path clobbered it.

## Approach

`run.seed` is the single seed authority: init never reseeds (streams persist across restarts deterministically), boot seeds wall-clock once in `main.c` (identical values to before), run starts seed from `run.seed` as before. The SEED verb writes `run.seed` text plus the immediate uint apply (asked==applied preserved); the sticky `qa_seed_active/value` symbols are retired (fully gone from code). Boot behavior bit-identical; golden determinism untouched (`FRAMEBUFFER_DUMP` override runs after).

## Tasks

- [x] Remove seeding from init; wall-clock seed once at boot
- [x] SEED verb mirrors into `run.seed`; retire the sticky symbols
- [x] Host test: init/restart preserve streams, run.seed survives (bite proven: revert SIGABRTs)
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — new rng-preservation cases green; revert aborts; full `tests/unit run` green (see below)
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
