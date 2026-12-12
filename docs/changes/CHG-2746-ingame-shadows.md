---
type: doc
status: done
area: ui
tags: [ingame, shadows, panel]
---

# CHG-2746-ingame-shadows

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | Scott |

## Context

The play area had three shadows with three different stories. The hand band had none —
`PANEL_SHADOW_PAD` positioned the band but nothing painted behind it. The joker/consumable trays
painted a hard 2 px black rect at alpha 64 behind a 4 px rounded fill. And the "play-area shadow"
the owner spotted was not a shadow at all: it was the blind progress bar's own dark track, a 200×8
rect at `y150` positioned from `CANVAS_X/W`, so it was off-centre in the play area and — after
#2744 — sat exactly on the scored row.

## Approach

- One shadow for the hand band and the trays, in **one config**: `panel_shadow` in `panel.h` —
  `COLOR_SHADOW_SOFT` (0.20 black), radius 8, pad 4 (the hand's reach past the fan), offset 2
  (the trays'). Neither object carries its own copy of those numbers.
- The play area paints **nothing**: its flat `#305040` fill was a rectangle darker than the felt
  plasma around it, which is the "large shadow box" the owner saw. The art supplies the felt now.
- The hand band draws its shadow from the fan's bounding box (the cards' draw rects), only while
  the hand has cards, and before the cards so it is a backdrop.
- The trays' shadow becomes a rounded quad in the same colour instead of a hard rect.
- The blind bar loses its track, is centred on the play area (`PANEL_TABLE_X` + `PANEL_TABLE_W/2`)
  and moves into the `134..150` gap: `PANEL_BLIND_BAR_Y` = 138, `200×8`.

## Tasks

- [x] `colors.h`: `COLOR_SHADOW_SOFT` (0,0,0,46)
- [x] `panel.h`/`panel.c`: the one `panel_shadow` config; the play area stops painting its fill
- [x] `panel_rects.h`: the blind bar's row
- [x] `panel.c`: the tray shadow; a static assert that the bar's row is between the header and the
      scored row
- [x] `ingame.c`: the hand band's shadow; the blind bar without its track
- [x] Tests: the hand band casts the shared shadow with cards and none without; the bar's row
- [x] `graphics_draw_rounded_solid_quad_true()`: the existing primitive drew square corners (its
      `r` only moved the seams), which is why the radius showed no change; the shadow now uses a
      quarter-circle-per-corner fill, so radius 8 is a corner the eye sees
- [x] The tray fill removed: the zone's surface IS the shared shadow (0.20, radius 8, offset 0).
      The fill was the visible weight, and the 2 px shadow behind it could never read
- [x] Specs: `ingame.md` §3/§8, `panel.md` §1

## Verification

- [x] Build passes (`make EBOOT.PBP`)
- [x] Tests pass (`make edit-gate` → 12 suites ok)
- [x] Emulator frame: the hand band's shadow is present at `180..234` in the shared colour
      (felt × 0.66), and the old 200×8 track at `y150` is gone (1600 px → 0)
- [ ] Visual verification on hardware (owner look) — pending

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The hand shadow's rect is not unit-tested for geometry because the ingame suite stubs
  `card_get_draw_rect` (the screen's draw layer is not linked there); the colour and the
  presence/absence are asserted, and the placement is checked in the emulator frame.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
