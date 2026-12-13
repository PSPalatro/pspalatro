---
type: doc
status: done
area: project
tags: [chg, shop, booster, ui, overlay]
---

# CHG-2655-pack-overlay

| Field | Value |
|-------|-------|
| Created | 2026-12-03 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Reported from a real play session: buying a booster in the shop opens the pack, and the **shop's
overlay box draws on top of the pack's card options**, covering the cards being chosen.

Cause, in `src/screen/shop.c`: both pack substages call `ui_update_sidebar_data(root)` and then
`ui_draw(root)` to get the sidebar's data nodes painted (#1832). `root` is the whole
`UI_SCREEN_SHOP` tree, which contains `UI_ID_PANEL_SHOP_OVERLAY` and the shop box — so the shop was
painted *after* the pack in the same frame. The z-order comment on the no-hand branch ("paint the
sidebar last so the panel stays readable through the dim") describes the intent; the node being
painted was the tree.

## Approach

Draw the sidebar subtree instead of the screen root:

```c
struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
if (sb)
    ui_draw(sb);
```

`UI_ID_SIDEBAR_SHARED` is the container the sidebar builder creates (`src/ui/sidebar.c:1360`), and the
`SHOP_MAIN` branch of the same switch already uses this pattern — so the fix makes the two pack
substages agree with the branch beside them rather than inventing a third way.

The change was written on 2026-12-03 and never merged. It is re-applied here by cherry-pick onto
`origin/main` at `93e307cc` (58 commits later); it auto-merged cleanly and the two hunks are the same
two calls.

## Tasks

- [x] Replace `ui_draw(root)` with a draw of `UI_ID_SIDEBAR_SHARED` in both pack substages
- [x] Cherry-pick the Dec-3 commit onto current `main` (`93e307cc`); edit gate green
- [x] Emulator before/after: confirm the shop box leaves the pack's frame and nothing else moves
- [x] Re-record `booster` and `booster_hand`; leave `shop`/`runinfo` alone
- [ ] Hardware: owner to open a pack on the device

## Verification

- [x] `make edit-gate` — build ok, 4 suites, verdict `ok`
- [x] `make golden-scope` names shop, runinfo, booster, booster_hand (all declare `shop.c`)
- [x] **Controlled before/after in the emulator** (the committed goldens could not serve as the
      "before": `booster`/`booster_hand` were already stale from the #2694 backdrop change and
      mismatched by 81 % before this fix). Both sides are builds of this worktree, screen 9 and 14:

  | screen | pixels over tolerance | mean abs diff | what changed |
  |---|---|---|---|
  | `booster` | 82,571 (63 %) | 16.6 | panel area: blue shop box → pack screen |
  | `booster_hand` | 82,525 (63 %) | 42.5 | panel mean 72 → 120; the pack's cards are visible |

  The `bbox` is x 108..475, y 4..271 in both — the sandwich panel, not the sidebar (x < 96) and not
  the felt above it. That is the shop box leaving the frame and the pack showing through.
- [x] Goldens re-recorded for `booster` and `booster_hand` only

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **The golden was the wrong "before".** `booster` and `booster_hand` failed their committed goldens by
  81 % with *and* without this fix, because the #2694 backdrop change moved every in-run screen and
  those goldens were never re-recorded (the documented backlog). A golden diff here would have shown
  "the fix changes 81 % of the screen" and told us nothing. The comparison above is two builds of the
  same tree, one without the fix.
- The z-order comment above the no-hand branch still describes painting the *sidebar* last over the dim;
  that intent is preserved. What changed is that the shop *tree* is no longer painted there.
- Not yet seen on hardware: the emulator proves which nodes are painted and in what order, not how the
  PSP renders it. The owner checks by opening a pack.

## See Also

- [[docs/design/specs/booster-open|Booster open]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
