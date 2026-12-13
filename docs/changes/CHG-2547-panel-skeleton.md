---
type: doc
status: done
area: project
tags: [panel, region, ui]
---

# CHG-2547-panel-skeleton

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-21 |
| Last updated | 2026-10-21 |
| Owner | build agent |

## Context

The in-run panel system (ticket 2546) is being built region by region against
`docs/design/specs/panel.md`. Before any contents can be positioned there has to
be a panel to position them in: a numbered frame (32) with a three-sided border,
a contents container (47) inside it, and one rect table every later slice reads
instead of assigning its own geometry. Without the table, each of 2548–2555
would hardcode `112,82 300×190`, and a change to the owned row or the deck column
would silently overlap the panel rather than resize it.

## Approach

- `src/ui/panel.c` owns the rect table and the derivation. The rect is computed
  once from the documented neighbours — sidebar 4,0 100×272 → content x 104,
  owned row 108,4 368×70, deck column x 420, region gutter 8 — giving
  `112,82 300×190` with no gutter below. `_Static_assert`s pin the result so a
  neighbour edit that changes the panel fails the build rather than the screen.
- Regions are `UI_OBJECT` nodes (ids 32 and 47) with paint hooks, not direct
  draws: 32 paints the frame fill and top/left/right border bands (2 px, no
  bottom rule), 47 paints nothing today because it is exactly as tall as its
  contents (height 0). The nodes declare no minimum size because both hosts lay
  out in flow; `ui_panel_place()` stamps the registry rect after `ui_layout`,
  the same "absolute region in a flow tree" split the sidebar uses.
- Visibility is one rule in `ui_panel_visible()`: shop and cash-out build the
  panel, blind select and in game build nothing. The hosts pass the existing
  `SidebarPhase` (derived by `ui_sidebar_phase()`) rather than re-testing the
  stage, so the two agree by construction.
- Hooks: `ui_build_shop()` builds the panel before the sidebar/content so the
  shop overlay (58) stays on top; `ui_build_cashout()` builds it before
  `ui_sort_layer_walk()`, whose layer sort puts layer 0 behind the backdrop
  (10) and the modal content. Both call `ui_panel_place()` after layout.
- `src/ui/sidebar.c` was not touched. Note its current 118 px width overlaps
  32's left edge by 10 px; the panel is built first, so the existing sidebar art
  stays on top until the sidebar rebuild (#2528, in another worktree) narrows it
  to the documented 100 px.

## Tasks

- [x] Add the rect table with 32 derived from its neighbours (`src/ui/panel.c`)
- [x] Add region ids to `src/ui/ui_ids.h` and the quantised colours to `src/colors.h`
- [x] Draw 32 (three sides, no bottom) and 47 in shop and cash-out
- [x] Gate both regions on `SidebarPhase` (invisible in blind select and in game)
- [x] Host test: built tree rects equal the registry rows, painted rects match, overflow is rejected

## Verification

- [x] Build passes (`make`, and the gate's own `make clean && make`) — EBOOT built and deployed for `worktree-2547`
- [x] Tests pass (`make test`) — exit 0, `test_panel` included
- [ ] Visual verification (if UI change) — **pixel comparison ran but the goldens were NOT re-recorded**.
      The gate found a runtime (`~/.config/ppsspp/PSP/GAME/PSPalatro`) and compared frames:
      - `shop`, `cashout`, `booster`, `booster_hand` mismatch — expected, because all four draw
        region 32 now (the booster screens are shop substages).
      - `pause`, `deck_info` mismatch — **not moved by this branch**: 32 is invisible in game, and
        both screens render on `GAME_STAGE_INGAME`. This is pre-existing drift on a stale anchor.
      Re-recording was not attempted: `make golden-update` refused with `BUSY` (a sibling worktree
      was mid-capture of `booster`/`booster_hand`), and those goldens will move again across
      2548–2555 (the panel's contents and overlays), so recording now would bake a frame the stack
      immediately replaces. `make pre-merge-check` therefore exits **2**, not 0 — reported, not
      passed silently.
      A second `make pre-merge-check` after the commit also exited **2**, this time with
      `COULD NOT AUDIT` — a sibling worktree was running a 25-screen sweep, so the capture harness
      refused with `BUSY` rather than collide. Every other row in that verdict passed, including a
      clean `make clean && make` and `make test`.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- `panel_region(47)` carries height 0 on purpose. Panel 47 is "as tall as its
  contents"; the skeleton has none, so a zero-height row is the honest record,
  not a missing one. Later slices grow it by adding rows.
- The overflow check is `panel_region_contains()` and the suite drives it over
  every recorded panel draw; a case injects a rect one pixel outside 32 and
  asserts it is rejected, so "no element escapes" is a check that can fail.
- Deliberately not built: table/dock (53/54), blind panels (55–57), shop overlay
  (58), cash-out overlay (59) — tickets 2548–2555.

## See Also

- [[docs/design/specs/panel|Panel build contract]] · [[docs/design/specs/sidebar|Sidebar]] §7
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
