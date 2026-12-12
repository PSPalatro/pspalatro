---
type: doc
status: done
area: project
tags: [runtime_png_reload]
---

# PSPalatro — Runtime PNG Hot-Reload Cheat-Sheet

**Reference** — Runtime PNG hot-reload cheat-sheet.
## What this is
In-game button trigger (SELECT+START) that re-reads redeployed runtime PNGs from
disk and patches live texture handles — no PPSSPP restart required.

Only the runtime-PNG tier is affected: PNGs deployed beside EBOOT, loaded through
graphics_load_image / ASSET_ROOT fallback. Cararray textures (.rodata baked at
build time) and archive textures (.love) still need a rebuild + redeploy + restart.

## Two workflows side by side
### Code + PNGs — needs restart
```
make watch-restart       # watches src/ assets/ tools/ scripts/ Makefile,
                         # re-runs dev-deploy on change, restarts PPSSPP
```
Use when C code, the carray table, or the packing step changes. New binary needs
a PPSSPP restart to take effect.

### PNGs only — no restart
```
make dev-deploy          # build + EBOOT + runtime PNGs → game dir
```
Then in-game: **hold SELECT + START together for one frame** (both held last
frame AND held now — a hold-edge, not a tap). The game re-reads every runtime
PNG and patches the live handles. No PPSSPP restart.

What `make dev-deploy` does now:
1. Per-file `-O0 -g` dev ELF → build/dev/pspalatro_dev.elf
2. Strip + pack → EBOOT.PBP
3. Copy EBOOT.PBP to the PPSSPP game dir
4. Also run deploy-assets — copies runtime PNGs beside EBOOT so the in-game
   reload trigger has something to re-read

### One-command PNG-only loop
1. Edit a PNG under assets/generated/svg-out/, assets/generated/ui/, or — if
   `make assets-from-game` has run — assets/originals/ (not committed)
2. `make dev-deploy`
3. In PPSSPP, hold SELECT+START one frame
4. Changed PNGs reload in place; carray textures left untouched

## What actually reloads
### Button trigger — src/game_loop.c
In game_update(): edge-detect SELECT (0x0001) + START (0x0008) both held last
frame AND held now, then call graphics_reload_all_runtime_pngs(). Uses literal
bit mask (PSP_CTRL_* macros not reliably in scope there).

### Reload primitives — src/graphics.c
graphics_reload_runtime_png(png_name, handle_ptr) — plain int handle slots
(the eagerly-loaded arrays g_tex_handles[TEX_*], g_shop_tex[], g_shop_bg_tex[]):
- handle <= -1: skip with success (nothing loaded, or the load failed)
- destroy old texture (only if owns_data==true — carray slots skipped)
- re-load PNG via graphics_load_image (working dir + ASSET_ROOT fallback), 16-bit
- write new slot back through *handle_ptr; on failure restore old handle
- carray slots (owns_data==false) refused and left unchanged

graphics_reload_lazy_tex(lt) — struct LazyTex slots (#1330: s_editions_tex,
g_crt_overlay_tex). The memo owns the handle, so the reload has to go through it:
- free the slot the memo holds (resetting without freeing would leak it)
- lazy_tex_reset() → the module's own loader re-reads the redeployed PNG on its
  next use, which keeps that texture's real format (editions.png is rgba, not the
  16-bit the generic path forces) and its ASSET_ROOT fallback
- a slot whose previous load failed is retried here: the press means "re-read"

### Dispatcher + per-TU helpers
src/graphics.c dispatcher calls three module-owned helpers:

- draw_core.c — draw_core_reload_runtime_pngs():
  sidebar_bg, social_x, language_globe, b_button,
  rarity_common/uncommon/rare/legendary, BlindChips, crt_overlay (lazy)

  (blind_panel_small/big/boss left this list in #2750 — the blind card's surfaces
  are code-drawn and the three baked panels are retired.)

- draw_gameplay.c — draw_gameplay_reload_runtime_pngs():
  g_shop_tex[] (16 sidebar entries by load_key -> {name}.png) and
  g_shop_bg_tex[] (2 shop-bg entries)

- ui/ui_builders.c — ui_builders_reload_lazy_runtime_pngs():
  lazy s_editions_tex (editions.png) only. BlindChips.png used to sit here as a
  second lazy slot; #1330 dropped that duplicate decode — the single copy is
  g_tex_handles[TEX_BLIND_CHIPS], reloaded by the draw_core helper above.

### Manifest tier split
assets/manifest.json role field:

| role | meaning | hot-reloadable without restart? |
|------|---------|----------------------------------|
| runtime_png | loaded from disk via graphics_load_image | YES — SELECT+START reloads it |
| carray | baked into ELF .rodata at build time | NO — needs rebuild + redeploy + restart |

Reload surface covers all 4 manifest runtime_png entries:
BlindChips, ShopSignAnimation, editions, shop_info_118x100.

It also reloads svg-out textures (blind panels, social_x, language_globe,
b_button, rarity_*, crt_overlay) which are generated artifacts not in the
manifest but deployed beside EBOOT.

## Edge cases
- UV tables are NOT rebuilt on reload. If a PNG's pixel dims change, existing UV
  tables keep sampling the old proportional region. For atlas textures the deck
  back / joker tile regions drift. For non-atlas PNGs it usually just means the
  texture is sampled slightly off — visible but not crashy. If dims change
  materially, a rebuild is the clean path.

- Reload is a hold-edge, not a toggle. SELECT+START must be held last frame AND
  held now. Tapping quickly may not fire; holding one vblank does.

- A lazy texture whose first load failed (missing or misnamed PNG) is retried on
  the next reload, because the reload drops the memo. Outside that explicit press
  the failure stays cached for the session (#1330) — no per-frame re-decode.

- make dev-deploy now takes slightly longer (copies ~59 PNGs). Per-file C compile
  is the dominant cost; the copy is fast.

## Files in the reload surface
- src/graphics_api.h — declarations
- src/graphics.c — primitive + dispatcher + per-TU forward decls
- src/draw_core.c — draw_core_reload_runtime_pngs()
- src/draw_gameplay.c — draw_gameplay_reload_runtime_pngs()
- src/ui/ui_builders.c — ui_builders_reload_lazy_runtime_pngs()
- src/game_loop.c — SELECT+START button trigger
- src/lazy_tex.h — struct LazyTex + lazy_tex_reset(), the memo that
  graphics_reload_lazy_tex() drives (#1330)
- Makefile — dev-deploy now depends on deploy-assets
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
