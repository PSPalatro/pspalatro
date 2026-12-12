---
type: code
status: done
area: ui
tags: [booster, layout, centring]
---

# CHG-1814-booster-canvas-centring

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | — |

## Context

The booster-open panel's columns centred on the full 480x272 frame, which
includes the 118px sidebar. The slot row therefore landed well left of the play
area's centre: measured on the committed `booster:9` golden, the card ink run
spanned x[200,288], centre **244**, against a canvas centre of **300**
(`CANVAS_X`=122, `CANVAS_W`=358, `src/draw_api.h:42`).

## Approach

Inset the panel's content column to the canvas via its left margin, and set its
build width to `CANVAS_W`.

The lever is the **margin**, not `x` or `w`: `content` is a `ui_vbox` child of
the full-screen zstack root, and `ui_layout` assigns `node->x = x` from the
parent's rect (see `layout_hbox`/`layout_vbox`, `src/ui/ui.c:172` and the vbox
equivalent). A build-time `x` or width is silently overwritten. `margin[3]` is
the only inset that survives layout — `avail_w` is computed as
`w - margin[1] - margin[3]`, so the children then centre within the canvas.

The root stays full-screen, so the translucent backdrop quad is unaffected.
This matches how `ingame.c` centres on `CANVAS_X + CANVAS_W/2`.

## Tasks

- [x] Inset `content` with `margin[3] = CANVAS_X` and width `CANVAS_W`
- [x] Re-record the `booster:9` golden
- [x] Measure the row centre before/after

## Verification

- [x] Build passes
- [x] Host unit tests pass (`make -C tests/unit run`)
- [x] Visual verification — measured, not eyeballed
- [x] Golden re-recorded and re-verified

Measured card row centre: **244 -> 305** against a canvas centre of **300**.
The residual ~5px is the focused card's tooltip, which centres on the focused
item by design — the tooltip row measured 80px wide at y168-184 in the
post-fix frame, i.e. the hover description now renders rather than being
clipped by the old position.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Measured on a band of y110-190, not y118-173. The card row spans roughly
  y110-190 and a narrower window cuts through the middle of the cards, which
  reads as "no ink" and looks like a vertical regression when the layout is
  fine. Two separate false readings came from this during the fix.
- Do not assume a card pitch. The slots are `min_w = CARD_WIDTH` (34) laid out
  by an hbox with gap 8, but the rendered ink runs merge; derive the extent
  from the frame rather than predicting it.
- #1813 (no host test of the real builder, and the existing test covers a
  2-item buffoon pack while this golden captures a 3-item standard pack) is the
  reason this could not be verified host-side. Filed separately.

## See Also

- [[docs/changes/INDEX|Change Index]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
