---
type: doc
status: done
area: project
tags: [screen,lifecycle]
---

# Screen Lifecycle — the router that owns screen construction (#1334)

**Current** — how a screen's node tree is built, who owns it, and how `stage`,
`sub_stage` and the overlay stack are reconciled into one mechanism.
Implementation: `src/ui/ui_screen.c` (the router) and `src/ui/ui_screen.h` (the
contract). Every screen builder referenced here is listed in that table.

## The problem this replaces

Before #1334 there was no owner of "this screen's nodes exist". Three things
selected what was on screen and nothing reconciled them:

- **`stage`** (`g_game_state.stage_state.stage`) — the persistent background
  screen: menu, blinds, ingame, shop, game over, you win.
- **`sub_stage`** — the panel layered over the scene (options, settings, run
  setup, stats, credits, …), written from 114 assignment sites.
- **`g_active_overlay` / `OVERLAY_*`** — a pushed panel with an 8-deep stack.

Construction happened inside the function that drew the screen, guarded by an
ad-hoc `if (!g_*_root)`, and destruction was smeared over 34 `ui_tree_destroy()`
sites in 14 files. Consequences, all observed rather than theoretical:

- allocation happened mid-draw, so a rebuild and the tree being drawn could
  interleave. The 384-slot UINode pool no longer asserts on exhaustion (#1252:
  `ui_create()` returns NULL and logs a warning, see `src/ui/ui_pool.c`), so the
  remaining crash risk is a builder that dereferences a NULL create — which is
  phase-independent, but was reachable from the render path;
- a missed destroy leaked pool slots and left `g_focused_node` pointing into a
  freed tree;
- two screens could both believe they owned the shared overlay container, and the
  draw path had to patch the result with guards (the stale-overlay check and the
  "both paths draw on the same frame" flicker check in `screen/menu.c`).

## The mechanism

A screen is the unit of UI ownership. It declares exactly two things in the
router's table:

1. `is_current()` — does the game state ask for me right now?
2. `build()` — make my tree exist (idempotent).

A screen may also carry a **content reconcile**: the check that keeps a
state-derived panel current (the collection's sub_stage, the profile's records,
the run-setup deck preview, the high-score deck rows). It runs from the router's
step 4 below — not from the draw path that used to notice the change first
(#2309); see `reconcile_screen()` in `src/ui/ui_screen.c`.

`ui_screen_route()` runs once per frame from the **update** phase
(`game_update()` in `src/game_loop.c`), after input and before the frame is
drawn. It performs one reconcile:

1. **Leave** — destroy every built screen whose `is_current()` is false.
2. **Reconcile the overlay** — an overlay may only stay active while the panel
   screen it belongs to is current; otherwise it is hidden here.
3. **Enter** — build every current screen that is missing.
4. **Reconcile content** — run each current screen's content check, so a panel
   whose *content* is derived from game state is rebuilt here, in the update
   phase, rather than by the draw function that noticed the change (#2309).
   Each check is an idempotent no-op when nothing changed, so the "a frame that
   changes nothing allocates nothing" property below still holds.

   **A screen built this frame is skipped by step 4** and reconciled on the next
   frame. The router records which screens step 3 built and excludes them: a
   builder has just made a fresh tree's content current, and running the content
   check on top of a tree that is not yet a frame old re-entered state the
   builder owns — on start-a-run (menu → Play → X) that wrote through a
   near-NULL pointer (#2399). This ordering rule is the whole reason the
   reconcile step is safe.

Destroy always precedes build within a pass, so the pool never holds the outgoing
and the incoming tree at the same time. A frame in which nothing changed
allocates nothing and frees nothing.

### How the three mechanisms map onto it

| Mechanism | What it selects | In the router |
|---|---|---|
| `stage` | the scene | `cur_menu` / `cur_blinds` / `cur_run` / `cur_shop` / `cur_endgame` |
| `sub_stage` | the panel | `cur_options`, `cur_settings`, `cur_run_setup`, `cur_high_scores`, `cur_challenges`, `cur_stats`, `cur_credits`, `cur_collection`, `cur_profile`, `cur_language` |
| `g_active_overlay` | the pushed panel and its container | the overlay-backed screens (`collection`, `profile`, `language`) and `panel_for_overlay()` |

Five more rows are **layers**: the same `sub_stage` / flag mechanism, used to draw
*a screen over the scene* instead of in place of it. Each has its own predicate
because "which screen is current" is not always a `(stage, sub_stage)` pair, and
`draw_core.c` / `screen/ingame.c` still own the draw dispatch — this router owns
lifetime, not draw order.

| Layer screen | `is_current()` | Drawn from |
|---|---|---|
| pause overlay | `sub_stage == PAUSE_OVERLAY` — INGAME, BLINDS or SHOP (START pauses from all three) | `draw_core.c`, `LAYER_PAUSE` |
| run info | `sub_stage == RUN_INFO` — the same three stages (SELECT) | `draw_core.c`, `LAYER_RUN_INFO` |
| booster pack | stage SHOP **+** `SHOP_BOOSTER_NO_HAND` (the `BOOSTER_HAND` arcana/spectral flow draws the pack over the hand and has no tree) | `screen/shop.c` |
| cash-out | INGAME + `INGAME_WON` | `screen/ingame.c` |
| scoring overlay | `g_game_state.hand_score_display.active` — the round never leaves `INGAME_PICK_HAND` while a hand is scored, so the flag *is* the selection | `draw_core.c`, INGAME + `LAYER_GAME` |

Three cases do not fall out of a single `stage`/`sub_stage` test and are written
out explicitly, because the game really does draw them that way:

- **The endgame panel** is a stage (`GAME_STAGE_GAME_OVER` / `GAME_STAGE_YOU_WIN`,
  drawn from `src/draw_core.c`) *and* a layer over the round (stage INGAME with
  `WON_END` / `LOST_END`, drawn from `src/screen/ingame.c`). One root, one owner,
  one predicate covering both.
- **The pause overlay's Settings view** is the settings screen drawn over
  `PAUSED` by `src/screen/pause.c`, selected by a flag rather than a sub_stage.
  Its predicate is the sub_stage alone, for the same reason the pause overlay's
  is: the pause is reachable from three stages.
- **The collection's three sub_stages** (category / list / detail) are one screen:
  its content is rebuilt by `ui_update_collection()` when the sub_stage changes,
  invoked from the router's content-reconcile step (#2309) because the overlay
  container outlives the view — the container's lifetime is still the router's.

An overlay is therefore not a fourth mechanism: it is the panel mechanism with a
button-press trigger, whose tree lives on the shared `g_overlay_root` instead of a
dedicated root. `ui_show_overlay()` remains the push and `ui_hide_overlay()` the
pop; what changed is that the router guarantees the invariant the old code only
hoped for — an overlay does not outlive its panel.

## Rules for screen code

- **Draw functions do not build, and do not reconcile content.** `if (!root)
  return;` is the pattern: a missing tree at draw time means the screen is not
  current (or the pool was exhausted at route time), never "allocate now". A
  rebuild triggered by a game-state change — the collection's sub_stage, the
  profile's records, the run-setup deck preview, the high-score deck rows — is
  the router's content-reconcile step (#2309), not something the draw path does
  because it noticed the change first.
- **Builders are idempotent.** `build()` may be called on every entry, so it
  resets its own root first: `if (root) { ui_destroy(root); root = NULL; }`.
  That reset is the *only* destroy a screen module performs on its own tree —
  every other destroy belongs to the router, so a grep for a raw
  `ui_tree_destroy(&g_*_root)` destroy site finds nothing in `src/`.
- **Screen code does not destroy its own root.** A caller that wants a fresh
  screen calls `ui_screen_invalidate(UI_SCREEN_X)`; `game_restart_game()` calls
  `ui_screen_release_inactive()`, which spares the current screens because that
  function can run from inside a node's `on_activate` callback and destroying the
  tree the callback is executing out of is a use-after-free.
- **A new screen is a row in the router's table plus a builder.** Because the
  table is the only list of screens, a screen that is never selected is visible in
  one place, and `ui_screen_build_count()` says whether it was ever built.
- **A screen root belongs in `src/ui.h`.** The router reaches the roots, so
  file-static roots are not an option any more (`g_panel_root`,
  `g_challenges_panel`, `g_cashout_root` were made non-static for exactly this
  reason).

## Verification

- `tests/unit/test_ui_screen_router.c` links the real router and stubs the
  builders: it pins one-owner construction, idempotent routing, the destroy-then-
  build order, `invalidate()`, overlay reconciliation, `release_inactive()`
  sparing the current screen, the endgame layer, the pause Settings view, and
  each of the five layer screens — including the two facts a `(stage, sub_stage)`
  predicate would have got wrong: pause and run info are selected by their
  sub_stage from *any* of the stages that open them, and the booster tree belongs
  to `BOOSTER_NO_HAND` alone. It also pins the content-reconcile step (#2309):
  a screen built this frame is **not** reconciled until the next frame, and a
  content-less screen is never reconciled.
- The content-reconcile step (#2309) is pinned where it can be measured: the
  high-score and run-setup host suites assert the draw entry points perform
  **zero** construction with a state change pending (the node pool's used count
  and generation are unchanged across the draw), and the menu-draw suite asserts
  `game_draw_menu()` calls none of the `ui_update_*` content checks.
- The golden-frame gate (`make golden-test`) covers menu, title, blinds, ingame,
  shop, run setup, settings, credits and cashout (`cashout:7`, added by #1604) —
  the screens this change and #1334 moved. The pause, run-info, booster and
  scoring layers have **no golden**: no `RENDER_TEST_SCREEN` value reaches them,
  so none of them can be driven by the gate without a `src/main.c` change.
- Those four can still be driven by hand, and were: `PSP_LATRO_QA_INPUT=1` plus
  `RENDER_TEST_SCREEN=3` (the shop) boots a build whose PSP-288 input driver
  replays a `qa_script.txt`, so START opens the pause overlay from the shop and
  SELECT opens run info from it (`qa_markers.log` carries the
  `[QA_STAGE] … sub_stage=12 layer=4` / `sub_stage=11 layer=6` transitions) and
  the frame-120 dump is readable. This is how the pause overlay, its nested
  Settings view and run info were checked against `github/main` byte-for-byte
  (#1630). The booster pack and the scoring overlay are out of reach this way —
  both need a live round, and the `RENDER_TEST` INGAME boot blocks input — and
  the run-info panel is empty on `main` too (its content subtree is never
  attached to its root; carded separately).

## What is not a screen

**Deck info** (`src/draw_deck_info.c`) has no node tree: it is a procedural draw
selected by `sub_stage == GAME_SUBSTAGE_DECK_INFO` (`LAYER_DECK_INFO`, drawn from
`draw_core.c`) and it draws itself correctly without one. A screen is the unit of
*tree* ownership — registering it would mean inventing a root for the router to
build and destroy, i.e. a fourth selection mechanism for a screen that needs one
to do nothing. It is therefore the only `LAYER_*` the router does not name, and
that is a decision rather than an omission.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
