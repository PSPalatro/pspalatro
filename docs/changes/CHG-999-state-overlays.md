---
type: change
status: archived
area: project
tags: [chg, state,overlays]
created: |
---

# CHG-999-state-overlays

| Field | Value |
|-------|-------|
| Created | 2026-08-14 |
| Last updated | 2026-08-14 |
| Owner | <agent> |
## Context

P1.8 feel items (docs/animation-requirements.md §4.3): static state overlays were
missing or incomplete. Debuff showed a blue tint (ABGR channel-order bug) with no
X; played/greyed had no overlay; vouchers had no frame and boosters only framed on
focus; stickers rendered in `game_draw_joker` only (single sticker, dropped
eternal+rental combos) and were absent from the ingame joker rail and shop.

## Approach

Static overlays only (no animation, no pulse), all in the existing card/joker draw
paths:

- `card_draw_debuff_overlay()`: fixed tint channel order to red + drew a static X
  (two rotated solid bars along the card diagonals). Fixed `COLOR_CARD_OVERLAY_TINT`
  0x50FF0000 → 0x500000FF (was blue in ABGR).
- New `card_draw_played_overlay()` + `card_is_in_played_hand()`: cards in
  `g_game_state.played_hand` get a grey quad, drawn topmost (reference draw order
  `... debuff → played`). Wired into `card_draw_overlays()`.
- New `joker_draw_stickers()`: draws every sticker present (eternal/perishable/
  rental cells 0/10/11), replacing the single-sticker ternary in `game_draw_joker`
  and adding badges to the ingame joker rail, shop singles, and shop owned-joker zone.
- Voucher/booster frame overlays: gold rect outline for vouchers, white for
  boosters in the shop unified draw loop (reference 'voucher'/'booster' shaders).
- Debuff X also wired into ingame joker rail + shop owned-joker zone.

## Tasks

- [x] Fix COLOR_CARD_OVERLAY_TINT channel order (blue → red)
- [x] Add static debuff X to card_draw_debuff_overlay
- [x] Add played/greyed overlay (played_hand membership)
- [x] Add voucher/booster frame overlays in shop loop
- [x] Add joker_draw_stickers helper (multi-sticker) + wire into all joker draws
- [x] Unit tests (card_is_in_played_hand, sticker/debuff/played smoke)

## Verification

- [x] `make dev` passes (PSP dev build)
- [x] `make -j8 EBOOT.PBP` passes
- [x] `make -C tests/unit run` — all suites pass (67+ suites)
- [x] test_draw_gameplay extended: played-hand membership, multi-sticker, overlay smoke

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Sticker hook into #822: sticker data lives on `struct Joker` (eternal/perishable/
rental booleans); rendering was already in `game_draw_joker` from #822 but single-
sticker and missing from the rail/shop. The rail and shop draw jokers as raw tiles
(not via `game_draw_joker`), so the shared `joker_draw_stickers()` helper now covers
all four surfaces.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
