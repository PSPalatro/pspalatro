---
type: doc
status: done
area: project
tags: [ui, booster]
---

# CHG-2784-booster-card-size

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

The booster pack reveal row drew every item at `CARD_WIDTH × CARD_HEIGHT`
(34×46). That is smaller than the reference card-to-screen ratio:
`G.CARD_W = 2.4*35/41` of a 20-tile room is 49.2 px on 480 wide, and
`G.CARD_H = 2.4*47/41` of an 11.5-tile room is 65.1 px on 272 high.

The reveal therefore looked shrunken next to the original game. The agreed
target is ~49×65.

## Approach

- Add a booster-only `BOOSTER_CARD_SCALE` (1.43) and
  `BOOSTER_CARD_WIDTH/HEIGHT` (≈48.6×65.8) in `src/draw_api.h`. The gameplay
  card stays 34×46; a uniform scale preserves the 69:93 atlas aspect.
- Tree path (`src/screen/booster.c`): slot and row sizes use the new
  dimensions; the overlay `DrawObject.scale` and centring offsets are synced
  so the focus frame and hint use the same rect as the node.
- Legacy path (`src/draw_gameplay.c`, `src/events_actions_blind_booster.c`):
  face-down and revealed cards use the scale; row positions use
  `BOOSTER_CARD_WIDTH`, with the half-growth offsets that keep the visual
  cards on their slots.
- Chrome: `game_draw_item_button()` hangs the Select button off the scaled
  card edge; the hint panel clears the scaled top/bottom instead of the
  34×46 base.
- Pin the slot size in `tests/unit/test_booster_open.c`; update
  `docs/design/specs/booster-open.md`.

The sealed pack/tear beat is unchanged — it is the pack, not a revealed card.

## Tasks

- [x] Add the booster scale/constants.
- [x] Tree path sizes and overlay sync.
- [x] Legacy path scale, row spacing and centring.
- [x] Scale the Select button and hint anchor.
- [x] Pin the size in the host suite and update the spec.
- [x] Golden re-record deliberately skipped by owner; the booster frames stay stale.

## Verification

- [x] `make edit-gate` — build + 15 mapped suites pass. Exit 3 is the
      `src/draw_hints.c` coverage gap, named in Notes.
- [ ] `make golden-update` — skipped by owner decision (2026-12-10). The
      `booster`/`booster_hand` goldens still show the old 34×46 cards and will
      need re-recording before the next pixel-gate run.
- [x] Host geometry: `test_booster_open` measures 48.6×65.8 slots and a
      five-card row at x=154.5…380.9, inside the content column.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

The reference target is 49×65; the uniform 1.43 scale lands at 48.6×65.8. The
0.8 px height difference is the price of preserving the atlas aspect rather
than stretching the card. Five cards at 49 + 4×8 gaps = 277 px, inside the
358 px content column, so the mega row still fits.

`src/draw_hints.c` is linked by no host suite, so the edit gate reports a
coverage gap for it. The change is a positional formula (the panel clears the
scaled top/bottom); the booster golden would be the pixel check, but the golden
re-record was deliberately skipped for this landing. The next golden run will
flag `booster`/`booster_hand` until those frames are re-recorded.

## See Also

- Issue #2784 — this change.
- [[docs/design/specs/booster-open|Booster Pack Opening spec]]
- [[docs/changes/INDEX|Change index]]
