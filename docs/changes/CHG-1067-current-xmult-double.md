---
type: change
status: archived
area: project
tags: [chg, current,xmult,double]
created: |
---

# CHG-1067-current-xmult-double

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) finding 12 (GH #1067): the sidebar's
accumulated ×mult display (`float current_xmult`) drifts from the
authoritative `double current_base_mult` used for scoring. Two distinct
problems:

1. **Float precision**: the 24-bit mantissa of `float current_xmult`
   diverges from the double scoring path past ~1e7 — in long ×mult chains
   (endless mode, deep ante) the displayed factor is no longer the value
   the scorer actually applies.
2. **Staleness**: `current_xmult` was only ever accumulated at the single
   `ADD_SCORE_MULT_MULT` site (`automated_events.c:267`). Every other mult
   mutation site (Flint halving `events_score.c:166`, Planet hand-mult
   upgrade `:257`, Plasma balance `:1177`, Planet set-base
   `events_actions.c:883,915`, `input_game.c:265`, additive mult
   `automated_events.c:219`) changes `current_base_mult` without the float
   ever seeing it — so the sidebar ×mult goes stale after Flint/Plasma/
   Planet effects.

## Approach

Adopt the issue's sanctioned option B: **widen `current_xmult` to `double`**
(display-only change; scoring tests unchanged).

- `src/game_types.h` — `float current_xmult` → `double current_xmult`.
- `src/automated_events.c` — drop the `(float)` cast at the single
  accumulation site (`current_xmult *= mult_mult`); now double × double.
- `src/ui/sidebar.c` — the one display site reads the double and formats
  with `%.1f` (printf-family takes double; no float down-cast that would
  re-truncate the mantissa at large values).
- Reset sites (`game.c`, `input_game.c`, `events_actions.c`,
  `events_score.c`) updated `1.0f` → `1.0` for type consistency.
- `docs/design/specs/scoring.md` — type row updated.

The float→double widening makes the display track the authoritative double
accumulation exactly (53-bit mantissa, no divergence in long chains). It is
a display-only change: `current_base_mult` and the score computation are
untouched, so existing scoring tests are byte-identical.

## Verification

- `make clean && make` — clean PSP build ✅ (host has PSPSDK at ~/pspdev)
- `make dev`, `make -j8` ✅
- `make test` — all suites passed (361 PASS lines, "All suites passed") ✅
- `PSP_LATRO_SKIP_CPPCHECK=1 make pre-merge-check` — all steps PASS ✅
  (cppcheck skipped per repo convention)
- Display-only change — no visual-verification delta expected (sidebar
  shows the same value; precision only differs past 1e7 where the float
  was wrong)

## Files

- `src/game_types.h` — `current_xmult` type + comment.
- `src/automated_events.c` — accumulation site, dropped float cast.
- `src/ui/sidebar.c` — display site (double, `%.1f`).
- `src/game.c`, `src/input/input_game.c`, `src/events_actions.c`,
  `src/events_score.c` — reset sites `1.0`.
- `docs/design/specs/scoring.md` — spec type row.

## Context sync

- [x] No — internal display-type change, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
