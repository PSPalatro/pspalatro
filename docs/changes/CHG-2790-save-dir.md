---
type: doc
status: done
area: project
tags: [save, persistence]
---

# CHG-2790-save-dir

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

Every save path is built as `ms0:/PSP/SAVEDATA/<DISC_ID>/...` (`SAVE_PATH` in
`src/save.h`), but no code creates that directory. The PSP does not create a
homebrew game's save folder for it, and `save_blob()` / `game_save_settings()`
open their `.tmp` files directly.

Evidence from the current card (`DISC_ID PSPA66366`): `PSP/SAVEDATA` has other
games but no `PSPA66366`, so no `settings.ini`, `profileN.dat`,
`collection.dat`, `highscores.dat` or `save.dat` can be written. The old
PPSSPP `SAVEDATA/PSPALATRO` directory still contains all five files, which
shows the writers work once the directory exists. Continue therefore stays
dimmed on a fresh card because `game_has_save_data()` finds no `save.dat`.

## Approach

- Split `SAVE_DIR` (no trailing slash) from `SAVE_PATH` (`SAVE_DIR "/"`) in
  `save.h`.
- Add `save_ensure_dir()` in `save.c`: create `ms0:/PSP/SAVEDATA` (harmless
  if present) and `SAVE_DIR`; treat an existing directory as success. Log one
  `save_dir` line per state change so the card log proves the outcome.
- Call it at the top of `game_init_load_file_values()` before the settings
  read, and guard `save_blob()` / `game_save_settings()` so a later write
  recreates a missing directory.
- Boot is not failed when the directory cannot be created: the game still
  runs, and the warning is shown on the loading screen and logged.

## Tasks

- [x] `SAVE_DIR` / `SAVE_PATH` split and `save_ensure_dir()` declaration.
- [x] Implement the directory creation and log.
- [x] Guard `save_blob()` and `game_save_settings()`.
- [x] Call before the boot settings read.
- [ ] Card verification: fresh boot creates the directory and the files appear.

## Verification

- [x] `make edit-gate` — build + 8 mapped suites pass (86s of 180s)
- [ ] Card: `PSP/SAVEDATA/<DISC_ID>/` exists after boot, and a settings save
      writes `settings.ini`
- [ ] Card: a run save writes `save.dat` and Continue is available after reboot
- [ ] Existing old `PSPALATRO` saves are untouched
- [ ] PPSSPP smoke: blocked while another session held the emulator; the
      worktree runtime `PSPA64194` has no save directory yet, which is the
      pre-fix state this change is meant to create.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

The host build cannot exercise `sceIoMkdir`: `SAVE_PATH` is empty under
`HOST_TEST` and the function returns true. The card log is the functional
proof, and the acceptance is on-device. The directory is keyed by `DISC_ID`,
so old `PSPALATRO` saves are not migrated or overwritten.

## See Also

- Issue #2790 — this change.
- `src/save.h` — `SAVE_DIR` / `SAVE_PATH`.
- [[docs/changes/INDEX|Change index]]
