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
| Last updated | 2026-12-09 |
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

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
