---
type: change
status: done
area: ui
tags: [chg, animation, hand, focus]
created: |
---

# CHG-1522-hand-focus-choreography

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1522 is a design/polish proposal, not a bug report: the port's hand already has
a fan, a movement spring, a focus lift and two outlines. What it lacked was a
**recorded decision** about the reference's hand-focus choreography, and the
proposal asked for four things — neighbour separation, a lift/scale hierarchy,
a D-pad reading of "tactile focus", and a review sequence — each of which needed
to be settled against the reference rather than against the proposal's prose.

Reading the reference directly (Balatro V0.11 unpacked tree) settled three of the
four against the proposal's assumptions, and found one real difference the port
should fix:

- **Neighbours never separate.** The hand branch of `CardArea:align_cards()`
  (`cardarea.lua:450-464`) has no `card.highlighted` term in X at all; only Y
  carries `- highlight_height` (`G.HIGHLIGHT_H = 0.2*G.CARD_H`, `globals.lua:213-214`).
  The fan re-spreads on card count / area width only.
- **Focus is not a lift in the reference.** `Card:hover` (`card.lua:4308-4329`) is
  `juice_up(0.05, 0.03)` + tooltip + `focused_ui`; the only hover scale is
  `zoom` +0.05 (`engine/moveable.lua:424`); the "you are here" cue is a white
  overlay on the card (`functions/UI_definitions.lua:289-310`, alpha eased
  1.5 → −1.5 over 0.2s) drawn **whatever the highlight state is**
  (`card.lua:4566-4570`).
- **The port's focus/selection cues did not compose.** `src/screen/ingame.c`
  drew the gold selection outline `else if (is_hovered)` — so on a card that was
  both focused and selected the white focus ring was dropped. The reference draws
  both.

## Approach

**Decisions recorded** (full text + cites in `docs/design/animation-timing.md` §4,
reference evidence in `docs/animation-requirements.md` §2.6, tokens in
`docs/design/specs/ingame.md` §3):

1. **No focused-card neighbour separation** — rejected, not deferred. The
   reference has no such term, and at 480x272 the fan already runs at 24px
   spacing for 8 cards (≈50% overlap), so an offset would have to be bought with
   a different fan spacing.
2. **The shipped lift/scale hierarchy is retained** — focus 14px / `scale` 1.2,
   selection 20px / `scale` 1.15. Deliberate deviation: no pointer means the
   reference's 0.2s flash cannot carry "where focus is now", and +5% `zoom` on a
   34px card is ~2px. The illustrative 15–20% / ~1.1x examples in the proposal are
   not adopted as constants.
3. **D-pad focus stays rigid** — no pointer-following tilt (mouse-only in the
   reference), idle tilt orbit suppressed for focused and selected cards
   (`src/idle_motion.c:53`), `reduced_motion` snaps the fan
   (`src/screen/ingame.c:479-484`).
4. **One code change:** the focus ring and the selection ring now compose. A card
   that is both focused and selected keeps the gold 3px ring at a 4px inset and
   gets the white focus ring just outside it at a 7px inset, 2px thick — the two
   would otherwise overlap in the same 3px band and the white one would be
   painted over. The focused-only rect is byte-identical to before
   (inset 3, thickness 3, same expression).

The fan's `angle` flattening for focused/selected cards is a no-op today
(`fan_angle = 0.0f`, `src/screen/ingame.c:443`), and the `Card fan arc` row in
`docs/design/animation-timing.md` §4 still claimed a 12° spread; that row is
corrected in the same pass.

## Tasks

- [x] Settle the four decisions against the reference source (cites above)
- [x] Record them in `docs/design/animation-timing.md` §4 and
      `docs/design/specs/ingame.md` §3
- [x] Compose the focus and selection rings in `src/screen/ingame.c`
- [x] Capture the review sequence (focus cycling / multi-selection / neutral) in PPSSPP
- [x] `make test` green

## Verification

- [x] Build passes — PSP toolchain present here: `make EBOOT.PBP RENDER_TEST=1
      FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=2` (with `PSP_LATRO_QA_INPUT=1` for the
      scripted captures), exit 0
- [x] Tests pass — `make test`
- [x] Visual verification in PPSSPP (hermetic `HOME`, headless, scripted input via
      the PSP-288 QA driver — see Notes for the exact frames and measurements)
- [x] The committed ingame golden still matches: the frame captured with this
      change (focused card, nothing selected, frame 120) compares to
      `tests/integration/golden/ingame_frame_120.raw` at max channel diff 6 with
      0 pixels over the gate's tolerance of 8 — i.e. the focused-only path and the
      rest of the ingame screen are unchanged against a frame recorded before it

## Context sync

- [x] No — change is internal, no context update needed (the two documents it
      records decisions in are named above)

## Notes

**Frames and measurements.** Captures are 480x272 RGBA dumps the guest writes
itself (`assetpoc_dump_sweep`), from a scratch build whose dump frame was moved
120 → 190 to leave room for scripted input after the deal animation (~85 frames)
blocks input; `src/main.c` is reverted before commit. Scripts and analysis live
outside the repo (scratch); the numbers they produced:

- *Focus + selection on one card*: the gold ring measures x 214–216 / 253–255 with
  its bottom edge at y 176–178 (42px wide = `CARD_WIDTH + 8`), and the white ring
  measures x 211–212 / 257–258 with its bottom edge at y 180–181 (48px wide =
  `CARD_WIDTH + 14`) — exactly the 3px inset difference the code specifies, with a
  1px gap between the rings and the gold ring intact. In the pre-change frame of
  the same script there is no white band at x 211–212 / 257–258 at all, and 0% of
  the gold ring's pixels are repainted.
- *Focus cycling / multi-selection / neutral*: `WARP INGAME` + `RIGHT`×2 (focus on
  the 3rd card, no selection), `CROSS`×2 on two cards with focus left on one of
  them (two gold rings, exact-gold pixel count 1099 vs 372 with no selection), and
  select → deselect → focus moved (back to 0 gold pixels).
- *Clipping / neighbour overlap*: from the layout constants the widest fan (8
  cards, 24px spacing) spans x 210–426 for the white ring, inside the 161–441 hand
  area; both rings start to leave the 480px screen at n = 13, because the draw
  path lays the fan out over all cards and ignores `hand_scroll_offset` — a
  pre-existing fan limit, not a new one (the gold ring clips at the same n).
- *Reduced motion*: the ring draws are static (no animation to gate);
  `reduced_motion` already snaps the fan and zeroes the idle orbit. The focus lift
  still glides under `reduced_motion` — the same as the reference, whose
  `reduced_motion` gates only the shader tilt (`engine/sprite.lua:98`) — and that
  is left as it is.
- *Frame cost*: the change adds one `graphics_draw_rect_outline` (4 quads) on the
  single card that is both focused and selected, and nothing in any other state.
  No emulator frame-rate figure is claimed as a hardware budget.

**Not done here (deliberately).** Sequence *capture harness* work belongs to #1479;
motion *coverage* tracking to #1482; per-letter text to #1481. The existing
play/scoring/cleanup animations were evaluated, not rewritten.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
