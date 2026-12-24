---
type: doc
status: done
area: project
tags: [panel, cashout, overlay]
---

# CHG-2552-cashout-overlay

Issue: https://github.com/scotthawes/PSP-latro/issues/2552

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Cash-out was the remaining panel-system child: it still drew a full-screen
backdrop and a 320×230 modal over 24 frames from the legacy `cash_out_panel_y`
field, with a "Press X to continue" line. The panel contract puts it inside
region 32's rect `112,82 300×190`, no backdrop, with the sidebar, owned row
and deck visible around it, five breakdown lines plus total fitting the 190 px
height, a Continue button, and the shop's 20-frame slide-up entry.

## Approach

- `src/ui/ui_ids.h`, `src/ui/panel.c`: added region **59**
  (`UI_ID_PANEL_CASHOUT_OVERLAY`) at the panel rect; built for
  `SIDEBAR_PHASE_CASHOUT` and laid out inside the panel by `ui_panel_place()`.
- `src/ui/ui_cashout.c`: root builds `ui_panel_build(CASHOUT)` +
  `ui_build_sidebar(CASHOUT)`; a transparent `ScreenDef` panel is parented into
  59, paints an inset dark surface (leaving frame 32's red ring visible), uses
  `FONT_ROLE_TINY` for the five breakdown rows and sub-rows, `FONT_ROLE_LARGE`
  for the total, and a focusable `UI_BUTTON` "Continue" (userdata 900). No
  backdrop definition remains.
- `src/ui/panel.h`, `src/ui/panel.c`: one shared
  `panel_overlay_entry_offset(frame, height)` (20 frames, ease-out); shop's
  wrapper delegates to it and cash-out arms `PANEL_LOCK_ENTRY` / ticks its
  entry frame in draw. Reduced motion parks settled.
- `src/events_actions.c`: `CASHOUT_WAIT_RISE` is 20 frames; the legacy field is
  no longer driven by the coroutine.
- Tests: `test_cashout_components.c` rewritten to assert region 59/rect,
  sidebar/owned row/deck visibility, all five breakdown rows + per-joker rows +
  total + Continue button inside 190 px (non-overlapping), no overlay
  `"Press X"` label, shared curve/lock and sidebar composition; `test_panel.c`
  expects 59 as a row.

## Verification

- [x] `make -C tests/unit test_cashout_components test_panel test_shop_screen`
- [x] `test_events_cashout`, `test_events_actions`, `test_ui_screen_router`, `test_sidebar`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Goldens

The `cashout` frame moves by construction (#2552). No runtime is available in
this worktree, so #2555's golden acceptance pass owns the re-record and a
goldens-only commit.

## Context sync

- [x] Yes — updated:
  - [x] `docs/design/specs/cashout.md` (geometry, elements, Continue button, transition, state)
  - [x] `docs/plans/2552-cashout-overlay.md`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
