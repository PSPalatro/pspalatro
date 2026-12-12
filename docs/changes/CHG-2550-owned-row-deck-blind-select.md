---
type: doc
status: done
area: project
tags: [chg, panel, owned-row, deck, blind-select]
---

# CHG-2550-owned-row-deck-blind-select

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | plan agent |

## Context

This branch closes two children of the panel build (#2546) that are one change in
practice: **#2550** (the owned row and the deck — regions 60, 61, 65, 66) and **#2553**
(blind select — three panels, 1:1:1, inside 47). They share the `blinds` golden,
because the owned row and the deck are visible in every run phase, so splitting them across
branches would put two writers on one baseline.

Measured before the change: the joker row drew at `116,10 240×48`, the consumables at
`394,10 64×48` and the deck at `407,195 34×48` — none of them inside the owned row
(`108,4 368×70`) or the deck column (`420,82 56×190`). The blind cards drew at 105×225 from
x=126/239/352, so the third ended at 457, outside the panel's 300 px, and the row sat above
the panel's top edge.

## Approach

**The panel owns the rects; the screens own what is inside them** (#2562's rule, applied to
the regions that were still on pre-panel constants).

- `panel_rects.h` derives the owned row's two trays from 60's rect (5 : 2 on the 4 px
  container gutter) and the deck column from the screen's height; `panel.c` adds rows 60, 61,
  65 and 66 to the one numbered table.
- `draw_gameplay.c` and `game_items.c` read those rects; the `DRAW_JOKERS_*`,
  `DRAW_CONSUMABLES_*` and `DRAW_DECK_*` constants go, so a second placement cannot survive
  the change.
- The blind-select row becomes 47's occupant: three equal panels (97.33 × 190) on a 4 px
  gutter, the baked art drawn to each node's rect. The slot coordinates authored for 105×225
  are scaled once (`card_slot_scaled`), and text follows the vertical factor.
- Each panel draws a rim in its blind's tint; a passed blind (`i < run.blind`) is greyed and
  is not a focus stop. LEFT/RIGHT cycles the row again, over the panels that are still
  playable, while CROSS keeps selecting `run.blind` (the PSP-208 guard stays).
- Deck info's backdrop becomes the full screen so it covers the sidebar; its 320×200 content
  keeps its layout, so the deck grid does not reflow.

The judgement calls (non-uniform art scale, cycling vs PSP-208, the card back's size) are
recorded in `docs/plans/2550-2553-owned-row-deck-blind-select.md`.

## Tasks

- [x] Regions 60/61/65/66 exist in the rect table, derived and asserted
- [x] The owned row and deck draw and position from the regions; the pre-panel constants are gone
- [x] 47 holds 55/56/57 at 1:1:1 with 4 px gaps, asserted from the screen
- [x] The baked card scales into its panel; each rim takes its blind's tint
- [x] Passed blinds are greyed, unfocusable, and the next blind is pre-selected
- [x] Deck info covers the screen, including the sidebar
- [x] Goldens re-recorded in goldens-only commits: blinds, ingame, shop, cashout, pause, won_end, lost_end, deck_info, booster, booster_hand (each verified at 0 px against its own anchor; booster and booster_hand were found by the landing gate, not by the first sweep)

## Verification

- [x] `make edit-gate` after each slice (edit gate builds and its touched suites pass; the 60 s budget stops the selection — the affected suites were run directly)
- [x] `make landing-gate` on the final tree
- [x] `make -C tests/unit run` — all suites passed
- [x] Visual verification: the `blinds`, `shop` and `deck_info` captures reviewed; the blind row, the shop tray and the full-screen deck info are as designed

## Context sync

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

**The trays paint themselves.** The run UI's two zone boxes became `UI_ZONE`s
(65/66) with one paint hook, because a `UI_OBJECT` is a leaf to `ui_draw()` and
the counter labels are their children (#2551's lesson). The shop's
`game_draw_top_jokers()` / `game_draw_consumables()` no longer paint the zone
background — the region does, once, in every phase.

**The boss reroll moved into the row.** The reroll rail sat below the cards in
the content column, which the panel's 190 px no longer leaves room for. It is
pinned to the boss panel's foot as a small pill, keeping id 3010 and its update
path; only its home moved. It is visible only with Director's Cut on a boss.

**Region 60 is a container, because its trays paint.** The first build made 60 a
`UI_OBJECT`, and `ui_draw()` treats an object as a leaf: the zones under it were never
walked and the tray was invisible in every phase. The unit tests asserted the trays'
rects, not that anything painted them, so the recorded capture is what caught it — the
same lesson as #2548, one layer down.

**The chip stayed round.** The card's art and slots scale non-uniformly
(0.927 × 0.844), which would make the circular chip an oval; the chip keeps its
34×34 square and is centred in the scaled slot instead.

`docs/design/specs/blind-select.md` still describes the 105×225 card and the old
`122,0 358×272` content area; §1 is stale against the panel build and the ticket's geometry
is the authority here. It is left for the design owner to rewrite rather than edited by this
branch, because §1 is prose the design owns, not a code fact.

## See Also

- [[docs/plans/2550-2553-owned-row-deck-blind-select|Plan]]
- [[docs/design/specs/panel|Panel build contract]]
- [[docs/README|Documentation Map]]
