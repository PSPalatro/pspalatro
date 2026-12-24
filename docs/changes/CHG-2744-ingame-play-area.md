---
type: doc
status: done
area: ui
tags: [ingame, layout, rail]
---

# CHG-2744-ingame-play-area

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-19 |
| Owner | Scott |

## Context

The in-game bottom rail was four floating pills in the dock (54), and the hand was centred in
the table (53). Both read as chrome from the pre-panel layout: the rail's buttons were sized by
the tray they used to sit in, and the play area was split at `y198/202` by a seam that clipped
anything crossing it.

The owner's review, then a dialled prototype (`docs/design/wireframes/ingame-layout.html`), settled the
array: the hand low, the rail smaller and at the bottom edge, a shadow that hugs the hand, and a
centre band reserved for scoring. #2744 is that work.

## Approach

**Fold 54 into 53.** While a hand scores, the scored row and the remaining hand are on screen
together. The hand's scoring band is `217..263`, which crosses the old seam — inside 53 it would
be clipped at 238, and a 30 px dock cannot hold a 46 px card. One region now spans the panel
(`112,82 300×190`) and holds four bands under one scissor: header, scored row, hand, rail.

**The array, all derived** (`panel_rects.h`):

| band | rect | choosing | scoring |
|---|---|---|---|
| header | `82..134` | warning at 96/108; preview 120..134 | hand name at 96 |
| scored row | `150..196` | empty | the played cards |
| hand | `184..230` · `217..263` | the hand | the remaining hand |
| rail | `185,248 154×18` | the action bar | hidden |

- Choosing hand = the empty scored band's bottom (180) + the shadow's 4 px pad.
- Scoring hand = screen bottom − rail inset 6 − card 46 − fan rise 2.2 = 217; the same inset the
  rail uses, measured from the fan's lowest edge.
- Scored row = centred between the header's bottom (134) and the scoring hand's shadow top (213).

**What the fold retires:** `ui_panel_build_table_dock`, `table_dock_swap_occupants`,
`is_table_dock_occupant`, `panel_region_occupant_count`, `draw_dock_region`, the dock's two
occupant slots, `PANEL_HAND_Y_DOCKED`, the 18-frame drop into 54 and `PANEL_ACTION_*`. The hand's
travel (184 ↔ 217) replaces the drop: down as the play is committed, back when the pass ends,
both eased by `panel_hand_tick()`/`panel_hand_y()`.

**The rail:** 154 wide (`2×39 + 2×29 + 3×6`), 18 tall, 6 px inset. No tray, no fill, no shadow;
PLAY green and DISCARD red keep their fills, RANK/SUIT are gold with `COLOR_TEXT_ON_GOLD`. It is
hidden for the **whole** scoring pass, because its row and the scoring hand overlap by 15 px.

**The header:** one contextual line — the boss warning while choosing, the hand name while
scoring (they never coexist) — and the hand-type preview on its bottom line. The preview used to
sit in the playzone's flow at `y0..14`, over the jokers row.

## Tasks

- [x] `panel_rects.h`: the play area, the rail row, the two hand bands, the scored row, the header
- [x] `panel.c`: 53's four bands, the per-phase update, the hand's travel; the dock removed
- [x] `ingame.c`: the rail rebuilt at 154×18, gold sorts, the preview into the header, the warning hook
- [x] `game.c` / `events_score.c`: the scored row at 150, the hand's two bands
- [x] `ui_scoring.c`: the hand name in the header's first line
- [x] Unit tests: bands, travel, exclusions; `test_panel.c` rewritten for the fold
- [x] Specs: `ingame.md` §5d/§8, `panel.md` §1/§2/§6

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] Tests pass (`make edit-gate` → 45 suites ok; every `tests/unit` binary exits 0)
- [x] Emulator frame check (choosing): rail gold 230..258 / 265..293 at y 248..265, hand mass
      184..230 — both on the derived rows
- [ ] Visual verification on hardware (owner look) — pending

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Goldens are skipped by the standing decision on this project; the owner's hardware look is the
  visual gate.
- The prototype (`docs/design/wireframes/ingame-layout.html`) stays with the change: it exports the
  per-phase JSON the array above was taken from, and is the place to dial a correction.
- The review that produced the array is recorded on #2744 (rounds on the hand's home, the
  derivation rule, the centre band, the scored row, the rail's sizes).

## Follow-up (#2744): the reference construction — prototype B

The #2744 rail (154×18 four pills, green/gold/red) was replaced after the owner asked for a
game-accurate redesign. The throwaway HTML prototype at `prototype/ingame-rail-accurate`
(commit `63c6649e`, `tools/prototype/ingame-rail-accurate.html`) compared today's rail (A),
the exact reference construction (B) and a widened PSP variant (C); the owner chose **B**.

**What changed.** `create_UIBox_buttons()` (`functions/UI_definitions.lua:976-1014`) was laid out
in reference units fitted to 480×272 (`1u = 272/12.9 = 21.0853 px`):

- root **7.90×1.7988u = 166.574×37.928 px** at **178.713,223.504** (bottom 261.432, 10.57 px above
  the screen edge), centred in 53; no outer tray, 0.15u root padding and child gaps;
- flow **Play Hand** (2.5u) · **Sort Hand** container (2.3u, ZSTACK) · **Discard** (2.5u), all
  stretched to the sort container's 1.4988u = 31.603 px height;
- Sort Hand container: `#22222222` fill, 1.581 px `#ECEEF2` outline, emboss line, 2.109 px
  radius, no container shadow; caption row 44.279×6.300 at local 2.109,2.109; **Rank** and
  **Suit** 18.977×14.760 at local x 4.217 / 25.302, y 12.626, `#FDA200` with white 0.325f labels;
- **Play Hand** `#009DFF`, **Discard** `#FE5F55`, both 52.713×31.603, white 0.47f labels
  top-aligned at 0.3u (the reference's stretched-button label placement); disabled fill `#666666`
  with white ink and `focusable=false`; all four buttons get the 30% black 1.581 px shadow;
- Rank/Suit no longer recolor with the last sort criterion; they are two separate actions
  (CROSS sorts; `sort_criteria` still records the last one for input);
- the choosing hand band rises from 184 to **171..217** so the reference-fit rail sits the
  source's 0.3u below the hand; the scoring band stays 217..263 and the rail stays hidden for
  the whole scoring pass; hand travel is now 171 ↔ 217 (46 px);
- rail input order now follows the visible order: Play Hand → Rank → Suit → Discard → Deck
  (LEFT reverses inside the rail, then continues to the sidebar); previously Play's RIGHT
  jumped to Discard and Discard's LEFT skipped the sort pair. Leaving the rail for Deck or
  Run Info now clears the rail's tree focus, so no stale focus ring stays on the old button.

**Implementation surface:** `src/ui/panel_rects.h` (all rail geometry + hand band), `panel.c`
(static asserts, comments), `src/screen/ingame.c` (rail builder, sort-box paint hook, update
logic), `src/ui/ui.c` + `src/ui.h` (`solid_round` button paint path for exact 2.1 px corners,
`text_offset_y` for the top-aligned verb labels), `src/colors.h` (reference rail palette),
`src/input/input_game.c` (left-to-right rail navigation), and the matching host tests
(`test_ingame_screen`, `test_panel`, `test_input_rail`, `test_colors`). Specs updated:
`docs/design/specs/ingame.md` §3/§4/§5d/§7/§8, `panel.md` §2/§4/§5, `component-library.md`,
`input-matrix.md`.

**Deliberate limits.** The reference's optional `play_button_pos = 1` swap is not ported; the
default Play / Sort / Discard order is fixed. Reference font metrics are not embedded — the
port BMFont sizes are chosen to match the reference's measured text advances.

**Verification:** `make -j8 EBOOT.PBP` passes; affected host suites pass; full `edit-gate` was
budget-exceeded on the shared runner at 18/95 suites, so the targeted suites are the evidence
until the landing gate runs. Hardware look remains the owner's visual gate.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
