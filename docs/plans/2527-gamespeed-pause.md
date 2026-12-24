---
type: doc
status: done
area: ui
tags: [settings, pause, speed, tests]
---

# Plan: #2527 — GAMESPEED reachable from pause settings

**Current** — implemented for #2527; once landed it is the record of the decision.
**Issue:** [#2527](https://github.com/scotthawes/PSP-Latro/issues/2527)

## Problem

#2762 made the pause overlay forward the pad to the nested Settings screen and
made `GAMESPEED` changeable mid-run; #2475's sequence clock reads
`g_settings.speed`. The pause→Settings→Game Speed seam had no host regression
test, so the feature could regress to a drawn-but-dead screen.

## Fix

Add `test_pause_settings_game_speed_cycle` to `test_input_matrix.c`:
- set a focused `UI_REF_FLOAT` game-speed node on `g_settings.speed`;
- enter the pause overlay's nested Settings view;
- press RIGHT, assert the real `ui_settings_speed_cycle` path advances 1×→2×,
  then LEFT returns 2×→1×;
- keep the existing `test_card_clock` factor/sequence assertions (clock picks
  up the setting rather than only the field changing).

## Verification

- `make -C tests/unit test_input_matrix` + run binary
- `make -C tests/unit test_card_clock` + run binary
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
