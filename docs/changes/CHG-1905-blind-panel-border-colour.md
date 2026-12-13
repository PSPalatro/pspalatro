# CHG-1905-blind-panel-border-colour

## What

`assets/generated/svg/blind_panel_small.svg` — the two `stroke="#0055D4"` values
on the card body and the upper container become `stroke="#3E4346"`, and the
rasterised `assets/generated/svg-out/blind_panel_small.png` is regenerated from
it via `tools/svg2psp.sh`.

## Why

On blind select the first panel read as uniquely coloured while the other two
looked neutral. Measured, not assumed — the outermost opaque ring of each PNG:

| Panel | border pixel |
|---|---|
| small | `(0, 87, 215)` blue |
| big | `(60, 67, 67)` grey |
| boss | `(60, 67, 67)` grey |

The border is baked into the artwork, so the first panel differed because its
source stroke differed. `#3E4346` is the existing `SHOP_CONTAINER_BORDER` token
in `docs/design/component-library.md:35`, already used by `blind_panel_big.svg`
and `blind_panel_boss.svg` — so this aligns the odd one out with the documented
token rather than inventing a colour.

## The issue's premise was outdated

#1905 states there is "no generator script for these PNGs in `scripts/`, so the
art has no reproducible source and editing them means hand-editing binaries."
Both parts are no longer true: the sources are
`assets/generated/svg/blind_panel_*.svg`, rasterised by `tools/svg2psp.sh` via
the Makefile rule at `Makefile:793-804`. So this took the issue's **Option 1**
(regenerate from source) rather than Option 2 (add a stroke primitive to the
shared graphics layer), which is the lower-risk half of its own analysis:
Option 2 touches rendering used by every panel, and this needed no new
primitive at all.

## Scope

The blue `fill="#0055D4"` on the Zone 2 title badge (line 9) is **kept**. It is
panel content, not a border, and `blind_panel_big.svg` carries its own distinct
badge colour (`#423812`), so the badges are differentiated by design. Removing
it would go beyond the reported defect.

## Verification

- Regenerated PNG's border ring now reads `(60, 67, 67)` — identical to big and boss.
- **0 changed pixels outside the two stroked rects** (the interior is untouched;
  the 8.76% overall figure is those rects plus anti-aliasing rounding on their edges).
- Strongly-blue opaque pixels drop 3037 → 1384; every remaining one is in rows
  37–50, which is the SELECT button and title badge.
- `blind_panel_big.png` and `blind_panel_boss.png` are byte-identical to their
  committed versions — only the small panel was regenerated.

### Why the overhang claim became true only after #1944

This record originally accompanied a `width="105" height="225"` SVG, whose stroke
overhung the viewBox by one column on the right (x=104) and one row at the bottom.
That overhang is why its own diff showed ~285 changed pixels in the x=104 column: the
column existed only because the canvas was oversized, so the extra stroked pixels at
its edge changed when the stroke changed.

#1944 trimmed the canvas to `width="100" height="220"`, matching the viewBox, and
landed independently of this record. Merging the two therefore makes the
"0 changed pixels outside the two stroked rects" statement true **by removing the
column that contradicted it**, rather than by correcting the measurement.

The colour change itself was always confined to the two stroked rects. The canvas is
what made an overhang column exist in the first place.

The resolved file therefore carries BOTH fixes and neither alone:

    SVG   width="100" height="220"   <- #1944's canvas trim
    SVG   stroke="#3E4346" x2        <- this record's colour fix

The regenerated PNG is 100x220, read from the PNG's own IHDR chunk rather than from
the converter's log line.
