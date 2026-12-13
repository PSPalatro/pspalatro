---
type: change
status: archived
area: gameplay
tags: [chg, highscores,load]
created: |
---

# CHG-1057-highscores-load

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054, `docs/audit/V16-RESEARCH-2026-08-15.md`):
high scores are **write-only**. `game_save_high_scores()` writes
`highscores.dat` every session, but the loader `game_load_high_scores` was
deleted as dead code by the #829 sweep (commit `6a35b60`), so nothing ever
reads the file back. `g_high_scores` is a bss global zeroed at boot — best
hand/round/ante/total, most money, win streak, total wins and per-deck bests
reset to 0 on every boot; the High Scores screen only ever shows the current
session.

## Approach

1. **Restore `game_load_high_scores()`** in `src/save_highscores.c` (the
   deleted function from `src/save.c` git history), hardened with the same
   envelope checks the other blob loaders use:
   - zero the struct first;
   - `save_read_with_cksum()` over magic + version + payload;
   - reject foreign magic or version != `HIGHSCORES_VERSION` → zeros;
   - missing/corrupt/mismatched files degrade to zeros and return `true`
     (no error), mirroring `game_load_collection`.
   - Backward-compatible with pre-checksum files (accepted by
     `save_read_with_cksum` with no verification byte).
2. **Boot hook**: `game_init_logic()` (`src/game_state.c`) calls
   `game_load_high_scores()` alongside `game_load_collection()`.
3. `game_update_high_scores()` unchanged — max semantics continue from the
   loaded values.

## Verification

- **Unit tests** (`tests/unit/test_save_load.c`, new #1057 section):
  write → re-init (zeroed struct) → load → every field survives; max
  semantics preserved by `game_update_high_scores` on top of loaded values;
  missing / corrupt / version-mismatched `highscores.dat` degrade to zeros
  without error.
- **Weak stub** added in `tests/unit/test_stubs.c` so `game_state.c`-based
  test targets that don't link `save_highscores.c` still resolve the new
  boot-path call (same pattern as `profile_load`).
- **Gates**: `make test` ✅ (all 50+ host suites, 0 FAIL) · PSP cross-build
  not runnable on this host (no PSPSDK); unity build unchanged in structure
  (`main.c` already includes `save_highscores.c` before `game_state.c`).

## Files

- `src/save_highscores.c` — restored `game_load_high_scores()` + header
  comment (no longer write-only)
- `src/save.h` — declaration
- `src/game_state.c` — boot-time call in `game_init_logic()`
- `tests/unit/test_save_load.c` — round-trip + degrade tests
- `tests/unit/test_stubs.c` — weak `game_load_high_scores` stub

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
