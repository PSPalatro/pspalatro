---
type: issue
status: open
area: ui-core
tags: [issue, research, ui-core, wayfinder]
date: 2026-10-16
---

# #2377 — UI-core state survey on main

**Reference** — wayfinder research findings for issue #2377, surveyed against
`github/main` at `9e248178` (2026-10-16). Facts only; no ordering recommendation.

## Q1 — Screen roots: file-scoped globals vs router-slot migrated

Source: the router table `src/ui/ui_screen.c:97-120` plus `g_*_root` declarations
(`src/ui.h:393-454`, definitions in `src/screen/*.c` / `src/ui/*.c`).

Of 20 screens in `g_screens`:

- **Router-slot migrated: 1** — `UI_SCREEN_CREDITS` is the only row whose root is
  `&g_screen_roots[UI_SCREEN_CREDITS]` (`ui_screen.c:112`). Its builder goes
  through `ui_screen_root()` / `ui_screen_set_root()` (`src/screen/credits.c:25-32`,
  read back at `:83`). Landed via the screen-root seam (#2366, merge `50d56799`).
- **File-scoped globals: 16** — every other dedicated-root row still points at a
  module-global: `g_menu_root`, `g_blind_root`, `g_run_root`, `g_shop_root`,
  `g_endgame_root`, `g_options_root`, `g_panel_root` (settings),
  `g_run_setup_root`, `g_high_scores_root`, `g_challenges_panel`, `g_stats_root`,
  `g_pause_root`, `g_runinfo_root`, `g_booster_root`, `g_cashout_root`,
  `g_scoring_root`. `g_overlay_root` (shared container, `src/ui/ui.c:1301`) is
  separate from these.
- **Overlay-backed, NULL root: 3** — collection / profile / language carry
  `NULL` roots with `OVERLAY_COLLECTION` / `OVERLAY_PROFILE` / `OVERLAY_LANGUAGE`
  (`ui_screen.c:113-115`); their content lives on the shared `g_overlay_root`.

Stale pointer: `src/main.c:699-702` still comments that `game_draw_credits()`
"builds its own root" — `game_draw_credits()` (`src/screen/credits.c:82-88`) is
draw-only since #1334; the router builds.

## Q2 — Builder fan-in (`ui_add_child` + `ui_create`-family call sites per module)

Counted per file on the same revision (`ui_add_child(` plus
`ui_create|ui_label|ui_button|ui_spacer|ui_hbox|ui_vbox|ui_zstack|ui_panel|`
`ui_container|ui_overlay_builder|ui_create_overlay_backdrop|`
`ui_create_subpage_*|ui_build_from_def|ui_build_sidebar`):

| Total | Module | add | make |
|---|---|---|---|
| 144 | `src/ui/ui_builders.c` (collection/profile/language + debug overlay) | 67 | 77 |
| 127 | `src/screen/stats.c` | 67 | 60 |
| 82 | `src/ui/sidebar.c` (shared sidebar, not a screen) | 41 | 41 |
| 71 | `src/screen/shop.c` | 34 | 37 |
| 46 | `src/ui/ui_settings.c` | 21 | 25 |
| 44 | `src/screen/ingame.c` | 21 | 23 |
| 41 | `src/screen/endgame.c` | 21 | 20 |
| 39 | `src/screen/runinfo.c` | 19 | 20 |
| 36 | `src/ui/ui_high_scores.c` | 21 | 15 |
| 35 | `src/screen/blinds.c` | 21 | 14 |
| 30 | `src/ui/ui_menu.c` | 15 | 15 |
| 22 | `src/screen/credits.c` | 5 | 17 |
| 17 | `src/screen/booster.c` | 8 | 9 |
| 15 | `src/screen/pause.c` | 7 | 8 |
| 9 | `src/ui/ui_challenges.c` | 4 | 5 |
| 5 | `src/ui/ui_run_setup.c` | 3 | 2 |
| 2 | `src/ui/ui_cashout.c` | 0 | 2 |
| 1 | `src/ui/ui_scoring.c` | 0 | 1 |

Notes:

- Highest fan-in: `ui_builders.c` (144) and `screen/stats.c` (127) tie on raw
  `ui_add_child` count at 67 each.
- Cashout / scoring / run-setup read low because they build declaratively via
  `ui_build_from_def()`: `run_setup_def` ~35 rows (`ui_run_setup.c:34`),
  `cashout_def` ~17 rows (`ui_cashout.c:38`), `scoring_def` 2 rows
  (`ui_scoring.c:15`). Their fan-in is def-rows, not call sites.
- `ui_screen.c` itself has 0 builder call sites (pure lifecycle).

## Q3 — Draw paths still constructing node trees

Method: extracted every `game_draw_*` / `*_draw` function body under `src/` and
searched for `ui_add_child|ui_create|ui_build_from_def|ui_tree_destroy|`
`ui_destroy|ui_panel|ui_button|ui_label|ui_spacer|ui_container|`
`ui_overlay_builder|ui_create_subpage_root|ui_create_overlay_backdrop`.

- **Direct construction in draw: none.** No draw-function body contains any of
  those primitives. The remaining `ui_build_*` mentions inside
  `game_draw_ingame` (`src/screen/ingame.c:822`) and `game_draw_shop`
  (`src/screen/shop.c:965`) are comments naming the code #1334 removed; the
  executable paths are NULL-root early-returns.
- **Indirect construction in draw: yes, one path.** `game_draw_menu`
  (`src/screen/menu.c:168-170`) calls `ui_update_collection()` and
  `ui_update_profile()` every frame, and both destroy and rebuild overlay
  children when state changes — collection on sub-stage/category/page change
  (`src/ui/ui_builders.c:1277ff`), profile on wins/scores/active-profile change
  (`:1628ff`, rebuild via `ui_build_profile_overlay()`). So collection/profile
  overlay content is still (re)built from the draw phase, not the router.
  `ui_update_language()` (`:1751ff`) is focus-sync only — no allocation.
- **Not construction:** `ui_create_subpage_draw()` (`src/ui/ui_common.c:229`) is
  pure draw (`graphics_*` + `ui_draw` + focus pass); it allocates nothing
  despite the `ui_create_` prefix. All other per-frame draw work is
  `ui_update_*` mutation of existing nodes, `ui_layout`, `ui_draw`.
- **Stats view switches** (`stats_rebuild`, `src/screen/stats.c:115`) fire only
  from `on_activate` input callbacks (`:127,:154,:160`); `game_draw_stats`
  (`:687`) is draw-only.
- **Destruction:** the only live `ui_tree_destroy()` call is the router's
  `destroy_screen()` (`src/ui/ui_screen.c:357`); the pre-#1334 scatter (34 sites
  across 14 files, per `ui_screen.h:6`) is now per-builder idempotent
  `ui_destroy` preambles.
