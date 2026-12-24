---
type: doc
status: done
area: gameplay
tags: [save, resume, layout]
---

# Plan: #2937 — resume restores owned card draw positions

**Current** — the plan being implemented for #2937.
**Issue:** [#2937](https://github.com/scotthawes/PSP-latro/issues/2937)

## Fault

Resuming a saved run rebuilds the semantic state in `game_load_run()` but leaves restored
visual objects uninitialised or unpositioned:

- Jokers are loaded with `memset(j, 0, sizeof(*j))` and never get
  `game_init_draw_object()`; `draw.alpha`, `draw.scale` and `draw.x/y` stay zero. The
  resume path skips `game_set_joker_position()`, so jokers draw invisible at (0, 0) and
  their animations/actions target off-screen coordinates.
- Consumables are written into a possibly stale `ConsumableItem` without clearing it or
  initialising the right draw object (`planet.draw`, `tarot.draw` or `spectral.draw`), and
  the resume path never snaps them to the consumable tray. `game_set_initial_final_consumable_position()`
  also picks `tarot.draw` for spectral cards, though `ConsumableItem` stores them as separate
  members — a spectral consumable's real draw object stays zeroed.
- Loaded deck cards get `game_init_draw_object()` but their positions are only established
  when drawn into the hand, which is correct; the visible resume breakage is owned items
  (jokers/consumables) plus restored shop/booster entries that rely on later layout calls.
- A stable checkpoint has no live hand/played row, but the current deck is normally the
  full-deck copy (read by the HUD deck counter and deck-size jokers); resume must rebuild it
  from the loaded full deck rather than zero it.

## Fix

1. In `game_load_run()`:
   - initialise each restored joker's `draw` with `game_init_draw_object()`.
   - clear each restored consumable slot and initialise its type-specific draw object.
2. Add a restore layout helper in `game_items.c` (declared in `game_api.h`) that snaps all
   owned jokers and consumables to their tray slots (`x = initial = final`, `y = ...`, angle
   0; the draw init sets `alpha = scale = 1`). Use a single helper to resolve a consumable's
   draw object (`planet` / `spectral` / `tarot`) in
   `game_set_initial_final_consumable_position()` and the new snap function, fixing the
   spectral draw-pointer bug.
3. Call the restore layout helper from `game_continue_saved_run()` after
   `game_go_to_stage()` restores the checkpoint stage.
4. Keep shop-item / booster-item positioning on their existing stage-entry / screen-build
   paths; assert those in the regression test through the restored stage path.

## Seams under test

- `test_save_load` host suite: save a run with jokers, tarot/planet/spectral consumables and
  deck cards; wipe `g_game_state`; call `game_continue_saved_run()`; assert every restored
  joker and consumable has `alpha == 1`, `scale == 1`, and positions at its tray slot for
  its restored stage, and that spectral draws use `spectral.draw`.
- Mutation check: break the snap (leave positions zeroed / restore only jokers) and the test
  fails.

## Verification

- `make -C tests/unit test_save_load` and `./tests/unit/test_save_load` green; the new
  `test_resume_restores_owned_card_layout` covers both restored BLINDS and SHOP checkpoints.
- Mutation checks: removing the joker `game_init_draw_object()` call aborts on
  `d->alpha == 1.0f`; removing `game_restore_run_layout()` aborts on the tray x assertion;
  resolving `ITEM_TYPE_SPECTRAL` to `tarot.draw` aborts the layout assertions; restored tree
  exits 0.
- `make -C tests/unit check-test-targets` and `make edit-gate --base origin/main` green.
- Review fix: current_deck is rebuilt from full_deck on load (the HUD deck counter and
  deck-size jokers read it), and the test asserts the restored deck pointers.
- Boot/resume smoke via PPSSPP or hardware when available; no PSPLink.
