---
type: doc
status: done
area: ui
tags: [change, ui, endgame, colour, golden, 2453]
---

# CHG-2453-endgame-overlay

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`docs/audit/COMPONENTS-643.md` finding **C3** (2026-08-06) says the run-end screen
draws a red 50% full-screen overlay for **both** YOU WIN and GAME OVER, so a win
is tinted red, and that the overlay "stacks with the double backdrop". The audit
warns its own citations are as-of its date, so this record re-verified both halves
against current `github/main` before changing anything.

**Re-verified.** The colour half still reproduces, exactly as filed:

```c
// src/screen/endgame.c, before this change — game_draw_end_game_info()
graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                         graphics_make_color(255, 0, 0, 128));
```

`game_draw_you_win_panel()` and `game_draw_game_over_panel()` are two one-line
wrappers around one `game_draw_end_game_info()`, so the wash is outcome-blind by
construction. Measured on the committed goldens before the change, at a pixel
outside the modal panel — the two screens were byte-identical there:

| screen | surround before |
|---|---|
| `won_end`  | rgb(66,23,19) at (5,5), rgb(77,29,24) at (60,140) |
| `lost_end` | rgb(66,23,19) at (5,5), rgb(77,29,24) at (60,140) |

**The stacking half is stale.** The audit's evidence for it is M1, "double-drawn
backdrop": `ui_create_subpage_draw()` drew its own 0x88000000 dim *and* the tree's
backdrop node drew a second, because the tree's node was a `UI_LABEL` that could
not paint a fill while still satisfying `ui_tree_has_backdrop()`. CHG-1490 moved
those nodes onto `ui_hbox()` and the predicate gained its `ui_type_can_paint_fill`
half, so the endgame screen has drawn **one** 0x88000000 layer since. What
remained, and is the part this change removes, is that the red quad was drawn
*under* that one dim: `ui_create_subpage_draw()` paints its procedural panel, then
`ui_draw(root)` walks the tree backdrop-first, so the tint was multiplied down by
53% black before it ever reached the screen. That is why both panels read as a
muddy rgb(66,23,19) rather than as a 50% red.

The audit's "transition mask" is not involved either. The endgame substage is
entered from inside an automated-event coroutine (`automated_event_goto_lost_end`
/ `_won_end`, `src/events_actions.c`), where `game_go_to_stage()` skips
`game_start_sub_transition()` — the #844 mask — because
`g_automated_event_stack_pos >= 0`. On the render-test warp (slot 15/16) the call
*is* outside a coroutine, so the mask is armed, but it self-completes to 0 in
0.15 s + 0.18 s and draws only while `sub_transition_alpha > 0.01`
(`src/draw_core.c:1153`), i.e. ~20 frames into a 200-frame loop whose dump is at
frame 120. So the overlay never stacked with the #844 mask on either path.

## Approach

**The wash is the outcome's colour, and it is the panel's own background.** The
reference draws the run-end panel's full-screen colour as the outermost layer of
the panel itself — `create_UIBox_generic_options()`'s ROOT box, `colour =
args.bg_colour` (`functions/UI_definitions.lua:6054`) — and the colour is the
outcome's:

| outcome | reference wash | source |
|---|---|---|
| GAME OVER | `G.C.RED` (`#FE5F55`) at alpha **0.8** | `create_UIBox_game_over()`, `functions/UI_definitions.lua:2856-2859` |
| YOU WIN | `G.C.GREEN` (`#4BC292`) at alpha 0.5, over a background already eased to `G.C.BLIND.won` (`#4F6367`) | `create_UIBox_win()`, `:2741-2744`; `ease_background_colour_blind()`, `functions/common_events.lua:342-343` |

So the port now does the same thing with the node it already has: the wash is the
endgame root's own backdrop node, coloured from the outcome, and the standalone
quad is deleted. `ui_tree_has_backdrop()` still keys on that node, so the shared
procedural dim stays suppressed — **one** full-screen layer with the panel above
it, which is the reference's structure, not a tint beneath a second dim.

**Which colour for the win, and why not the audit's "blue-ish" verbatim.** The
reference has two win colours, and they are not the same colour: the panel wash is
`G.C.GREEN` and the background ease is `G.C.BLIND.won` (`#4F6367`, a slate
blue-grey). The port has no background swap at the run-end substage — the panel is
a substage of INGAME, so `draw_stage_background()` keeps drawing the in-game
vortex — and it draws **one** wash over the still-visible board. That one layer
therefore has to carry the win's identity colour, and the issue names it: the
blue-ish tone. `G.C.BLIND.won` is that tone, it is literally the reference's
`won` colour (`globals.lua:390`, the `G.GAME.won` branch of
`ease_background_colour_blind`), and it is what the audit's "Balatro win uses a
blue tone" describes. The panel's `G.C.GREEN` is the alternative; it is recorded
under "What I did not establish" rather than silently dropped.

**One alpha for both, the reference's game-over alpha (0.8).** The alpha is
load-bearing, not cosmetic. At the reference's *win-wash* alpha (0.5) the wash
does not dominate the board it sits on, and the board under this panel is the
in-game felt (rgb(23,76,56), derived by inverting the pre-change composite). A
half-strength slate over that leaves green above blue and the win reads green-grey
— measured at rgb(75,107,100) on the first re-record — which is not the tone the
issue asks for and is not distinguishable enough from the felt. At 0.8 the slate
dominates and it reads blue-grey, rgb(79,105,104). Using the same alpha for both
outcomes also makes the rule one thing: the outcome picks the colour, nothing else.

## Tasks

- [x] Re-verify C3 against `github/main` before changing anything (colour half reproduces; stacking half is stale — evidence in Context)
- [x] Give the builder the outcome (`ui_build_endgame_panel(bool won)`) and set the wash on the root's own backdrop node
- [x] Delete the hardcoded `graphics_make_color(255, 0, 0, 128)` quad from `game_draw_end_game_info()`
- [x] Assert the win and loss washes differ, and that each is the expected colour, in the host suite
- [x] Re-record `won_end` and `lost_end` only, and verify each new anchor against a second capture
- [x] Update `docs/design/specs/game-over.md`, which documented the removed red quad
- [x] `make -C tests/unit run`, `make pre-merge-check`

## Verification

- [x] `make -C tests/unit run` — green, exit 0 (the new case included)
- [x] `make pre-merge-check` — exit 0
- [x] PSP build clean (`make -j8`, `EBOOT.PBP` packed, no new warnings)
- [x] `tests/unit/test_subpage_chrome` — new case `test_endgame_overlay_wash_by_outcome`
      asserts, on the tree the shipping builder produces, that the win and loss
      washes are different, that the loss is red-dominant and the win's blue channel
      exceeds its red, that the wash is not `OVERLAY_BACKDROP_COLOR` any more, and
      that `ui_tree_has_backdrop()` still suppresses the procedural dim (one layer)
- [x] Teeth: with `endgame_overlay_color()` reverted to one colour for both outcomes,
      the suite aborts at the first assertion (rc 134, "Assertion failed:
      endgame_overlay_color(true) != endgame_overlay_color(false)")
- [x] Goldens re-recorded and each verified against its own second capture:
      `RECORDED won_end (verified against its own anchor: 0 px over tolerance)`,
      `RECORDED lost_end (… 0 px over tolerance)`; `check_distinct.py` 25 screens,
      25 distinct frames
- [x] The change is confined to the surround. 480×272×4 frames, before → after:
      `won_end` 43,840 of 130,560 pixels changed (33.58%), **0 of 82,240 inside the
      modal panel**; `lost_end` 48,000 changed (36.76%), **0 inside the panel**
- [x] The two panels are now visibly different where they were identical. Surround at
      (60,140), before → after: `won_end` rgb(77,29,24) → rgb(79,103,103) (slate);
      `lost_end` rgb(77,29,24) → rgb(217,100,89) (Balatro red). The loss's new value
      is in the same family as the reference screenshot's game-over screen, which is
      62.9% `#d44839` = rgb(212,72,57) (GUIDB `80433`,
      `assets/originals/guidb/palette.json`)
- [x] `make golden-test GOLDEN_SCREENS="won_end:15 lost_end:16"` with a deployed
      runtime — `GOLDEN PASS` on both screens: the re-recorded frames reproduce
      against their own committed anchors, within tolerance
- [x] `make -C tests/unit check-golden-fixtures` — exit 0, all 25 screens' sha256 and
      previews agree, and each anchor is judged reachable from the line under test
      (check 8 also confirms the recorded build could have rendered these bytes)

## What I did not establish

- **Whether the reference's win screen should be green rather than blue-grey.** The
  reference's win *panel* wash is `G.C.GREEN` at 0.5, and the reference's win screen
  as a whole is that wash over the `G.C.BLIND.won` background — a teal, which is
  what the port would reproduce if it also swapped the endgame background. This
  change does not swap the background (that is a bigger change: the endgame is an
  INGAME substage, so it means teaching `draw_stage_background()` about the
  substage), so it carries the blue-grey half. A future change that wants the
  reference's exact teal should swap the background *and* use `G.C.GREEN` here.
- **Whether the audit's "blue-ish" was ever meant to be `G.C.BLIND.won`.** It is a
  characterisation in a 2026-08-06 audit, not a citation, and it fits `#4F6367`
  (hue 193°, slate blue-grey) far better than it fits `G.C.GREEN` (`#4BC292`, a
  green). That is the reading this change follows; the reference source, not the
  audit, is the evidence.
- **The reference's win-wash alpha (0.5) as the win's alpha.** Rejected for the
  reason in Approach — it does not read as the named tone over this board. The
  alpha used (0.8) is the reference's game-over wash alpha, so it is reference
  arithmetic even though it is not the win panel's own number.
- **The loss in endless mode.** `create_UIBox_game_over()` picks `G.C.BLUE` rather
  than `G.C.RED` when `G.GAME.round_resets.ante > G.GAME.win_ante`
  (`functions/UI_definitions.lua:2856`) — a loss *after* a win. The port has one
  loss colour, so an endless loss is still red here. Reproducing that branch needs
  the endless state the port does not track at the panel.

## Context sync

- [x] Yes — updated `docs/design/specs/game-over.md`: its §1 layout, §4 "Colors"
  table and §5 transitions all described the removed red quad ("Solid bright red
  overlay (`0xFFFF0000` @ ~50%)", "the endgame layer's solid red backdrop"). That
  document is the screen's spec, so leaving it would have re-created the second,
  contradicting description AGENTS.md warns about.
- [x] `src/ui.h` — the builder's parameter is the outcome now, not the endless
  button (the two coincide: the endless row is only on the win panel).

## Notes

- The wash is set by the **builder**, not per-frame by the draw. Both entry points
  into the run-end panel (`automated_event_goto_won_end` / `_lost_end`) call
  `ui_screen_invalidate(UI_SCREEN_ENDGAME)` before the substage write, so the tree
  — and therefore the wash — is rebuilt for each outcome. `cur_endgame()` covers
  both substages, so without that invalidate a reused tree would keep the previous
  outcome's wash; the invalidate is the thing to keep an eye on if a future path
  reaches the panel another way.
- `game_draw_end_game_info()` still sets the title text and colour per frame; only
  the wash moved to the builder. The two agree because both derive from the same
  outcome (the title from which wrapper was called, the wash from the builder's
  parameter, which `build_endgame_scene()` computes from the same stage/substage
  predicate).
- `tests/unit/test_subpage_chrome.c` now `#include`s `src/screen/endgame.c`
  textually, and `tests/unit/Makefile` lists it as a prerequisite. That file now
  needs `src/ui/ui_def.c` in its link set (`ui_button_standard`, reached by
  `ui_create_subpage_action_button_color()`), which the test did not call before.
- `game_draw_end_game_info()` no longer calls `graphics_draw_solid_quad()` at all.
  The unused-in-this-path symbol stays because other screens use it.

## See Also

- [[docs/audit/COMPONENTS-643|Component Library Audit — #643]] — finding C3, whose
  colour half this fixes and whose stacking half CHG-1490 had already fixed
- [[docs/changes/CHG-1490-settings-backdrop|CHG-1490]] — the double-backdrop fix
  that made `ui_tree_has_backdrop()` ask whether the node can actually paint
- [[docs/design/specs/game-over|Screen: Game Over]] — the spec updated here
- [[docs/design/component-library|Component Library]] §4 — the standard backdrop
  this screen deliberately does not use
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
