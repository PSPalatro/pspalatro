---
type: change
status: archived
area: project
tags: [chg, save,robustness,round2]
created: |
---

# CHG-1066-save-robustness-round2

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (2026-08-15, PSP-26/#1054) save-robustness round 2 —
two asymmetries left after #851/#855:

1. **`.bak` recovery is save.dat-only.** The atomic-commit dance
   (`save_commit_atomic`, `src/save.c`) is shared by `collection.dat`,
   `highscores.dat`, `profileN.dat` and `settings.ini`, but the boot-time
   recovery (`save_recover_backup`) was hard-wired to `save.dat`. A battery
   pull in the rename window (after `dst→bak`, before `tmp→dst`) leaves those
   blobs missing on next boot → silently reset to defaults (discoveries,
   best scores, deck/stake unlocks, settings).
2. **No save-on-suspend, no save-on-exit.** `suspendCallback`
   (`src/callbacks.c`) only deferred while a save was in flight; the exit
   path (`src/main.c`) tore down audio/graphics and exited without calling
   `game_save_run()`. A power press mid-round loses all progress since the
   last round-end checkpoint.

## Approach

**Generalized `.bak` recovery** — `save_recover_backup(path)` /
`save_restore_backup(path)` are parameterized by path (was `save.dat`-only);
every loader now recovers before reading and retries once from the backup
when the dat is corrupt, mirroring the save.dat loader:

- `game_load_collection` — recover + corrupt-restore (version-peek retry).
- `game_load_high_scores` — recover + corrupt/version-mismatch restore.
- `profile_load` — recover + corrupt/out-of-window restore.
- `game_init_load_file_values` (settings.ini) — recover before `ini_open`
  (settings.ini is committed through the same atomic dance).

**Save-on-suspend/exit** (`#1066` checkpoint):

- `game_save_checkpoint()` (new, `src/save.c`, main-thread only) — persists
  `game_save_run()` + `game_save_settings()` when: a run is actually active
  (stage BLINDS/INGAME/SHOP — at the menu/game-over screens the in-memory
  state is fresh/terminal and re-writing save.dat would clobber the
  persisted run), no automated coroutine (scoring etc.) is mid-flight, and
  the #855 save guard is free.
- `suspendCallback` (`src/callbacks.c`) — on `PSP_POWER_CB_POWER_SWITCH`
  with the guard free, arms a pending flag and holds one extra power lock
  (kernel defers the power-off); the main loop drains it via
  `save_pending_suspend_drain()` (called from `game_run_frame`) which runs
  the checkpoint and releases the lock so the deferred suspend fires.
  Skipped while a write is in flight — that write already holds the lock
  and completes atomically (#855 deferral).
- Exit path (`src/main.c`) — `game_save_checkpoint()` after the main loop
  drains, before audio/graphics teardown (main thread, no frame mid-flight;
  skipped when init failed).

**Drive-by build-compat fix** — `hal_power_get_clock()` (`src/hal/hal_power.c`,
PSP-51/#1076) called `scePowerGetMemoryClockFrequencyInt()`, which the
PSPSDK pinned by this tree does not declare or export; GCC 14 makes the
implicit declaration a hard error in the per-file `make dev` build (the
release unity build only passed because it compiles with `-w`). The PSP
memory clock is fixed at 166 MHz on every model, so the readback reports
the constant instead of the missing-symbol call. CPU/bus readbacks are
unchanged.

## Verification

- [x] Host unit tests: `tests/unit/test_save_load.c` — battery-pull window
      per blob (collection/highscores/profile), corrupt-dat restore per
      blob, checkpoint guards (menu no-clobber, mid-run saves, coroutine
      skip, guard-held skip); `tests/unit/test_settings_load.c` —
      settings.ini battery-pull recovery.
- [x] `make -C tests/unit` (host unit build) — exit 0
- [x] `make -C tests/unit run` — "All suites passed"
- [x] `make dev` — OK (`build/dev/pspalatro_dev.elf`)
- [x] `make clean && make -j8` — OK
- [ ] PPSSPP suspend → resume verification — needs an interactive/bench pass
      (the headless smoke cannot drive the power switch; no Balatro.exe
      runtime in this environment); the `V16-BENCH` "Power switch mid-round"
      row is the follow-up.

## Files

- `src/save.c` — parameterized `save_recover_backup`/`save_restore_backup`;
  `game_save_checkpoint()`.
- `src/save.h` — declarations (`save_recover_backup(path)`,
  `save_restore_backup(path)`, `game_save_checkpoint`,
  `save_pending_suspend_drain`).
- `src/save_run.c` — `game_has_save_data` passes the save.dat path.
- `src/save_collection.c` / `src/save_highscores.c` / `src/save_profile.c` —
  recover + corrupt-restore retry.
- `src/game_settings_load.c` — recover settings.ini before parse.
- `src/callbacks.c` — suspend save-request arming + `save_pending_suspend_drain`.
- `src/main.c` — drain in `game_run_frame`; save-on-exit before teardown.
- `src/hal/hal_power.c` — mem-clock readback constant (build compat).
- `tests/unit/test_save_load.c`, `tests/unit/test_settings_load.c`,
  `tests/unit/Makefile` — new coverage; settings suite links `save.c`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
