---
type: change
status: archived
area: project
tags: [chg, text,fit,audit]
created: |
---

# CHG-1636-text-fit-audit

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1636 asks for an audit of every text rendering path: which labels draw outside the
container that holds them, why, and what fixes each one. The issue's own scan comment
(2026-09-19) lists six candidates, all of them hypotheses read off the source.

The reason the question could only be answered by looking at screens is that the UI had
nowhere to ask it. `ui_draw_leaf()` centres a text node's string in the node's rect
(`src/ui/ui.c`), and the advance that decides whether the string fits is computed inside
that draw call — so "this label is too wide for its box" was not a measurement any code
could make, a test could assert, or a log could report. Every screen had to be eyeballed
in PPSSPP, and a box too small for its text stayed invisible until someone looked at that
exact screen.

Two other facts shaped the fix:

* `ui_measure_text_node()` — the one place a label or button is sized from its string —
  ran only when `min_w`/`min_h` were **0**. A declared minimum was therefore not a floor
  but a *substitute* for measuring, and the one text widget that always declares one,
  `ui_button()` (`min_w = 80`), was never measured at all.
* A container allocates its children from their `min_w` and only then visits them, which
  is where a text leaf gets measured. So a floor raised during the visit lands one pass
  late — and `ui_layout()` runs from the **build** path (`blinds.c:481`, `ingame.c:293`,
  `shop.c:1322`, …), so a screen built and shown once would never see the corrected rect.

## Approach

**One definition, two readers.** `ui_measure_drawn_text()` / `ui_text_fit_of()` in
`src/ui/ui.c` are now the only place that asks whether a string fits its rect, and:

* `ui_text_fit_report(root)` logs every offender in a tree with its numbers. It runs from
  `ui_dump_active_roots()` (DEBUG builds, `debug_state_dump.c:285`), so the audit reaches
  the screens no host test can build (shop, booster, run info) from the device itself.
* `ui_text_fit_collect(root, out, max)` hands the same entries to a test, and returns the
  true count even when the caller's array is smaller.

**A declared minimum is a floor now.** `ui_measure_text_node()` raises a declared `min_w`
to the measured advance when the text needs more (plus the 16px inset a measured button
already gets); a node that declares nothing keeps the old behaviour exactly — it takes its
parent's box and centres, which is how every bare label is laid out. The raise is applied
to a container's text children **before** the container sizes them, so it takes effect on
the first pass. Two deliberate exclusions:

* nodes placed by an absolute slot (`off_x`/`off_y`, #1332 — the blind cards' baked-art
  boxes) are not resized: growing them would move the centred text inside art laid out for
  the declared width. The audit keeps naming them until the screen that declares the slot
  repairs it, which is what happened for five boxes below.
* height is measured, logged, and **not** judged: the drawn height of a line is its glyph
  extent, not the line height `graphics_get_text_height()` reports (6x11 draws 8px glyphs
  into an 11px line), and a box shorter than its line is the norm here — every blind-card
  slot is 10px for an 11px line and reads correctly in the screen goldens.

**Every box fixed below was widened about its own centre**, so the drawn text does not
move by a pixel and no screen golden changes: the text is centred in the box, so the box
now declares the space the string actually uses.

## Tasks

- [x] `ui_text_fit_report` / `ui_text_fit_collect` — the audit, and the single fit
      definition both read (`src/ui/ui.c`, declared in `src/ui.h`)
- [x] Run the audit from `ui_dump_active_roots()` so DEBUG builds report live screens
- [x] `ui_measure_text_node`: a declared `min_w` is a floor; measure declared floors in
      the container pass so one layout pass is enough
- [x] `tests/unit/test_text_fit.c` (+ `TFIT_TARGET`) — the rule and the audit, driven by
      the shipped `.fnt` metrics; asserts the menu tree audits clean
- [x] Fix the five boxes the audit found, and the latent chip-target slot
- [x] File the follow-ups the audit cannot fix without moving pixels (below)

## Verification

- [x] `make test` — all suites (including the new `test_text_fit`) pass; `make
      check-dev-build` per-file build passes
- [x] Mutation check on the new suite: reverting the floor raise, removing the
      pre-measure pass, making the audit never report, loosening its slack to 1000px, and
      removing its 0x0-rect skip each make `test_text_fit` fail, naming the line
- [x] Audit run over the real trees a host test can build (menu, blind select with the
      baked sidebar + cards, via the same link sets `TREE_SRCS`/`IG_SRCS` use): **0**
      offenders after this change, 5 before it
- [x] `python3 scripts/check-test-reachability.py`, `python3 scripts/check-doc-index.py`,
      `bash scripts/check-chg-record.sh`
- [ ] Visual verification in PPSSPP — **not run**: the goldens are unchanged by
      construction (every box edit preserves its centre, and no button in a golden screen
      had text wider than its floor), so the recorded frames still apply; the issue's
      still-open items are the ones that would move pixels.

## Audit result — the issue's six candidates, with numbers

Measured against the shipped metrics (`assets/runtime/fonts/*.fnt`, the files
`g_font_config` loads): FONT_ROLE_LARGE is the 22px face (digits 10px, ×0.85 = 8.5px),
FONT_ROLE_BODY/SMALL the 6x11 (≈5px), FONT_ROLE_MED the 5x7 (≈5px), FONT_ROLE_TINY the
Atari small (4px).

| # | Scan claim | Verdict | Evidence |
|---|-----------|---------|----------|
| 1 | `ui_button()` hardcodes `min_w=80`/`min_h=24`, bypassing measurement | **Real, fixed** | The declared minimum suppressed measurement entirely. Fixed as a floor (above). Note the scan's example (collection category buttons) was never affected: those set `expand_w`, which wins over `min_w` in the flow. |
| 2 | Sidebar baked overrides create 10–20px boxes for wider text | **Partly real, fixed** | Two boxes were narrower than their text on **every** frame: "Round score" 58px in a 52px box (ud 6) and the ante value "N/8", 23.8px in a 20px box (ud 12) — both widened about their centre. The rest fit at the frame-120 state; the ones that do not fit an unbounded value are follow-up **#1646** (score/chips/cash are sized for 1–2 glyphs: "1000" is 34px in an 18px and a 20px box, "$1000" 41.6px in a 30px box). |
| 3 | Zone-1 headers overflow 14px height / 118px width | **Not reproduced** | "Choose your" is 67.9px and "next Blind" 56px at 0.7 in the 22px face, inside a 118px box — audit clean. The 14px box against a 14.7px line is the line-height/leading case the audit reports but does not judge (see above), not a glyph overflow. |
| 4 | Settings row space pressure with "Display Stickers in Run" | **Not reproduced** | The longest label in that tab is 95px at size 1.0 in the 6x11 face, in a row whose control is ~50px of a ~300px content box; the audit is clean on the row. |
| 5 | Collection cell names exceed `CELL_W=82` | **Partly real, not fixed** | The scan's own numbers are off (at 6x11, "Blueprint" is 45px, "Cavendish" 43px — not 60/65px) and most names fit. The longest real name, "Delayed Gratification", is 89px, so it does spill into the 4px gutter between cells. Follow-up **#1646** (it needs a decision — ellipsis, a smaller face, or a wider cell — not just a wider box; see the audit's limit below). |
| 6 | `halign`/`valign` are ignored for text centring | **Real as a code fact, not the cause of any instance** | `ui_draw_leaf()` centres every string regardless of the node's `halign`. But nodes are sized to their text now, so the declaration only matters for nodes whose box is wider than their string — and honouring it would re-align every label whose `halign` is the default `0` (`UI_ALIGN_START`), which is every node in the tree. That is a behaviour change of its own size; follow-up **#1646**. |

## Instances fixed on this branch

| Screen | Node | Was | Now |
|--------|------|-----|-----|
| every screen | `ui_button()` text wider than the 80px floor | drew through both edges; the rect never grew | floor raised to the measured advance + 16px, in the same layout pass |
| every screen | a label declaring a `min_w` smaller than its text | kept the declared box | box raised to the text |
| sidebar (ingame / blinds / shop) | "Round score" label (ud 6) | 52px box, 58px string (+6px) | 60px, `x` 8→4 — centre 34 unchanged |
| sidebar | ante value (ud 12) | 20px box, 23.8px string (+3.8px) | 26px, `x` 53→50 — centre 63 unchanged |
| blind card (small/big) | "Score at least" (desc0) | 60px slot, 61px string | 62px, `x` 12→11 — centre 42 unchanged |
| blind card (boss) | "Reward: $N" | 40px slot, 45px string (+5px) | 46px, `x` 30→27 — centre 50 unchanged |
| blind card | chip-target number | 16px slot — held "300" (13.5px) but not "2,000" (22.5px) or "50,000" (24.3px) | 28px, `x` 72→66 — centre 80 unchanged |

## Notes

**Follow-up #1646** carries what this branch measured but deliberately did not change,
because each of them moves drawn pixels and therefore at least one screen golden:

1. **The blind card's "Score at least" pair abuts.** The label's slot ends at x=73 and the
   number's slot starts at x=72, so the pair reads "Score at least300" in the committed
   `blinds_frame_120.png`. The label side is fixed (its box now holds the string); the gap
   needs the number to move, which is a re-record plus a look at the baked panel art.
2. **The sidebar's numeric value boxes are sized for 1–2 glyphs** while the values are
   unbounded (score ud 5, chips/mult ud 7/8, cash ud 11). The honest fix anchors each box
   to the space the baked capsule gives it — the score capsule is x=42–122 — which moves
   the value left at every size and changes three goldens (ingame, blinds, shop).
3. **Vertical:** those value boxes are 10–14px tall while the 22px face's glyphs are 13.6px
   at 0.85, so the glyphs sit ~2px below the ante/round pill's inner area. Centred, so it
   reads correctly in the goldens; out of scope for a width audit.
4. **Collection names and `halign`:** see rows 5 and 6 above.

**The audit's limit.** It judges a node's own rect, not its parent's. A label whose box
grows past the cell that allocated it (the long collection name, once the pre-existing
`min_w = tw` rule expands it) audits clean while its text still crosses into the
neighbouring column. Judging the parent's rect was tried and rejected: overlapping rects
are legitimate in this tree (ZSTACK overlays, the sidebar's absolute overrides), and the
false positives would cost more than the case is worth.

**What this branch does not claim:** no screen golden was re-recorded, because no fix here
moves a drawn pixel. Where the scan comment's example could not be reproduced (rows 3 and
4), the numbers above are the refutation, not a look at a screenshot.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
