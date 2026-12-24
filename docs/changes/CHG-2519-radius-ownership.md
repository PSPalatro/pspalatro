---
type: doc
status: done
area: ui
tags: [ui, radius, 9slice, tests]
---

# CHG-2519-radius-ownership

Issue: https://github.com/scotthawes/psp-latro/issues/2519

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`node->corner_r` named radii of 1.5, 3, 4, 6 and 8 across builders and defs, but
the live 9-slice branches passed a literal `4` to `graphics_draw_9slice` and
ignored the field. A 6 px modal and a 1.5 px badge therefore both painted at 4.
#2520 asked the 9-slice to consume the node's radius and `graphics_draw_9slice`
to take the radius it is given; #2521 asked for one radius table with a reason
per value and no builder/def setting a raw float.

## Approach

- Add `src/ui/ui_radius.h`: one table of named values with a reason per row
  (square 0, progress 1.5, tiny 2, rail 2.109, chip 3, control 4, band 5,
  modal 6, large 8), a `ui_radius_for()` resolver for unset (`0`) nodes, and a
  host-visible `ui_radius_table[]` for the reasons.
- Point every node builder and ScreenDef corner assignment at the table
  (`ui_run_setup.c`, `ui_settings.c`, `ui_menu.c`, `ui_builders.c`,
  `ui_high_scores.c`, `ui_common.c`, `screen/shop.c`, `screen/stats.c`,
  `screen/ingame.c`, `screen/blinds.c`, `ui/panel.c`, `ui/panel_rects.h`).
- `graphics_draw_9slice()` now takes a `float radius`. Rounded-rect textures
  record their baked corner radius and slice width in `struct Texture`;
  draw_9slice maps the cooked corner tile to the requested destination radius
  (NEAREST at 1:1, LINEAR when scaling) so 6 paints 6 and 1.5 paints 1.5. The
  square panel-border texture carries `corner_r = 0`, so `UI_RADIUS_SQUARE`
  keeps its fixed 2 px slice.
- Route every node draw path in `ui.c` through the node's `corner_r` (plus
  `ui_radius_for`'s table default), and replace the remaining helper/tooltip
  9-slice literals (`ui_common.c`, `ui_settings.c`, `screen/stats.c`,
  `draw_hints.c`, `draw_deck_info.c`, `draw_core.c`) with table rows.
- Add host suite `test_ui_radius`: drives real `ui_draw()` over a 6 px modal,
  a 1.5 px badge, a 3 px button chip, an unset node and a shadowed container,
  records the radius that reaches `graphics_draw_9slice`, and asserts the old
  hard-coded 4 is rejected for a 6 px modal. `test_graphics_procedural` now
  asserts the baked radius/slice metadata.
- Update the component-library standard-button radius row to the table's value.

## Tasks

- [x] One radius table with a named reason per value (#2521).
- [x] Builders and defs read the table; no node sets a raw float (#2521).
- [x] `graphics_draw_9slice` takes and paints the node's radius; no 9-slice
      call passes a literal border radius (#2520).
- [x] Host test asserts painted radius for differing nodes and rejects the
      stale-literal wrong case (#2519/#2520).
- [x] Name visibly moved screens; do not re-record frozen goldens (#2585).

## Verification

- [x] `make -C tests/unit test_ui_radius && ./tests/unit/test_ui_radius`
- [x] `make -C tests/unit test_graphics_procedural && ./tests/unit/test_graphics_procedural`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 600` — build ok,
      49/50 diff-linked host suites pass; `test_overlay_centering` fails with the
      same profile-panel assertion on `origin/main` at `9ef39925` (pre-existing,
      measured before this branch's changes).
- [x] `make -C tests/unit targets` and `python3 scripts/gates/gen_path_map.py`
      regenerated `targets.mk` / `tests/gates/path-map.toml`.
- [x] `GOLDEN_RUNTIME=.../PSPalatro make landing-gate LANDING_GATE_ARGS=--no-pixels`
      — verdict ok: golden skipped (frozen #2585), boot markers ok, CI state ok.

## Context sync

- [x] No architecture or file-ownership change beyond adding the radius-table
      header `src/ui/ui_radius.h`; component-library doc row updated.

## Notes

- **Visibly moved screens** (frozen goldens not re-recorded, per #2585): every
  subpage modal panel now paints radius 6 instead of 4 (options/profile/
  language, pause, run info, high scores, endgame, credits, challenges, stats,
  collection category/list/detail); settings and stats rows/chips/tiles paint
  radius 3 with 2 px-inset border corners; settings' panel inner fill paints
  radius 5; focused buttons' hairline ring follows radius+1; the square
  panel-border 9-slice is unchanged.
- Direct-drawn screen primitives that scale a base silhouette (blind-select
  panels, price tags, stake-chip fallback) multiply a table row by their scale
  factor; hairlines and emboss use their geometric 0.5–1 px widths. This change
  owns node silhouettes and the 9-slice draw path.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
