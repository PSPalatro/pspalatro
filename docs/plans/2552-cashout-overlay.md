---
type: doc
status: done
area: project
tags: [panel, cashout, overlay]
---

# Plan: #2552 — Cash-out overlay, sharing the shop's transition

**Current** — implemented for #2552; once landed it is the record of the decision.
**Issue:** [#2552](https://github.com/scotthawes/PSP-latro/issues/2552)
**Parent:** [#2546](https://github.com/scotthawes/PSP-latro/issues/2546)

## Problem

Cash-out still drew its own full-screen dim and a 320×230 modal sliding on the
legacy `cash_out_panel_y` field over 24 frames. The panel contract
(`cashout.md` §8, `panel.md` §1/§5) puts it _over_ region 32, in the panel's
rect `112,82 300×190`, with the sidebar, owned row and deck visible around it,
a Continue button instead of the "Press X" line, and the shop's 20-frame entry.

## Fix

- Added region **59** (`UI_ID_PANEL_CASHOUT_OVERLAY`) beside 58 in the registry;
  `ui_panel_build(SIDEBAR_PHASE_CASHOUT)` creates it and `ui_panel_place()`
  lays its content inside the panel rect.
- `ui_cashout.c` now builds the permanent regions and sidebar directly, parents
  a `ScreenDef` panel into region 59 with no backdrop, uses `FONT_ROLE_TINY`
  breakdown rows (five rows + total = all fit inside 190 px, even with all
  conditional joker rows visible), and replaces the prompt with a `UI_BUTTON`
  "Continue".
- Moved the entry curve to one owner: `panel_overlay_entry_offset()` in
  `panel.c`/`panel.h` (20 frames, ease-out); the shop's wrapper calls it and
  cash-out uses it with the entry lock armed on build.
- `events_actions.c`'s `CASHOUT_WAIT_RISE` is now 20 frames; the legacy
  `cash_out_panel_y` field is no longer a visual driver.
- Updated `test_cashout_components.c` (overlay rect, row fit, Continue button,
  shared curve/lock, sidebar composition), `test_panel.c` (59 is a row) and
  the cashout spec.

## Verification

- `make -C tests/unit test_cashout_components test_panel test_shop_screen`
- `test_events_cashout`, `test_events_actions`, `test_ui_screen_router`,
  `test_sidebar` — pass
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## Goldens

Cash-out's frame moves by construction; no runtime is available here to
re-record it. #2555 owns the acceptance/golden pass (`cashout` is named in the
change record).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
