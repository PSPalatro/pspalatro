---
type: doc
status: done
area: project
tags: [saves, diagnostics, unlock]
---

# CHG-2961-diagnostic-save-isolation

Issue: https://github.com/scotthawes/PSP-latro/issues/2961

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

Decks with discovery unlock thresholds (Blue 20, Yellow 50, Green 75, Black 100)
unlocked without completing a run, and the collection showed every item
discovered. The active save's `collection.dat` was 203 bytes of `0xFF` plus a
`0xFF` edition byte — exactly the synthetic state `src/mem_measure.c` sets for
the worst-case collection memory walk.

`mem_measure_run()` leaves that state in memory and returns to `main()`, whose
exit path calls `game_save_checkpoint()` → `game_save_settings()` →
`game_save_collection()`. With the same `DISC_ID` the diagnostic build wrote the
fabricated collection into the player's `SAVE_PATH/collection.dat`. Afterwards
`game_discovery_total()` counted ~208 discoveries, so the discovery-gated decks
unlocked with no play. The same profile still had `wins = 0` and
`max_stake[] = -1` for every deck (stakes remained locked).

## Approach

- Add `SAVE_WRITES_DISABLED` in `src/save.h` for non-player diagnostic/capture
  builds: `MEM_MEASURE`, `RENDER_TEST`, `INGAME_DUMP`, `CARD_VISUAL_TEST`,
  `BG_TUNE_SWEEP`.
- Under that macro, make every save mutation a successful no-op:
  `save_blob()` (profile, collection, run, highscores), `game_save_settings()`,
  `game_delete_save()`, `game_save_challenges()`, `save_commit_atomic()`,
  `save_recover_backup()`, `save_restore_backup()`, and the post-load
  stale-backup removal. Reads keep working unchanged.
- Add `test_diagnostic_save_disable` (`-DMEM_MEASURE`) exercising every writer
  with the all-0xFF collection state and asserting no files are created, an
  existing `save.dat` is preserved, and backup recovery leaves the disk alone.

## Tasks

- Added the `SAVE_WRITES_DISABLED` guard to `src/save.h`, `src/save.c`,
  `src/save_settings.c`, `src/save_run.c` and `src/challenge.c`.
- Added `tests/unit/test_diagnostic_save_disable.c` and its Makefile suite block,
  and regenerated `tests/unit/targets.mk`.
- Documented the plan in `docs/plans/2961-diagnostic-save-isolation.md` and
  linked it in `docs/README.md`.

## Verification

- [x] Build passes (`make -C tests/unit test_diagnostic_save_disable test_save_load test_stats`)
- [x] Tests pass (`./tests/unit/test_diagnostic_save_disable`; related save/stats suites)
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300` — OK (8 suites)
- [x] Unit suite loop: 120/121 green; only pre-existing `test_subpage_chrome`
      fails (recorded in CHG-2957). `test_diagnostic_save_disable` passes.
- [x] `make test`: `check-phase` hits 4 pre-existing environment/tree failures
      (`check-clean-tree-build`, `check-golden-fixtures` + selftest on an unlisted
      `src/booster_row.h`, and `check-pre-push-hook`'s `guard_rules` import); none
      touches this change.
- [ ] Visual verification — not a UI change

## Context sync

- [x] No — save write behaviour for player builds is unchanged; the diagnostic
  guard is internal. Plan linked in the documentation map.

## Notes

The user's already-corrupted `collection.dat` is player data outside the repo; to
recover, restore a pre-corruption `collection.dat` backup or delete that file to
start a fresh collection. The same guard also covers capture builds
(`RENDER_TEST` etc.), which exited through the same save-on-exit checkpoint.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
