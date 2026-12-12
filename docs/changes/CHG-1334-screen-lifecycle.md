---
type: change
status: archived
area: ui
tags: [chg, screen,lifecycle]
created: |
---

# CHG-1334-screen-lifecycle

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1334 (audit finding U5 of `docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`) recorded that there was
no owner of "this screen's node tree exists". Each screen built its tree from inside the function
that drew it, behind an ad-hoc `if (!g_*_root)`, and destruction was smeared over 34
`ui_tree_destroy()` sites across 14 files. Three mechanisms selected what was on screen — `stage`,
`sub_stage` (114 assignment sites) and the `g_active_overlay` / `OVERLAY_*` stack — and nothing
reconciled them.

Measured on the branch base (`github/main` at `7faaf672`, 2026-09-19), by grep against `src/`:

| Measurement | Count |
|---|---|
| `if (!g_*_root)` guards in `src/` (lazy builds and NULL guards together) | 33 |
| of those, a build call in a draw/update path — the sites this change removes | 11 |
| `ui_tree_destroy()` call sites | 34, in 14 files |
| Screen roots only their own module could see (file-static) | 2 — `g_panel_root`, `g_challenges_panel` |

Two consequences were live, not theoretical. Allocation happened in the draw phase — the same
phase in which the 384-slot `UINode` pool reports exhaustion (`src/ui/ui_pool.c`) — so a screen
rebuilt at a bad moment was a crash path rather than a degraded frame. And because the draw path
also *repaired* state (a stale-overlay guard and a "both paths draw on the same frame" flicker
guard in `game_draw_menu()`, a `static int last_substage` reset in `game_draw_stats()`), the
lifecycle was nobody's responsibility and everybody's patch.

## Approach

1. **One owner: `src/ui/ui_screen.c` (+ `src/ui/ui_screen.h`).** A screen declares a predicate
   (`is_current()` — does the game state ask for me right now?) and an idempotent builder. The
   router's table holds 15 screens: five scenes (`stage`), ten panels (`sub_stage` and/or a pushed
   overlay).
2. **One lifetime, in the update phase.** `ui_screen_route()` runs once per frame from
   `game_update()` in `src/game_loop.c` — after input, before the frame is drawn — and performs a
   single reconcile: destroy screens that stopped being current, reconcile the overlay against its
   panel, then build current screens that are missing. Destroy always precedes build within a pass,
   so the pool never holds the outgoing and the incoming tree at once; a frame that changes nothing
   allocates and frees nothing.
3. **The overlay stops being a fourth mechanism.** `ui_show_overlay()` is still the push and
   `ui_hide_overlay()` the pop; what is new is the invariant the router enforces in step 2: an
   overlay may only stay active while the panel screen it belongs to is current
   (`panel_for_overlay()`). That subsumes both hand-written guards and fixes the case they were
   written for — a stale overlay after a debug warp, and both draw paths running on one frame.
4. **Three selections that are genuinely not a single `stage`/`sub_stage` test are written out, not
   smoothed over:** the endgame panel is a stage (`GAME_OVER`/`YOU_WIN`) *and* a layer over the
   round (INGAME + `WON_END`/`LOST_END`, drawn from `src/screen/ingame.c`); the pause overlay's
   nested Settings view is the settings screen selected by a flag (`g_pause_show_settings`) rather
   than a sub_stage; the collection's three sub_stages are one screen whose *content* is rebuilt by
   `ui_update_collection()` because the container outlives the view.
5. **Draw functions no longer build and callers no longer destroy.** Each migrated draw path opens
   with `if (!root) return;`; the 25 root destroys that belonged to a registered screen became
   `ui_screen_invalidate(UI_SCREEN_X)`, and `game_restart_game()`'s hand-listed seven-tree teardown
   became `ui_screen_release_inactive()` — deliberately *not* "destroy everything", because that
   function runs from inside a node's `on_activate` callback and destroying the tree the callback
   is executing out of is a use-after-free in the input dispatcher.
6. **Screens that build in draw were given named builders** rather than a new code path:
   `ui_build_settings_screen()` (extracted from `ui_settings_draw()`'s inline build),
   `ui_build_challenges()`, `ui_build_stats_screen()` (was `ui_build_stats_legacy`),
   `ui_build_credits_screen()` (was `ui_build_credits_legacy`). `ui_build_settings()` — the dead
   overlay-parent variant of the same 40 lines — is left alone and still has no caller.
7. **`docs/architecture/screen-lifecycle.md`** is the reference for the mechanism, including the
   layer screens not yet in the table (cash-out, pause, run info, booster, deck info, scoring —
   selected by `screen_layer`), so the remaining work is one predicate and one builder each rather
   than a rediscovery.

## Tasks

- [x] `src/ui/ui_screen.c` / `.h`: the router, its 15-screen table, and the diagnostics
- [x] `ui_screen_route()` wired into `game_update()` (`src/game_loop.c`), before the frame's draw
- [x] The build calls removed from the migrated screens' draw paths (menu, options, settings,
      run setup, high scores, challenges, stats, credits, blinds, ingame HUD, shop, endgame)
- [x] Destroy sites for registered screens converted to `ui_screen_invalidate()` /
      `ui_screen_release_inactive()`
- [x] `g_panel_root`, `g_challenges_panel` de-static'd; every screen root now declared in `src/ui.h`
- [x] `tests/unit/test_ui_screen_router.c` — the real router, stubbed builders, 16 checks
- [x] `docs/architecture/screen-lifecycle.md` + its row in `docs/README.md`

## Verification

- [x] `make EBOOT.PBP` — unity build clean
- [x] `make dev` — the per-file build (`-DDEV_PERFILE_TU`), i.e. every modified file compiles as its
      own translation unit, `build/dev/src/ui/ui_screen.o` included
- [x] `make test` — all suites pass, the new `test_ui_screen_router` included (80 suites wired)
- [x] `python3 scripts/check-doc-index.py` — clean, 91 documents reachable
- [x] `bash tests/unit/check_test_targets.sh tests/unit/Makefile`, `check_main_c_protection.sh`,
      `check-conflict-markers.sh`, `check-context.sh` — each pass
- [x] PPSSPP golden captures, three screens against their committed anchors — `run_setup:5`
      **byte-identical** (0 of 130560 pixels over tolerance, max channel diff 0); `settings:6` 10 of
      130560 over tolerance (7.7e-05 against a 0.005 budget, max channel diff 34); `menu:0` 20 of
      130560 (1.5e-04, max channel diff 74 — the version label and the compile-time
      `__DATE__`/`__TIME__` stamp, which move on every rebuild). All three **within tolerance**: each
      still renders the same frame with its tree built by the router. The other goldens were not
      captured on this branch.

## Context sync

- [x] Yes — updated:
  - [x] `docs/architecture/screen-lifecycle.md` (new)
  - [x] `docs/README.md` — row under "Current → UI system"
  - [x] `src/ui.h` — the new root declarations state why they are no longer file-static
  - [x] Stale comments the change falsified: `src/debug_warp.c`'s "the tree is rebuilt during
      game_draw_menu()" note is left as-is (it names the behaviour #1334 replaced, and the debug
      warp still calls `ui_build_main_menu()` directly — the router now makes that call
      unnecessary but not wrong)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Why the router reconciles per frame instead of at each transition.** Dozens of sites write
`g_game_state.stage_state.sub_stage` directly (input handlers, coroutines, the pause overlay). An
explicit `ui_screen_enter()` call at each of them would have had exactly the failure mode #1334
describes: a site that forgets. Recomputing "which screen does the state ask for" once per frame
makes every one of those writes correct by construction, and costs two comparisons per screen on a
frame that changes nothing.

**What the split of responsibility buys, concretely.** `game_draw_stats()` used to hold a
`static int last_substage` whose only job was to notice that the stats tree had survived
`game_return_to_main_menu`. That static is gone: the router destroys the stats tree when the
screen stops being current, so re-entry rebuilds from `g_stats_view = 0` because that is what
`ui_build_stats_screen()` does. One mechanism, one place to be wrong.

**The endgame panel is why the table takes a predicate, not a `stage` column.** It is drawn from
two different places for two different selections — `draw_core.c`'s stage switch and `ingame.c`'s
sub-stage switch — over one root. A `(stage, sub_stage)` key would have needed the two cases
enumerated in the router anyway; a predicate states the fact once.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
