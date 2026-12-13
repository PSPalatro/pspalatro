# CHG-1679-shop-buttons

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The shop's "Next Round" button label overflowed its box. `src/screen/shop.c` builds the action-button
column as a fixed 64-wide vbox (`ui_vbox(64, 68, 3)`) with both buttons at `min_w = 64`, but the label
is "▶ Next Round" (glyph + 10 chars) at `text_size 1.0f`. Measured on the committed shop golden: the red
fill spans x152..215 (exactly 64) while the white label spans x177..243 — ~28 px of text hangs past the
button's right edge, overlapping whatever sits beside it. The sibling "Reroll $5" (8 chars) fits, which
is why only one button looked broken.

The #1636 text-fit rule (`min_w` grows to text + 16 inset) cannot save this one: the column is a fixed
width, so the allocation caps the rect regardless of what `min_w` says.

## Approach

Widen the column and both buttons together, 64 → 88, in `src/screen/shop.c`:

- `bst = ui_vbox(88, 68, 3)` (plus its two comments naming the old width),
- `nb->min_w` (Next Round, id 151) and `rb->min_w` (Reroll, id 150) 64 → 88.

88 is measured, not round: the label is ~66 px, + 16 inset = 82 minimum, + 6 slack. Both buttons move
together so the column stays uniform. The shelf beside the column is `expand_w`, so it absorbs the 24 px;
the golden re-verify below proves it absorbed it without damage.

## Verification

- Shop golden, written as a mismatch first: 2032 px over tolerance, max channel diff 238 — and the diff
  bbox (x131..242 y124..184) covers only the two buttons' region, i.e. the widened fills plus the
  re-centered labels, nothing in the shelf or panel.
- The fixed frame read directly: "Next Round" fully inside the red fill, "Reroll $5" fully visible.
- Re-recorded with `--screens "shop:3"` (only the three shop files moved), then `GOLDEN PASS [shop]`
  with `pixels_over_tolerance: 0` — byte-exact.
- `make -C tests/unit run` — `All suites passed` (C change, so the host suite is the check that the
  unity build still compiles every suite that links this TU).

## Follow-ups

- None in this lane. The button-width class (fixed column narrower than its longest label at 1.0) is
  worth one grep the next time a label overflows: measure the label in the frame, add the 16 inset, and
  size the column to that — not to the shortest label.
