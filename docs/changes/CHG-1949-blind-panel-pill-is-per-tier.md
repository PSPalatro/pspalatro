# CHG-1949-blind-panel-pill-is-per-tier

The blue pill is correct; the spec's border row is what is stale.

## What

No asset changed. `docs/design/specs/blind-select.md:191` and
`docs/design/specs/blind-select-corrections.md:18` both still record the small
blind panel's **border** colour as `#0055D4`. That row is what is out of date.

## Why

#1949 measured a real asymmetry and asked which direction is correct: is the
small panel's `#0055D4` interior pill right and the other two missing it, or is
the pill wrong? The reference settles it, and the answer is that the pill is right.

`blind-select-corrections.md:20` is a **per-tier** row, read from the reference
image, and marked `†` as a corrected value:

    | Title bg | #0055D4 darker royal blue† | #423812 (dim yellow) | #2A2D30 neutral |

So the three title backgrounds are *supposed* to differ. `blind-select.md:194`
says the same thing independently, so this is two documents agreeing rather than
one being read generously.

The assets match that spec exactly. Every panel has a title-bg pill at
`y=36..52`, differing only in fill:

| panel | pill fill | spec (`blind-select-corrections.md:20`) |
|---|---|---|
| small | `#0055D4` | `#0055D4` ✓ |
| big | `#423812` | `#423812` ✓ |
| boss | `#2A2D30` | `#2A2D30` ✓ |

An earlier PR comment on #1935 claimed the border-colour fix was "already on
main". At the time of that comment `blind_panel_small.svg` still carried
`stroke="#0055D4"` on two rects, so the fix was not on main; #1935 carried it.
That is now merged (`4bba4258`).

## What was actually stale

The **border** row, not the title-bg row. #1905 changed the small panel's border
from `stroke="#0055D4"` to `stroke="#3E4346"` — aligning it with
`SHOP_CONTAINER_BORDER` in `docs/design/component-library.md:35`, which big and
boss already used. That change landed, but neither spec was updated, so both
still document a border colour that no longer exists in any of the three files.

Verified per panel on `4bba4258`, decoding each PNG and classifying blue pixels
by region rather than by file presence:

| panel | border blue pixels | interior blue pixels |
|---|---|---|
| small | 0 | 1268 (x=8..91, y=36..51) |
| big | 0 | 0 |
| boss | 0 | 0 |

0 border blue on all three confirms #1905 landed. The 1268 interior pixels are
the title pill, at exactly the rect's bounds.

## The fix

Correct the two spec rows to `#3E4346` for the small blind's border, and say why
— the value moved because #1905 aligned it with the shared
`SHOP_CONTAINER_BORDER` token, which the spec already names elsewhere. Without
that sentence the next reader inherits a corrected table with no recorded cause,
which is how this became a question in the first place.

The title-bg row is left exactly as it is: it is the documented source of truth
for the per-tier differentiation, and the assets already obey it.

## What would count as verified

A pixel check asserting **no panel carries a `#0055D4` stroke** — which passes
today and locks the border fix in place — and that each panel's title pill matches
its own spec row rather than a single shared colour. The second is the assertion
that would have caught a well-meaning "make them all the same" change.