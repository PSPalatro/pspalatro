---
type: doc
status: done
area: graphics
tags: [render, ownership, architecture]
---

# Render Ownership — one owner per band, one owner per texture (#2311)

**Current** — who draws each band of a frame, and who loads each texture handle.

Two rules, and the reason they are written down: **one owner per band** (a pixel has
exactly one drawing owner per frame) and **one owner per texture** (a handle has
exactly one module that loads and reloads it). Where two owners reached the same
pixels, that was the defect #2311 was opened for — the shop sign was drawn twice a
frame by two call sites, and the vignette is drawn by two today (§ Open decisions).

## The frame owner

`game_draw()` (`src/draw_core.c:909`) owns the frame: it opens it, advances the
clock (`g_global_frame_ticks++`, `src/draw_core.c:924`), calls each band in order,
and closes it. No band draws a band it does not own.

### Band order

| Order | Band | Owner / entry | Cite |
|---|---|---|---|
| 0 | frame open, clock, shake state | `game_draw` | `src/draw_core.c:909` |
| 1 | stage background (animated vortex, or flat fill) | `draw_stage_background` → `game_draw_animated_background` | `src/draw_stage_bg.c:24`, `src/draw_ui.c:540` |
| 2 | stage UI (tree + direct draws) | per-stage switch | `src/draw_core.c:1031` |
| 2a | MENU: menu tree, overlay root, legacy sub-stages | `game_draw_menu` | `src/screen/menu.c:82` |
| 2b | BLINDS: tree + chrome + baked blind panels | `game_draw_blind_select` | `src/screen/blinds.c:774` |
| 2c | INGAME: chrome + tree (which draws the hand and the rail, #2562) + direct item cards | `game_draw_ingame` | `src/screen/ingame.c:842` |
| 2d | SHOP: chrome + shop bg + tree + direct card loop | `game_draw_shop` | `src/screen/shop.c:203` |
| 3 | layers over the round (deck-info, run-info, pause) | `game_draw_deck_info` / `_run_info` / `_pause_overlay` | `src/draw_core.c:1063` |
| 4 | particles | `particles_update_and_render` | `src/draw_core.c:1124` |
| 5 | vignette overlay | `TEX_BG_VIGNETTE` | `src/draw_core.c:1127` |
| 6 | CRT scanlines | `draw_crt_scanlines` | `src/draw_core.c:1137` |
| 7 | sub-transition fade | `game_draw` | `src/draw_core.c:1153` |

### Screen chrome

`draw_screen_chrome()` (`src/draw_gameplay.c:813`) is the one chrome entry point for
every run screen. It is called once per frame by the shop (`src/screen/shop.c:225`),
in-game (`src/screen/ingame.c:829`), blind select (`src/screen/blinds.c:789`) and
cashout (`src/ui/ui_cashout.c:368`). Since #2467 it **draws no pixels**: it binds the
sidebar's texture array (`ui_sidebar_bind_chrome_textures()`) and the paint itself
happens in the host tree (next section).

- `sidebar_paint_art()` (`src/ui/sidebar.c`, the sidebar root's `variant.draw_func`)
  is the one owner of the panel's art — the baked sidebar texture, the widget
  overlays and the phase sign. `ui_draw()` runs it at the sidebar node's place in the
  walk (a container's paint hook, `src/ui/ui.c`), so a full-screen dim that is a node
  in that tree covers the panel and its value labels together. It paints before the
  node's child scissor: the hook paints the panel's own box, not its contents.
- `draw_sidebar_sign()` (`src/ui/sidebar.c:309`) is called by the paint hook and by
  no other band. Its animation clock is a per-call static, so a second draw in one
  frame both double-blits the marquee and ticks it at 2x. The one-owner guard stamps
  the last frame drawn; `sidebar_sign_draws_this_frame()` reads the count for the
  current frame and a duplicate logs a warning.

The ordering rule that follows: **a screen that dims its stage must order the dim as
a layer in the same tree as the sidebar** (`ui_sort_layer_walk()`), not draw it after
the tree. The sidebar declares `layer = 2`; cashout's backdrop declares
`OVERLAY_LAYER_BACKDROP` (10), so the sort puts the panel behind its own dim. A dim
drawn by a *different* tree (the booster pack's backdrop, drawn before the shop tree)
does not cover the sidebar at all — the panel and its values are both above it.


## Texture ownership

### Eager registry — owner `draw_core.c`

`g_tex_handles[TEX_COUNT]` (`src/draw_core.c:27`, enum `src/graphics_api.h:183`) is
loaded once in `game_init_draw()` (`src/draw_core.c:231`) and reloaded by
`draw_core_reload_runtime_pngs()` (`src/draw_core.c:1168`). `tex_panel_border`
(`src/draw_core.c:30`) is a local companion, created and consumed only inside
`draw_core.c`.

### Lazy arrays — owner `draw_gameplay.c`

`g_shop_tex[]` (`src/draw_gameplay.c:562`), `g_shop_bg_tex[]`
(`src/draw_gameplay.c:574`) and the atlas tiles load lazily through `shop_tex_init()`
and `tile_load()`, and reload through `draw_gameplay_reload_runtime_pngs()`
(`src/draw_gameplay.c:1077`).

### Lazy handles — the module that declares them

`g_crt_overlay_tex` (`src/draw_core.c:881`) reloads via `graphics_reload_lazy_tex`
(`src/draw_core.c:1184`); `s_editions_tex` (`src/ui/ui_builders.c:217`) reloads via
`ui_builders_reload_lazy_runtime_pngs()` (`src/ui/ui_builders.c:1885`). The
mechanism is `struct LazyTex` / `lazy_once` (`src/lazy_tex.h:26`).

### The reload dispatcher

`graphics_reload_all_runtime_pngs()` (`src/graphics.c:848`) calls exactly three
per-TU helpers — `draw_core_*`, `draw_gameplay_*`, `ui_builders_*` — each of which
owns the variables it reloads. Adding a handle means adding it to its owner's helper,
never to a shared list.

### `UINode.texture`

`UINode.texture` is a plain `int` (`src/ui.h:91`), read by `ui_draw_leaf`
(`src/ui/ui.c:857`) and written by the builders. It is not in the `variant` union
and does not alias; a reader takes the handle the builder wrote.

## Open decisions

### D2 — the vignette is drawn by two owners (deliberately not changed here)

The animated background ends with a hand-rolled five-ring vignette
(`src/draw_ui.c:650`) and `game_draw()` then paints the full-screen baked
`TEX_BG_VIGNETTE` over it (`src/draw_core.c:1127`). Both are edge-darkening passes
reached on MENU / BLINDS / INGAME / SHOP, so two owners tune one effect.

This is a visual decision, not a mechanical one: removing the rings changes the
animated feel on every animated stage, while removing the overlay changes every
non-animated screen too. It is left for the maintainer to choose the intended look
before either pass is removed. **Question for the maintainer: is the intended
vignette the procedural rings, the baked overlay, or a deliberate blend of both?**
