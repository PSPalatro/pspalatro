---
type: doc
status: done
area: project
tags: [panel, region, ui, table, dock]
---

# CHG-2548-table-dock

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
`docs/design/specs/panel.md`. #2547 landed the frame (32) and its contents
container (47) for shop and cash-out. In game the panel is different: 32/47 are
invisible and the panel's contents are two zones — the **table (53)** and the
**dock (54)** — specified in `ingame.md` §8.

The dock is the reason this ticket exists. It holds the action bar while the
player is choosing and the remaining hand while a played hand scores, and it
must never hold both at once (`panel.md` §2, §6.3). Before this change there was
no region table row for either zone and no state that could enforce the rule, so
every later slice (overflow #2549, the drop #2554) would have had to invent its
own geometry and its own idea of what the dock contains.

## Approach

- **Two rows in the existing table.** 53 is `112,82 300×116` and 54 is
  `112,202 300×70`, both derived from the panel: the table starts at 32's top
  edge, the dock starts one 4 px container gutter after the table's 116, and
  the dock's 70 reaches the screen's bottom edge. `_Static_assert`s pin every
  result and assert the two zones tile the panel's 190 px exactly. There is no
  second table.
- **Occupancy is one state, not two flags.** `TableDockState` has two values —
  `TABLE_DOCK_CHOOSING` (hand in 53, action bar in 54) and `TABLE_DOCK_SCORING`
  (played cards in 53, remaining hand in 54) — and the builder reads that one
  value to choose *both* occupants. Passing inconsistent counts cannot put two
  occupants in the dock. `ui_panel_table_dock_contents()` derives the state from
  `hand_score_display.active`, the same flag the screen router uses, and reads
  the counts from `g_game_state` in that one place.
- **Zones are `UI_ZSTACK`, not `UI_OBJECT`.** `ui_draw()` treats `UI_OBJECT` as
  a leaf, so an occupant child under one would never paint. The stack also
  scissor-clips each zone to its own rect, which is the overflow rule enforced a
  second time at draw. `ui_panel_place()` stamps the zone rect and its one
  occupant after layout, like the rest of the absolute regions.
- **Painting is the occupancy made visible.** 53 paints the play-area colour
  (`COLOR_PANEL_TABLE`) and a centred row of 46×61 card rects; 54 paints the
  band colour (`COLOR_PANEL_CONTENTS`) and either four 64 px buttons —
  Play, Rank, Suit, Discard; `4×64 + 3×8 = 280` of 300 — or the remaining hand's
  cards. Rank and Suit are separate targets, not the shipped `Rank│Suit` toggle.
- **`panel_region_occupant_count()` is the check.** It counts a region's
  occupant children that would actually paint (visible, non-empty, with a draw
  hook). The suite asserts exactly one in each zone in both states, and injects
  a second occupant into a dock to prove the counter sees two — otherwise the
  assertion could never fail.
- **`ui_panel_build()` now dispatches by phase.** Shop/cash-out build 32/47 as
  before; in game it builds 53/54 from the derived state; blind select and
  phases with no panel build nothing.

## Tasks

- [x] Add rows 53 (`112,82 300×116`) and 54 (`112,202 300×70`) to the rect table, derived from 32
- [x] Add `TableDockState`, `TableDockContents` and the one derivation from game state
- [x] Build exactly one occupant per zone, chosen by the state
- [x] Paint the table's hand/played row, the dock's action bar (4×64+3×8=280) and the remaining hand
- [x] Add `panel_region_occupant_count()` and a test that injects two occupants to prove it bites
- [x] Extend `ui_panel_build()` so in-game builds 53/54 and shop/cash-out keep 32/47
- [x] Host test: choosing and scoring frames, painted rects, overflow inside 53/54, state derivation

## Verification

- [x] Build passes (`make clean && make`) — PASS in the gate; standalone `make` exited 0
- [x] Tests pass (`make test`) — exit 0, 77 suites PASS / 0 FAIL, `test_panel` included
- [x] Visual verification (if UI change) — **pixels matched; the goldens were NOT re-recorded**.
      `make pre-merge-check` exited **0** on `9e5b94e2`: all five in-scope screens matched
      (`shop`, `menu`, `ingame`, `blinds`, `cashout`; 0 failing, 0 could-not-run), and the
      gate's only finding was **stale golden anchors** for `blinds` and `ingame` — pre-existing
      (their anchors are 87 and 141 commits behind `github/main`), not moved by this branch.
      No draw path this branch changes is reached by a screen, so no golden should move.
      Re-recording was deliberately not run (a sibling worktree owned the capture harness);
      the gate reports the stale anchors as a finding rather than passing them silently.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

- **Not wired into the in-game host.** `ui_build_run_ui()` still draws the
  legacy hand and bottom rail directly. Wiring 54 now would put the remaining
  hand in the dock *and* leave the legacy draw's remaining hand in the table,
  because the movement between them is the drop owned by #2554. The module and
  its phase entry point are ready for that slice; #2549 owns the sixth card.
- **Counts are clamped to five.** Five fit (`5×46 + 4×8 = 262`) and the sixth
  is the overflow slice (#2549), so the panel lays out the first five rather
  than silently overflowing 53/54.
- **Goldens were not re-recorded** (hard constraint: a sibling worktree owned the
  capture harness). The gate's pixel comparison confirms none moved: all five
  in-scope screens matched. Its only finding is the pre-existing stale anchor on
  `blinds` and `ingame`, reported rather than hidden.

## See Also

- [[docs/design/specs/panel|Panel build contract]] §2/§6 · [[docs/design/specs/ingame|In-game]] §8
- [[docs/changes/CHG-2547-panel-skeleton|CHG-2547 — the panel skeleton]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
