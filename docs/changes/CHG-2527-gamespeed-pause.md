---
type: doc
status: done
area: ui
tags: [settings, pause, speed, tests]
---

# CHG-2527-gamespeed-pause

Issue: https://github.com/scotthawes/PSP-Latro/issues/2527

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

#2762 made Pause → Settings reachable and forwarded the pad to the nested
Settings screen, and #2475's sequence clock reads `g_settings.speed`. The
pause-overlay path had no host test proving LEFT/RIGHT on the focused Game
Speed row actually cycles the setting mid-run.

## Approach

- `tests/unit/test_input_matrix.c` now supplies a strong
  `ui_settings_speed_cycle` (replacing test_stubs' weak no-op) and adds
  `test_pause_settings_game_speed_cycle`: with `g_pause_show_settings = true`
  and a focused `UI_REF_FLOAT` node on `g_settings.speed`, RIGHT cycles
  1×→2× and LEFT turns 2×→1× through
  `game_input_update_pause_overlay()` → `game_input_update_settings()`.
- Existing `test_card_clock` stays the clock-side assertion that 1×/4× change
  the sequence and motion frame counts (not just the settings field).

## Tasks

- [x] Added pause→Settings Game Speed forwarding test.
- [x] Added plan `docs/plans/2527-gamespeed-pause.md` and docs/README row.

## Verification

- [x] `make -C tests/unit test_input_matrix && ./tests/unit/test_input_matrix`
- [x] `make -C tests/unit test_card_clock && ./tests/unit/test_card_clock`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — test pin for existing #2762/#2475 behavior.

## Notes

No production code change: the feature fix is already on `main`; this pins
the pause-overlay input seam so a drawn-but-dead settings screen cannot return.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
