---
type: change
status: archived
area: project
tags: [chg, settings,parity]
created: |
---

# CHG-1065-settings-parity

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) settings/options parity gap (finding 10,
#1065): the reference Game tab (`UI_definitions.lua:2288-2305`) offers a
GAMESPEED cycle of **{0.5, 1, 2, 4}** and a **"Display Stickers in Run"**
toggle (`run_stake_stickers`). The C port's Game tab cycled speed **1..4**
(no 0.5x) and had no stickers-in-run toggle.

Evidence:

- Reference: GAMESPEED {0.5, 1, 2, 4}, `run_stake_stickers` (reference
  default: on), per `docs/audit/V16-RESEARCH-2026-08-15.md:62`.
- C before: `src/ui/ui_settings.c:351` — `make_carousel(&g_settings.speed,
  1, 4)` (int); `src/game_settings_load.c:100-105` clamped int 1..5;
  `src/save_settings.c:41` wrote `speed = %d`; `src/events_score.c:89`
  derived `g_current_speedup = powf(0.8, speed-1)` — a non-reference
  mapping that never offered slower-than-1x.
- Sticker badges (`joker_draw_stickers`, #822/#999) were drawn unconditionally
  at the ingame/rail/shop sites.

## Approach

- `g_settings.speed` becomes the **SPEEDFACTOR float** (`float`, default
  1.0); the Game-tab carousel cycles the reference factors {0.5, 1, 2, 4}
  (new `g_game_speed_factors[4]` in `game_state.c`, declared in
  `externs.h`). The carousel draws the factor label with the reference
  notation ("0.5") and 4 position dots.
- Event durations scale by the inverse factor: `g_current_speedup =
  1.0f / g_settings.speed` (`events_score.c`) — 4x → 0.25 (faster), 0.5x →
  2.0 (slower), matching the reference SPEEDFACTOR semantics (durations ÷
  GAMESPEED). Existing incremental scoring speedup (`inc_score_count`,
  SPEEDUP_MIN clamp) unchanged.
- `settings.ini` persists `speed = %g` (`save_settings.c`) and loads via
  `atof` (`game_settings_load.c`); sanitize snaps any value to the nearest
  allowed factor, so legacy int saves 1..4 migrate (1→1x, 2→2x, 3→2x, 4→4x)
  and garbage/0 falls back to 1x.
- New `run_stake_stickers` bool (default **true** — reference default) is
  persisted/loaded like the other toggles and gates the in-run sticker
  badges at the three draw sites: `draw_gameplay.c` (gameplay-area jokers),
  `screen/ingame.c` (rail jokers), `screen/shop.c` (shop single + owned
  rows). Collection/stats sticker views are intentionally NOT gated — the
  reference setting only controls stickers *in run*.
- 6 Game-tab rows fit the settings content box: rows compacted 21px → 18px
  (carousel/slider/stepper min_h 18).

## Verification

- `test_settings_load` — speed 0.5 parse, legacy int migration (1/3/4),
  missing-key default, `run_stake_stickers` true/false round-trip.
- `test_settings_components` — factor table/index helpers, 6 Game-tab rows,
  float/bool ref wiring, cycle 1x→2x and wrap 4x→0.5x, 18px-row layout fit.
- Visual: PPSSPP RENDER_TEST capture of the Settings Game tab verified by
  the Vision agent (PSP-59, PASS) — 0.5/1/2/4 carousel with 4 dots, 6 rows
  fitting the panel, stickers toggle rendered as Yes/No.
- PSP build gates (`make -j8`, `make dev`, `pre-merge-check`) not runnable
  on this host (no PSPSDK) — same as sibling PSP-38/41/42/43/44 runs;
  host-side `make -C tests/unit test` green (all suites).

## Files

- `src/types.h` — `speed` int→float, new `run_stake_stickers` bool.
- `src/game_state.c` — defaults + `g_game_speed_factors[]` table.
- `src/externs.h` — `GAME_SPEED_COUNT`, `g_game_speed_factors` decl.
- `src/ui/ui_settings.c` — speed carousel (float ref, factor label, 4 dots),
  "Display Stickers in Run" toggle row, 18px rows.
- `src/events_score.c` — `g_current_speedup = 1/speed`.
- `src/game_settings_load.c`, `src/save_settings.c` — `speed = %g`,
  `run_stake_stickers` round-trip, nearest-factor sanitize.
- `src/draw_gameplay.c`, `src/screen/ingame.c`, `src/screen/shop.c` —
  sticker badges gated by `run_stake_stickers`.
- `tests/unit/test_settings_load.c`, `tests/unit/test_settings_components.c`,
  `tests/unit/test_stubs.c`.

## Context sync

- [x] No — settings internals only; `docs/roadmaps/v1.6.md` row for #1065
  marked on merge.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
