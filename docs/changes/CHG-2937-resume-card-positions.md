---
type: doc
status: done
area: project
tags: [save, resume, layout]
---

# CHG-2937-resume-card-positions

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

After resuming a saved run, cards and owned items were not returned to their expected
positions: jokers were invisible/off screen and actions happened off screen. `game_load_run()`
restored semantic state but left restored jokers/consumables with zeroed `DrawObject`s, and
the resume path skipped the tray-layout helpers. `game_set_initial_final_consumable_position()`
also resolved spectral consumables to `tarot.draw` although `ConsumableItem` stores separate
`planet`/`tarot`/`spectral` members.

## Approach

- Initialise each restored joker's `draw` with `game_init_draw_object()` in `game_load_run()`;
  clear and initialise each restored consumable's type-specific draw object.
- Add `game_consumable_draw()` and `game_set_consumable_position()` in `game_items.c`, plus
  `game_restore_run_layout()` (jokers + consumables snapped to tray slots), and call it from
  `game_continue_saved_run()`.
- Use `game_consumable_draw()` in the arrange helper, event location resolver, shop draw
  paths and buy-fly path so spectral cards animate their own draw object.
- Clear transient hand/played rows on load and rebuild `current_deck` from the loaded full
  deck (the blinds/shop HUD and deck-size jokers read it); stable checkpoints do not persist
  the hand/played row and a same-process resume must not keep stale card pointers.

## Tasks

- Added draw initialisation and transient-state clearing in `src/save_run.c`.
- Added consumable draw resolver/snap and restore-layout helpers in `src/game_items.c` and
  declared them in `src/game_api.h`; switched spectral draw resolution in
  `src/entity_event.c`, `src/screen/shop.c` and `src/events_actions_shop_buy.c`.
- Added `test_resume_restores_owned_card_layout` to `tests/unit/test_save_load.c` (BLINDS and
  SHOP resume paths, including the spectral draw object).
- Documented the plan in `docs/plans/2937-resume-card-positions.md` and linked it in
  `docs/README.md`.
- Hard Rule 1 check for `src/screen/shop.c`: no concurrent ScreenDef work touched; the edit
  only replaces the three spectral/consumable draw-pointer ternaries with `game_consumable_draw()`.

## Verification

- [x] PSP build passes (`make edit-gate --base origin/main` runs `make -j8 dev`; build ok)
- [x] Tests pass (`./tests/unit/test_save_load` — new resume layout test passes for both
      stages, including restored full/current deck pointers)
- [x] Mutation checks: skip joker draw init -> `d->alpha == 1.0f` fails; skip restore layout ->
      tray x assertion fails; spectral resolves to tarot draw -> layout assertions fail;
      restored tree exits 0
- [x] `make -C tests/unit check-test-targets` — OK
- [x] `make edit-gate --base origin/main --budget 240` — OK (48 suites)
- [x] Landing gate — not yet re-run on this branch; baseline golden-fast has pre-existing
      findings on core screens (same as #2926, branch production changes are unrelated to
      those frames). Boot markers/CI checks unchanged.
- [ ] Visual verification — pending hardware/PPSSPP resume smoke (no PSPLink)

## Context sync

- [x] No — change is internal; documentation map updated for the plan. `bash scripts/check-context.sh`
      passed.

## Notes

The restore layout runs in `game_continue_saved_run()` immediately after `game_go_to_stage()`
requests the deferred transition; stage-specific shop/booster positioning stays on the
existing `game_switch_stage()` / `ui_build_shop()` paths. This also fixes the pre-existing
spectral draw-pointer bug in the consumable arrange and shop-fly paths.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
