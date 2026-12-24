---
type: doc
status: done
area: project
tags: [saves, diagnostics, unlock]
---

# Plan: #2961 — diagnostic builds must not persist synthetic saves

**Current** — implemented for #2961; once landed it is the record of the decision.
**Issue:** [#2961](https://github.com/scotthawes/PSP-latro/issues/2961)

## Fault

Decks with discovery unlock thresholds (Blue 20, Yellow 50, Green 75, Black 100)
unlocked with no play and the collection showed every entry discovered. The
affected `collection.dat` was 203 bytes of `0xFF` plus a `0xFF` edition byte —
byte-for-byte the synthetic state `src/mem_measure.c` writes:

```c
memset(g_game_state.discoveries.discovered_jokers, 0xFF, JOKER_TYPE_COUNT);
...
g_game_state.discovered_editions = 0xFF;
```

`mem_measure_run()` is the worst-case memory walk (`MEM_MEASURE=1`). It returns
to `main()`, whose exit path calls `game_save_checkpoint()` →
`game_save_settings()` → `game_save_collection()`, writing the fabricated
collection into the real `SAVE_PATH/collection.dat` for the same `DISC_ID`.
`game_discovery_total()` then counts ~208 discoveries, so
`DECK_UNLOCK_DISCOVER_AMOUNT` decks pass their thresholds. The affected
`profile1.dat` still had `wins = 0`, `max_stake[] = -1` for all 15 decks — stakes
were still locked; the corruption was the shared collection file.

## Fix

- Define `SAVE_WRITES_DISABLED` in `src/save.h` for non-player diagnostic/capture
  builds (`MEM_MEASURE`, `RENDER_TEST`, `INGAME_DUMP`, `CARD_VISUAL_TEST`,
  `BG_TUNE_SWEEP`).
- Make every mutating save entry point a successful no-op under that macro:
  `save_blob()` (profile, collection, run, highscores), `game_save_settings()`,
  `game_delete_save()`, `game_save_challenges()`, `save_commit_atomic()`,
  `save_recover_backup()`, `save_restore_backup()`, and the stale-backup removal
  after a verified run load.
  Reads are unchanged, so diagnostic builds behave as before without touching the
  player's save directory.
- Add `test_diagnostic_save_disable`, built with `-DMEM_MEASURE`, which sets the
  all-0xFF collection state and asserts every save entry point leaves disk untouched
  while still reporting success, an existing `save.dat` survives, and backup
  recovery cannot mutate a `.bak`.

## Verification approach

- `test_diagnostic_save_disable` (guard active) and `test_save_load` / `test_stats`
  (normal writes still work).
- `make edit-gate`; `make test`.
- Optional manual check: boot a `MEM_MEASURE` build and confirm no new
  `collection.dat` appears under its save directory.

## Record

- Change record: `docs/changes/CHG-2961-diagnostic-save-isolation.md`.
