---
type: change
status: archived
area: ui
tags: [chg, layer,screens]
created: |
---

# CHG-1630-layer-screens

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1334 gave screen construction and lifetime one owner: `src/ui/ui_screen.c`, a table in which each
screen declares one `is_current()` predicate and one idempotent builder, reconciled once per frame
from the update phase (`ui_screen_route()` out of `game_update()`). It landed as PR #1622 / merge
`81033bdf` with 15 screens registered — five scenes by `stage`, ten panels by `sub_stage` and/or a
pushed overlay — and it deliberately left the *layer* screens out, because they are selected by
`screen_layer` and by a flag rather than by a stage of their own. #1334 stayed open on exactly that:
its criteria ("one owner", "destroy sites owned by the lifecycle") held for the 15 and not for the
rest.

The old shape was not merely untidy. Each of the five built its tree inside the function that drew
it, behind an ad-hoc `if (!g_*_root)`, and nothing destroyed most of them when the layer closed:
`g_pause_root`, `g_runinfo_root` and `g_booster_root` were only ever destroyed by their own builder
on the *next* open, so a player who paused once held that tree's pool slots for the rest of the
session. `ui_cashout_draw()` was the extreme case — it destroyed and rebuilt the whole panel, in-game
sidebar included, on every frame it was drawn.

## Approach

Five rows in the router's table, one predicate and one builder each. The **draw** dispatch did not
move: `draw_core.c`'s `LAYER_*` checks and `screen/ingame.c`'s sub-stage switch still decide what is
drawn and in what order (the order between chrome and panel is load-bearing). This change owns
lifetime only.

| Screen | `is_current()` | `build()` |
|---|---|---|
| pause overlay | `sub_stage == GAME_SUBSTAGE_PAUSE_OVERLAY` | `ui_build_pause_overlay()` (existed) |
| run info | `sub_stage == GAME_SUBSTAGE_RUN_INFO` | `ui_build_run_info()` (existed) |
| booster pack | stage SHOP + `GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND` | `ui_build_booster_open()` (existed) |
| cash-out | INGAME + `GAME_SUBSTAGE_INGAME_WON` | `ui_build_cashout()` (extracted from `ui_cashout_draw()`) |
| scoring overlay | `g_game_state.hand_score_display.active` | `ui_build_scoring_overlay()` (extracted from `ui_scoring_draw()`) |

### Three predicates are not the `(stage, sub_stage)` pair the follow-up card proposed

Each difference is a fact the draw path already encoded, and each would have been a blank frame or a
tree nothing draws if the card's sketch had been followed literally:

- **Pause and run info are selected by the sub_stage alone.** START pauses from INGAME, BLINDS and
  SHOP (`game_input_update_pause_trigger`), and SELECT opens run info from those same three
  (`game_input_run_info_trigger`) plus the blind screen's own SELECT handler
  (`game_input_update_blind`); `draw_core.c` draws both on their layer whatever the stage is. A
  `stage_sub_is(GAME_STAGE_INGAME, …)` predicate would have described a screen state the draw path
  never uses, and with the draw-path build removed the layer would have rendered nothing from blinds
  and shop. Registering them forced the same correction on
  `cur_settings`: the pause overlay's nested Settings view is reachable from all three stages, so its
  predicate is now the sub_stage alone. A scripted A/B (shop → START → Settings, `PSP_LATRO_QA_INPUT`)
  gives a byte-identical frame with and without the change, so this half is a **consistency fix** —
  the router now selects the view the draw path actually draws — and not a fix with a visible
  symptom; the earlier draft called it a live bug and that claim is withdrawn (see Verification).
- **The booster tree belongs to `BOOSTER_NO_HAND` alone.** `BOOSTER_HAND` is the arcana/spectral
  flow: `screen/shop.c` draws that pack over the player's hand with the legacy
  `game_draw_booster_hand()` / `game_draw_booster_items()` calls and never touches `g_booster_root`.
  Registering both substages would have built a pack panel that nothing draws.
- **The scoring overlay is selected by a flag**, set and cleared inside one scoring coroutine
  (`events_score.c`) that runs on `LAYER_GAME` — the layer `draw_core.c` draws it on.

### The cash-out tree is built once, and its rows are re-evaluated per frame

`ui_cashout_draw()` rebuilt its tree every frame, and the panel's conditional rows leaned on that:
their `post_build` callbacks (`pb_visible_when_gt0`, `pb_discards_visible`) run once, inside
`ui_build_from_def`, so "evaluated every frame" was a property of *rebuilding* every frame and not
of the callbacks. Moving the build to the router would have frozen the rows at what the build frame
saw — and the build frame is `CASHOUT_RISE`'s transition, i.e. *before* the values exist:
`cash_out_value` is 0 and `cash_out_jokers` is -1 until the auto-event stages that follow it
(`CASHOUT_BLIND_MONEY`, `CASHOUT_RENTAL`, …) fill them in over the next second.
`cashout_apply_conditional_rows()` re-applies those two callbacks per frame, before the layout that
acts on them, which is the behaviour the per-frame rebuild was providing. The ref-format labels
(`Blind: $N`, `TOTAL: $N`, …) needed no such help — `ui_resolve_text()` re-reads `ref_ptr` on every
draw, so they were already per-frame.

### Deck info is not a screen

`src/draw_deck_info.c` draws procedurally and owns no `UINode` tree, so there is nothing for the
router to construct or destroy. Registering it would mean inventing a root — a fourth selection
mechanism for a screen that needs one to do nothing — so it stays out of the table, and both
`docs/architecture/screen-lifecycle.md` and `src/ui/ui_screen.h` now record the decision instead of
leaving the omission to be rediscovered.

## Tasks

- [x] Five rows in the router's table (`src/ui/ui_screen.c`, `src/ui/ui_screen.h`): predicates,
      builders, enum entries
- [x] `ui_build_cashout()` / `ui_build_scoring_overlay()` extracted; `g_cashout_root` de-static'd
      and declared in `src/ui.h`
- [x] The build calls removed from `game_draw_pause_overlay()` (`src/screen/pause.c`),
      `game_draw_run_info()` (`src/screen/runinfo.c`), `game_draw_shop()`'s booster case
      (`src/screen/shop.c`), `ui_cashout_draw()` and `ui_scoring_draw()`
- [x] `cur_settings` no longer tests for `GAME_STAGE_INGAME` on the pause side
- [x] `src/events_score.c`'s `ui_tree_destroy(&g_endgame_root)` → `ui_screen_invalidate()`; the last
      two in-builder `ui_tree_destroy(&g_*_root)` resets (settings, challenges) use the
      `ui_destroy()` idiom every other builder uses, so no destroy site for a registered screen is
      left in `src/`
- [x] `tests/unit/test_ui_screen_router.c` — 7 new checks (23 total); `tests/unit/test_game_state.c`
      updated for the scoring overlay's builder
- [x] `docs/architecture/screen-lifecycle.md` — the layer table, the deck-info decision, and the
      golden coverage the layers do not have
- [x] `docs/changes/CHG-1334-screen-lifecycle.md` — its verification line named one golden capture;
      all three are now recorded (the documentation nit the follow-up card carried)

## Verification

- [x] `make test` — every suite passes, the extended `test_ui_screen_router` (23 checks) included
- [x] `make EBOOT.PBP` (unity build) and `make check-dev-build` (CI's per-file build)
- [x] `grep -rn 'ui_tree_destroy(&g_' src/` — no destroy site for a registered screen remains: the two
      left are `ui_def.c`'s debug diff panel (`g_diff_root`, not a screen) and the router's own
      `destroy_screen()`
- [x] `bash scripts/check-chg-record.sh`, `python3 scripts/check-doc-index.py`,
      `tests/unit/check_test_targets.sh`, `check-context.sh`, `git clang-format --diff` — pass
- [x] PPSSPP golden `cashout:7` against the committed anchor, re-run on the merged tree (which now
      carries #1621's TOTAL tween): **within tolerance** — 1 of 130560 pixels over the per-pixel
      budget (8e-06 against the 0.005 ratio budget), max channel diff 228 on that one pixel, mean
      absolute channel diff 0.0004; `check_distinct.py` still reports 9 distinct frames. The cash-out
      panel is the one migrated layer the golden gate can drive (`RENDER_TEST_SCREEN=7`, #1604), and
      it passes with its tree built once by the router, its conditional rows re-applied per frame and
      its TOTAL counting up through #1621's float. The captured frame was compared with the committed
      preview by eye: same panel, same rows. (An earlier draft of this record said "0 of 130560 —
      byte-identical"; the measured number on the merged tree is one pixel, the kind of residue a
      rebuilt version label leaves.) The harness needed a second boot: another session's golden run
      calls `scripts/close-ppsspp.sh`, which pkills every PPSSPP on the host, and the first attempt
      was killed "during boot".
- [x] **The migrated layers driven under the emulator.** `make ... PSP_LATRO_QA_INPUT=1
      RENDER_TEST_SCREEN=3` boots to the shop with the PSP-288 driver compiled in, so a `qa_script.txt`
      of START/SELECT presses reaches the layer screens the golden set cannot:
  - the pause overlay opens **from the shop** (`[QA_STAGE] stage=3 (SHOP) sub_stage=12 layer=4`) and
    draws its panel over the dimmed shop. Registering it is what forced the predicate to be the
    sub_stage alone: `draw_core.c` draws `LAYER_PAUSE` whatever the stage is, so a predicate that
    also named INGAME would describe a screen state the draw path does not use; the same reasoning
    moves `cur_settings` off `GAME_STAGE_INGAME`;
  - its nested Settings view opens from the shop and draws the settings list (Game/Video/Graphics/
    Audio tabs, Game Speed … Reduced Motion) over the paused game;
  - run info opens from the shop (`sub_stage=11 layer=6`).
  Each of those three captures is **byte-identical** (0 of 130560 pixels differ) to the same scripted
  run against an EBOOT built from `github/main` — so the change is frame-neutral on every layer the
  emulator can reach, and none of the three is a wording-only claim.
- [x] **Not driven: the booster pack and the scoring overlay.** Both need a live round (buy a pack,
  play a hand) and the `RENDER_TEST` INGAME boot blocks the input path — every injected press there
  (START, d-pad, CROSS) leaves the frame unchanged, so the harness cannot reach either. What is
  verified for those two is the lifecycle (the router test) and that their draw paths no longer build
  (grep + build). No visual claim is made about them.
- [x] **Observed while driving, pre-existing, not touched: run info draws an empty panel.** The capture
  above shows the standard procedural panel with no rows, because `ui_build_run_info()` never attaches
  its `modal` to `g_runinfo_root` (there is no `ui_add_child(g_runinfo_root, modal)` in
  `src/screen/runinfo.c`, on `main` either), so the labels hang off a node no tree reaches and
  `ui_create_subpage_draw()` falls back to its own 440×250 panel. The frame is byte-identical to
  `github/main`'s, so this change neither causes nor fixes it; it is carded separately (t_682765fd)
  rather than fixed here.

## Context sync

- [x] Yes — updated:
  - [x] `docs/architecture/screen-lifecycle.md` (the layer table, "What is not a screen", the
        verification section)
  - [x] `src/ui.h` — the new root/builder declarations, with why they are no longer file-static
  - [x] `src/ui/ui_screen.h` — the deck-info-not-a-screen decision, next to the enum it does not have
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Why run info is not `stage_sub_is(GAME_STAGE_INGAME, RUN_INFO)`.** The follow-up card proposed
that pair, and it is wrong in a way that would have shipped as a blank panel: `SELECT` in blind
select calls `game_go_to_stage(g_game_state.stage_state.stage, GAME_SUBSTAGE_RUN_INFO)` — the
*current* stage — and `draw_core.c` draws `LAYER_RUN_INFO` regardless of stage. The predicate is the
sub_stage; the stage is not part of the question.

**The leak the old shape left.** `g_pause_root`, `g_runinfo_root` and `g_booster_root` had no
destroy path at all outside their own builders, so each stayed alive after its layer closed until the
screen was opened again. The router's "destroy every built screen whose `is_current()` is false"
closes that, and the router test pins it for each of the three.

**An adjacent finding, not touched.** `ui_anim_update()` and `ui_draw_debug_overlay()`
(`src/ui/ui.c`, `src/ui/ui_builders.c`) walk a hand-written `struct UINode *roots[] = {g_menu_root,
…}` list with `for (int r = 0; roots[r]; r++)` while also testing `if (!roots[r]->visible)` inside
the body — a NULL entry terminates the walk instead of being skipped, so only the entries before the
first unbuilt root are ever ticked. This change does not touch those lists (fixing them changes which
trees get spring-ticked, i.e. a visual change well outside a lifetime refactor), but it makes the
roots NULL more predictably, which is worth knowing when that list is next looked at.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
