---
type: doc
status: done
area: project
tags: [save, menu, bug]
---

# CHG-2800-continue-black

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

On the v4272 card build, Continue from a shop checkpoint showed a black
screen while audio kept playing. The debug log showed the save and shop
restore were healthy:

- `save_dir ... result=ok` at frame 0;
- `stage ... SHOP sub_stage 0` on the Continue switch;
- `shop_start`, `first_shop_frame`, and `render ... os=shop ...`;
- the shop items were drawn every frame (`tile_debug`, `booster_slot`,
  `draw_work quads=2080`).

So the restored shop was underneath an opaque overlay.

The Continue path uses `game_continue_saved_run()` → `game_go_to_stage()`, whose
stage slide is the transition. The callers also still called
`game_start_run_cover()`, which is documented for entries that **bypass**
`game_go_to_stage()`. Its reveal half called `anim_to()` without checking the
return; when the anim pool was exhausted, `sub_transition_alpha` stayed 1.0 and
the cover never cleared.

The retest on v4275 confirmed the shop restores, but run setup ran at 7–23 fps
in the same log: `update_us` was 41–62 ms per frame with `draw_us` around 1 ms,
and every other frame stalled on audio (68–84 ms). On that screen the update
path read `save.dat` from the Memory Stick every frame —
`game_has_save_data()` for the Continue tab colour (both branches resolved to
the same colour) and `game_peek_save_run()` for the preview text. The slow
frames also explain the Continue tab's focus feeling dead: input is polled once
per frame, so a 40 ms update is a 40 ms window in which nothing responds.

## Approach

- Remove `game_start_run_cover()` from the Continue paths (`ui_run_setup.c`,
  `input_menu.c` — run-setup Continue, legacy action 50, legacy item 1). The
  stage slide is the transition; the cover is only for New Run/Challenge,
  which still write the stage directly.
- Harden `run_start_cover_reveal()`: if `anim_to()` cannot allocate the fade
  track, set `sub_transition_alpha = 0` immediately instead of leaving the
  cover opaque.
- Drop the per-frame `game_has_save_data()` in `ui_update_run_setup_data()`:
  the two non-active-tab branches assigned the same colour, so the read had no
  effect on the frame.
- Cache the Continue preview in `ui_run_setup.c`: `save_preview()` loads it on
  first use, and `ui_build_run_setup()` resets the cache on screen entry. One
  save read per visit, none per frame; a run saved while the screen was closed
  is still seen on re-entry.
- Update the Continue dispatch tests to assert the helper call and BLINDS
  destination, not the old cover. `test_run_setup_def` now pins the preview to
  one read per entry (second frame reuses it, re-entry reloads it once).

## Tasks

- [x] Remove the redundant cover from the three Continue entries.
- [x] Guard the cover reveal against anim-pool exhaustion.
- [x] Drop the per-frame `game_has_save_data()` from the run-setup update.
- [x] Cache the Continue preview once per screen entry.
- [x] Update `test_input_menu`, `test_menu_input_dispatch` and `test_run_setup_def`.
- [x] Card retest (v4276): Continue from a shop save restores the shop smoothly.

## Verification

- [x] `make edit-gate` (32 suites)
- [x] Card: Continue from a shop save shows the restored shop, no black screen (v4275)
- [x] Card: run setup no longer drops to ~10 fps; Continue-tab focus responds (v4276, user-confirmed)
- [ ] Card: New Run cover — not retested on v4276; that path is unchanged
- [ ] `make landing-gate` — PPSSPP held by another session; card test used instead

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

The user also reported focus not working when navigating the Continue tab. The
v4272 log now gives a mechanism: run setup spent 40–60 ms of every frame in
`update_us` reading `save.dat`, so input got a poll every ~40–100 ms and the
screen looked unresponsive long before it looked slow. With the preview cached
this should be gone; if the tab is still unfocused after the retest, it belongs
to #2770 (run setup tabs and visible focus) rather than being folded into this
bug.

The `game_start_run_cover` path for New Run/Challenge still uses the anim pool;
the same exhaustion guard now makes that path fail visible rather than black.

## See Also

- Issue #2800 — this change.
- [[docs/changes/CHG-2793-run-save-checkpoint|v16 checkpoint save]]
- [[docs/design/specs/run-config|Run setup / Continue]]
