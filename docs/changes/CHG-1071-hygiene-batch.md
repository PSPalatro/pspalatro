---
type: change
status: archived
area: project
tags: [chg, hygiene,batch]
created: |
---

# CHG-1071-hygiene-batch

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) — hygiene batch #2 (GH #1071): six small,
low-risk hardening items with file:line evidence, each self-contained.

1. **Cosmetic-RNG residue** — `src/entity_event.c` juice sign roll drew from
   the gameplay RNG stream for a purely visual ±rotation choice (the #853
   cosmetic split missed this one).
2. **Endless blind-score overflow** — `src/game.c` `floor(a·pow(1.6+pow(k·n,
   1+0.2·n), n))` saturates to +inf at absurd antes → `fmod(inf, ·)` = NaN →
   blind never beats → soft-lock.
3. **Crafted-profile validation** — `src/save_profile.c` loaded profile blobs
   with no `name` re-termination (non-NUL name → OOB string read at
   `ui/ui_builders.c:1382`) and no clamping of `max_stake[]` /
   `joker_sticker[]` / `joker_count[]` (`max_stake=255` suppresses stake
   progression and overflows the stats progress bar).
4. **Unchecked `.fnt` fread** — `src/graphics.c` ignored the `fread` return; a
   short read parsed uninitialized bytes as glyph metrics.
5. **Debug warp/screenshot in release** — `src/game_loop.c` L+R+d-pad stage
   teleport + SELECT+SQUARE TGA screenshot compiled into release ("debug-only,
   remove for release").
6. **`EVENT_SHAKE` / `EVENT_POP` ÷0** — `src/entity_event.c` divided
   `current_time/duration` without the zero guard every other event func has →
   latent NaN on a 0-duration event.

## Approach

1. `game_util_rand(0,1)` → `game_util_cosmetic_rand(0,1)` in
   `event_add_juice` (sign choice is juice visual).
2. In `game_get_ante_score_for_scaling`, `!isfinite(amount)` → cap at
   `DBL_MAX/16` (huge but finite; blind stays beatable). `#include <float.h>`.
3. In `profile_load`, force `name[PROFILE_NAME_MAX-1] = '\0'` and clamp
   `max_stake[d]` to `[-1, STAKE_COUNT-1]` (invalid → -1 sentinel),
   `joker_sticker[t]` to `[0, STAKE_COUNT]` (invalid → 0), `joker_count[t]` to
   a 10,000 won-round-hold cap (no legitimate career reaches it; caps crafted
   garbage). Same treatment `save_run.c:340` gives tags.
4. `fread(fnt_data, 1, fsz, fp) != fsz` → free + fall through to the existing
   `-1` error path.
5. Wrap the warp/screenshot block in `#ifdef DEBUG` (the file already guards
   `debug_log_flush` the same way); release builds compile it out.
6. Zero-guard both ratios: `event->duration == 0 ? 1.0f : current/duration`
   (matches the existing guards at `:545,674-676,744,771,925,1017,1109`).

## Verification

- New host tests (all in the existing unit suite):
  - `test_rng_determinism` §4 — `event_add_juice` leaves `g_game_rng.state`
    bit-identical and advances `g_cosmetic_rng` (item 1).
  - `test_endless` — `game_get_ante_score_for_scaling` at antes 600..3000 and
    10000 returns finite positive amounts; `game_get_current_blind_score` at
    ante 1000 finite (item 2).
  - `test_save_load` — crafted v6 profile (non-NUL name, `max_stake=255/-5`,
    `joker_sticker=255`, `joker_count=65535`) loads sanitized; legit values
    survive (item 3).
  - Item 6 covered structurally: 0-duration shake/pop ratios now guard like
    the tested pop_up_card/interpolate paths.
- Item 5 verified by compiling `game_loop.c` with release flags (DEBUG=0): 0
  references to `debug_log_screenshot`/`debug_log_init_step`/
  `debug_log_event`/`debug_log_render_snapshot`; the DEBUG=1 build keeps all 4.
- Gates: `make dev` ✅ · `make -j8` (release EBOOT) ✅ · `make test`
  (76 suites, 365 PASS, 0 FAIL) ✅ · `make pre-merge-check`
  (PSP_LATRO_SKIP_CPPCHECK=1) ✅.

## Files

- `src/entity_event.c` — cosmetic sign roll (item 1); SHAKE/POP zero guards
  (item 6).
- `src/game.c` — endless overflow cap (item 2).
- `src/save_profile.c` — load-time profile sanitization (item 3).
- `src/graphics.c` — `.fnt` short-read check (item 4).
- `src/game_loop.c` — `#ifdef DEBUG` around warp/screenshot (item 5).
- `tests/unit/test_rng_determinism.c`, `tests/unit/test_endless.c`,
  `tests/unit/test_save_load.c`, `tests/unit/test_stubs.c`,
  `tests/unit/Makefile` — new tests + cosmetic-rand stub + RNG link set.

## Context sync

- [x] No — internal hardening, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
