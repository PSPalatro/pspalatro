---
type: change
status: done
area: ui
tags: [blinds, golden, ui-state]
---

# CHG-1904-blind-panel-position-and-state

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

Two defects on the blind select screen, both reported against the same screen.

**Position (#1819).** The blind panel row rendered raised, with dead background
beneath it. Measured on `tests/integration/golden/blinds_frame_120.png` by
locating the card's border lines across `x247-328`: before this change the border
ran `y0-224` in a 272px screen, so 47px sat below the panel and 0 above.

The cause traces to #1818, which removed the bottom rail and left the trailing
spacer as the only `expand_h` child. `layout_vbox` (`src/ui/ui.c:259`) divides
`avail_h - fixed_h` across every expanding child, so a single trailing spacer
takes the whole 47px and pushes the row to the top. The "should be at normal
height" report and this measured state are the same thing.

**State (#1904, reported in the same thread).** The selectable panel read greyed
out while a completed blind read in full colour — the two states were inverted.
The intended rule: the selectable panel is in colour, everything else is greyed,
and a blind that has been skipped or completed greys as well.

The root cause is that the greying logic never reached the screen. The card node
is `no_fill` and its visible background is a baked texture drawn as an overlay
in `game_draw_blind_select()` at `src/screen/blinds.c:810` with `rcol =
0xFFFFFFFF` — unconditionally full opacity. The three-way state colours
`game_update_blind_select()` computes at `src/screen/blinds.c:518-523` are
assigned to `card->color`, but on a `no_fill` node whose background is a texture
that colour is never drawn. Every panel therefore rendered identically.

## Approach

**Position.** All the slack goes above the row rather than below it. The leading
spacer stays `expand_h` and the trailing one is removed, so the single expanding
child absorbs the 47px. This is a one-node deletion, not a computed offset.

The #1761 constraint that pinned `card_area` to a fixed 225px height and top
alignment — "CENTER put the cards at y~24 and shoved the bottom rail
off-canvas" — no longer applies: #1818 removed the rail there was nothing to
shove.

**State.** Tint the texture overlay in the draw pass from the same three-way
state the update already computes. The current blind draws at full opacity;
non-current blinds take a white overlay that desaturates the texture to grey,
with completed or skipped blinds darker than merely-upcoming ones so "already
dealt with" reads differently from "not yet offered".

`reroll_area` is `visible=false`, so `layout_vbox` skips it: the slack is
`272 - 224 = 48`, 24 per side.

## Tasks

- [x] Measure the panel's vertical extent on the golden before changing anything
- [x] Move the expanding slack above the card row
- [x] Re-capture and confirm the border reaches the last screen row
- [x] Trace why the state greying never reached the screen
- [x] Tint the texture overlay per state
- [x] Multiply the reveal fade into the tint instead of replacing it
- [x] Prove the tint with a control capture
- [x] Re-record the `blinds:1` golden

## Verification

- [x] Build passes (`make EBOOT.PBP`, no new warnings in `blinds.c`)
- [x] Tests pass (`make test` — 42/42 in the script suite; the one `check_golden_fixtures`
      complaint is the anchor check, see Notes)
- [x] Visual verification — golden re-recorded, 0 px over tolerance, 11/11 distinct

Measured after the change:

- Card border at `y47-271` in a 272px screen: 47 above, 0 below, height
  unchanged at 224. The panel's closing border pixel `(55,50,52)` lands on the
  final row, so the bottom edge is drawn in full and not clipped.
- State tint, against a control capture built with the tint disabled: the
  current panel is **byte-identical, 0 px changed**; the other two change by
  ~22k px each. `cur` is 1 at draw time, so the Big Blind is the selectable
  panel and correctly stays in full colour.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The reveal animation would have undone the tint.** `blinds.c` multiplies a
fade into `rcol` when `blind_reveal_progress(i) < 1.0`, and the original
version of this change assigned rather than combined — a non-current panel
would have flashed back to full colour for the duration of its reveal. It now
multiplies the reveal alpha into the state tint.

**Two corrections made during this work, both worth keeping:**

1. "Raised" was first read as "should be vertically centred", and a two-spacer
   centring fix was built and captured. That inference was wrong; the report
   means the panel belongs at the bottom, flush with the screen edge. The
   correct change was smaller — drop the trailing spacer rather than balance
   two.
2. A `blind=0` value was read from a debug-log field to identify the current
   blind. That event was a different snapshot, not `state_snapshot`, and the
   value was wrong. The byte-identical control comparison is what actually
   established `cur == 1`.

**Not done here — the border, filed as #1905.** The three panels are three
separate 105x225 PNGs (`blind_panel_{small,big,boss}.png`), each with its own
border painted into the artwork: Small is blue `(0,87,215)`, Big and Boss are
neutral grey `(60,67,67)`. There is no generator script for them in the repo, so
the art has no reproducible source. The Small panel therefore reads as uniquely
blue-bordered while the others look grey.

An attempt was made to draw the border in code — a rounded quad 2px larger than
the panel, before the texture, leaving a ring. It was reverted: `graphics_draw_rounded_solid_quad`
fills the whole rect rather than stroking an outline, so the quad covered the
baked texture and all three panels became flat colour fills. Caught by
measurement before commit. `node->border` is not usable either — `ui.c:753`
draws it in one hardcoded colour and `ui.c:761` refills the interior, which on a
`no_fill` textured card paints over the panel art. A correct fix needs a real
outline primitive in the graphics layer, or regenerated PNGs without baked
borders.

**The `make test` failure is expected and resolves on merge.** The `blinds`
golden records anchor `92c6fa11`, which is not yet an ancestor of `github/main`
because this branch is unmerged. That check exists to catch a golden recorded on
a line the repo does not build from (#1252/#1339), so it is correctly reporting
an unmerged branch.

## Related issues

- #1819 — the position half of this change
- #1904 — the state half (this record's key issue; CHG-1819 is already taken on
  main by `CHG-1819-blind-select-guard-and-spec.md` for #1551)
- #1905 — panel borders are baked per-PNG and need an outline primitive

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
