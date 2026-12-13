---
type: change
status: archived
area: project
tags: [chg, stepper,color,order]
created: |
---

# CHG-1643-stepper-color-order

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`COLOR_STEPPER_BG` is documented as brown/orange and renders blue. Under this project's convention the
packed word is **AABBGGRR** (`graphics_make_color()` in `src/graphics.c` packs
`(A<<24)|(B<<16)|(G<<8)|R`, and `src/colors.h`'s header restates it), so `0xFFAA8844` is
RGB(0x44, 0x88, 0xAA) — blue. Read in RGB order the value is exactly the documented brown/orange,
which is the tell: the comment describes the intent and the value does not implement it.

This is the "ABGR/RGB colour-constant family" that `docs/audit/COMPONENTS-643.md` recorded as
**blocking** and `docs/audit/WIDGETS-1635.md` re-found as C3, still present for this constant. #1643
asked for the decision and for the family to be swept.

## Which half was wrong

The **value**. `src/colors.h` applies the convention correctly wherever a constant carries an explicit
RGB hex in its comment — `COLOR_GOLD 0xFF20A5DA` renders rgb(218,165,32), gold; `COLOR_SHOP_RED
0xFF2424D4` renders brick red; `COLOR_BACK_AMBER 0xFF0677D9` renders #D97706. The intent statements
that survive are the ones the values satisfy. `COLOR_STEPPER_BG`'s comment was the outlier, and the
convention is the authority, so the value moves:

    -#define COLOR_STEPPER_BG 0xFFAA8844u  // Brown/orange — stepper buttons
    +#define COLOR_STEPPER_BG 0xFF4488AAu  // Brown/orange (#AA8844) — stepper buttons

The hex is added to the comment for the same reason `COLOR_BACK_AMBER` carries one: a constant whose
comment states the rendered value cannot drift from it silently.

The component-library spec does not pin the stepper's box fill (its "Carousel selector" section gives
the arrow colour and the text size only), so the constant's own name and comment are the only
statement of intent available — which is why they decide it.

## The sweep

`tools/check_color_order.py` flags a `COLOR_*` constant whose name or comment names a hue the packed
value does not render: it decodes the word as ABGR and requires every hue named in the prose to be a
dominant channel. It found **nine** contradictions, not one — `COLOR_HAND_SEL_OUTLINE`,
`COLOR_FELT_BOSS`, `COLOR_DOT_UNCOMMON`, `COLOR_JOKER_RARITY_RARE`, `COLOR_CARD_OVERLAY_TINT` and the
three `COLOR_SCORE_SLOT_*`.

Those eight are **not** fixed here, deliberately: each is a different screen, and several are not
obviously transpositions at all — `COLOR_DOT_UNCOMMON` and `COLOR_JOKER_RARITY_RARE` render orange
while the reference game's rarity colours are orange/green/blue by tier, so the value may be right and
the comment stale. That is a design call per constant, so `tools/color_order_baseline.txt` records them
as accepted and the check fails on anything **not** in that file. A new transposition is caught; these
are dealt with one at a time instead of in a sweep that would have to guess eight times.

## Verification

**The settings golden is not a usable witness for this change, and saying so is part of the result.**
`make golden-test GOLDEN_SCREENS=settings:6` fails on **clean `main`** at 7111 px over tolerance
(5.45%), against 2717 px (2.08%) on this branch. The golden was re-recorded at `4f2652c3` by CHG-1607
and main has since gained enough rendered change to push it well past the band, so a red settings frame
says nothing about this constant. It is **not** re-recorded here — that would bless drift this change
did not cause and has not attributed.

**The change was verified at pixel level instead**, on the exact box the audit named
(`settings_frame_120.raw`, x 300-379, y 92-106):

| arm | dominant colour in the box | count | white label pixels |
|-----|---------------------------|-------|--------------------|
| control (clean `main`, no change) | rgb(68, 136, 170) — blue | 920 | 199 |
| this branch | rgb(170, 136, 68) — the documented brown/orange | 920 | 199 |

Same 920 pixels, same 199 label pixels, only the colour changed — so the fix does exactly what it
claims and moves nothing else on the screen.

- `tools/check_color_order.py --selftest` — 1 of 5 constants flagged, and only the transposed one.
- The guard has teeth: with the fix reverted the check reports `NEW COLOR_STEPPER_BG … but says
  'brown'` and exits 1; with the fix in place it exits 0.
- The PSP build is clean (`make EBOOT.PBP`, exit 0).
- `make test` — the host suite.

## Follow-ups

- The eight baselined constants need a per-constant decision, and at least two of them
  (`COLOR_DOT_UNCOMMON`, `COLOR_JOKER_RARITY_RARE`) may be comments that are wrong rather than values.
  They are on different screens, so they are separate changes.
- The `settings` golden is stale on `main` (5.45% over tolerance, before this change). Whether a stale
  golden should fail a build is #1600; the drift itself is #1534's class. Nothing here addresses it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
