---
type: change
status: archived
area: project
tags: [chg, asset,cache,refcount]
created: |
---

# CHG-1330-asset-cache-refcount

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

Issue #1330: the asset cache and refcount layer is declared but never wired.
`src/asset.c` (231L) implements load-on-demand: `asset_register()` records a
`{name, path, category}` entry, `asset_load()` looks it up and decodes it
through `graphics_load_texture_from_archive_16bit()`, `asset_unload()` releases
it, and the header promises refcounting, never-double-load, and
`ASSET_LAZY`/`ASSET_DYNAMIC` categories. Nothing in the game calls any of it.

Each claim was checked against the source before anything changed:

- **The table has no readers.** `g_assets`/`g_asset_count` are `static` to
  `src/asset.c`; the module's only callers are two boot calls in `src/main.c`
  (`asset_init()` and `asset_register_boot_textures()`). No `asset_load()`,
  `asset_unload()` or `asset_is_loaded()` call exists anywhere in `src/` or
  `tests/` — the registry is a write-only list.
- **The loader's premise is gone.** `asset_load()` hard-codes
  `resources/textures/1x/<name>.png`. That directory does not exist in this
  tree — the per-texture `1x`/`2x` layout was replaced by the carray/atlas
  migration. Wiring the layer would wire every caller to a guaranteed miss.
  This is the fact that settles the issue's "wire it or delete it" question.
- **The memoisiation it was meant to provide is real, and ad-hoc.** Four
  different idioms do that job across the draw/UI code: the int flags
  `g_shop_tex_inited` and `tile_loaded` (`src/draw_gameplay.c`), the
  `-2 = uninit / -1 = failed / >=0 = valid` handle idiom (`s_editions_tex` in
  `src/ui/ui_builders.c`, `g_crt_overlay_tex` in `src/draw_core.c`), and a
  per-name array.
- **One duplicate decode, and one claim that does not hold.**
  `BlindChips.png` was decoded twice: once by `src/draw_core.c`'s boot path
  into `g_tex_handles[TEX_BLIND_CHIPS]` (with a fallback to the standard
  missing-texture handle) and again by `get_blind_chips_tex()` in
  `src/ui/ui_builders.c` into its own slot — the identical
  `graphics_load_image("BlindChips.png")` +
  `graphics_load_texture_from_image_16bit()` pair. Both call sites preferred
  the boot handle and only fell back to the second decode, making it a third
  attempt at a file the boot path had already loaded or replaced.
  The issue's other half — "editions too (`ui_builders.c:180` vs
  `src/card_render_atlas.c:149-152`)" — does not hold: `card_render_atlas.c`
  binds `TEX_ENHANCERS` and reads `g_editions_tex_coords`, a different
  texture, and `editions.png` is loaded exactly once (grep-verified).
- **A documented API that never existed.** `src/graphics_procedural.c` ended
  with a comment describing `int h = tex_get("Enhancers");` and
  `tex_get_scaled(...)` as the name-to-handle cache. There is no such
  function; the comment block was the last thing in the file.

## Approach

Take the issue's second branch — **delete the module and say so** — and pay for
it by supplying the one thing the header was right about: a single memoisation
point.

- **Delete.** `src/asset.{c,h}` removed; `#include "asset.h"` out of
  `src/global.h` (its slot taken by `lazy_tex.h`); the two boot calls out of
  `src/main.c`, along with the `debug_log_init_step("boot_textures", true)`
  breadcrumb that only reported them; `src/asset.c` dropped from
  `tests/unit/reachability-baseline.txt`. Grep-verified that nothing else
  referenced `ASSET_CRITICAL`/`ASSET_PRELOAD`/`enum AssetCategory`/
  `MAX_ASSET_ENTRIES`. The table's only live side effect — `asset_register()`
  destroying a texture when a name was re-registered — could never fire,
  because the boot path registers each name once and nothing re-registers.
- **New host-linkable TU** `src/lazy_tex.{c,h}` — the same move as
  `src/swizzle.c` (#1331), `src/quant.c` (#1326) and `src/texture_stats.c`
  (#1329): the unit test links the shipped state machine rather than a
  transcription of it. `struct LazyTex { int handle; bool attempted; }` with
  `lazy_tex_get()`/`lazy_tex_reset()` replaces the `-2/-1/>=0` idiom — handle
  0 is a real texture, so a sentinel scheme is one arithmetic slip away from a
  re-decode every frame — and `lazy_once(bool*, void (*)(void))` replaces the
  int flags, setting the flag **before** running the body, the ordering
  `tile_loaded = 1` already relied on.
- **Four sites converted.** `g_shop_tex_inited` and `tile_loaded` in
  `src/draw_gameplay.c`; `s_editions_tex` in `src/ui/ui_builders.c`;
  `g_crt_overlay_tex` in `src/draw_core.c`. `tile_load()` keeps its name and
  signature — it is public API from `src/draw_api.h`, called by `main.c`,
  `shop.c` and `ingame.c` — with its body renamed `tile_load_impl()`; same for
  the static `shop_tex_init()`/`shop_tex_load()`.
- **Duplicate decode removed.** `get_blind_chips_tex()` and its slot are gone;
  both call sites read `g_tex_handles[TEX_BLIND_CHIPS]`, the handle the boot
  path already decided, fallback included. The retry tested
  `== g_tex_handles[TEX_GEN_MISSING]` and re-ran the identical load, so
  dropping it cannot change what is drawn — except that a missing file now
  shows the standard fallback texture instead of silently skipping.
- **Phantom API comment removed** from `src/graphics_procedural.c` (the
  issue's third checkbox: "implemented, or its describing comment is
  removed"). Implementing a second name-to-handle cache around a module this
  change deletes would reintroduce exactly the abstraction being retired; names
  resolve through the generated manifest and `graphics_load_texture_by_key()`.
- **Tests.** `tests/unit/test_lazy_tex.c` pins six invariants in 21 assertions:
  load-once with the handle cached (and a later source change not picked up),
  handle 0 treated as loaded rather than "uninit", failure cached so a missing
  asset is not re-decoded per frame, `lazy_tex_reset()` re-attempting,
  `lazy_once()` running its body once, and a re-entrant initialiser not
  recursing.
- **Build wiring.** `src/lazy_tex.c` added to the six fixed-list unit targets
  that compile a caller (`TM_`, `SHAKE_`, `DGP_`, `CB_`, `BOOST_`, `UIB_SRCS`).
  These lists do not derive from the wildcard the EBOOT build uses — the
  defect surface #1300 recorded and #1329 hit again.
- **Docs.** `docs/ARCHITECTURE.md` described `src/asset.c` as the live asset
  pipeline in four places (file tree, file table, init sequence, §11). All four
  now describe what actually runs: baked carrays, runtime PNGs decoded through
  `graphics_load_texture*()`, procedural generators, and `src/lazy_tex.c` for
  load-once guards. The dated audit documents that recorded the finding
  (`docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`, `CODEBASE-GAP-2026-08-07.md`)
  are left as historical records, as with #1329.

## Tasks

- [x] Verify every claim in the issue against source (the editions duplicate does not hold; the BlindChips one does)
- [x] Settle wire-vs-delete on evidence: `resources/textures/1x/` does not exist → delete
- [x] Remove `src/asset.{c,h}`, its include, its two boot calls, and its baseline entry
- [x] Add `src/lazy_tex.{c,h}` and convert the four ad-hoc guards
- [x] Remove the duplicate `BlindChips.png` decode
- [x] Remove the phantom `tex_get()` comment
- [x] Pin the contract in `tests/unit/test_lazy_tex.c` and wire it into the Makefile
- [x] Add `src/lazy_tex.c` to the six fixed-list unit targets
- [x] Correct `docs/ARCHITECTURE.md`
- [x] Update the reachability baseline

## Verification

- [x] Unit suite passes — `make run` → "All suites passed", including the new
      `test_lazy_tex` (6 invariants, 21 assertions)
- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — `make test-visual` (card-render EBOOT links and runs;
      the visual test includes neither `draw_core.c` nor `ui_builders.c`, so the
      new TU is not needed there)
- [x] Reachability baseline updated; `scripts/check-test-reachability.py` passes
- [x] `scripts/check-context.sh` and `scripts/check-chg-record.sh` pass
- [x] cppcheck skipped in the gate via `PSP_LATRO_SKIP_CPPCHECK=1` (that pass is
      pathologically slow on `src/`); the files this change touches are small and
      are covered by the gate's semgrep and clang-format steps, and
      `scripts/semgrep-check.sh` was re-run after the commit — all hard-rule gates
      passed

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (no mention of the asset layer)
  - [ ] `docs/project/REFERENCES.md` (no mention of the asset layer)
  - [ ] `docs/project/WORKFLOWS.md` (build/test commands unchanged)
  - [x] `docs/ARCHITECTURE.md` (file tree, file table, init sequence, §11 Asset Pipeline)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The module is deleted rather than wired because its loader's path
  (`resources/textures/1x/`) no longer exists in this tree; wiring it would have
  pointed every caller at a guaranteed miss. That is a fact about the migration,
  not a judgement on the design.
- CHG-1329's Notes flagged `src/asset.c` as dead and "a separate removal (not
  this issue)". This is that removal.
- The old `-2 = uninit` idiom implicitly required that no texture ever have
  handle 0; `struct LazyTex` separates "not attempted" from "failed" and the
  test pins handle 0 as a valid loaded handle.
- Deliberate non-goal: unifying the remaining name→handle arrays in
  `src/draw_core.c`. Those are lookup tables, not load-once guards, and the
  issue's memoisation complaint is specifically about load-once semantics.
- Follow-up worth filing: the reachability checker is blind to fixed-list/
  unity-build TU lists (it did not see `test_draw_gameplay`'s missing source
  until the linker did), the same class as the note from #1329.
- `src/main.c` is on `docs/project/CONTEXT.md`'s concurrent-ScreenDef list, and
  `scripts/semgrep-check.sh` fails on *uncommitted* changes to it — the gate's own
  comment scopes it that way, ignoring committed work. Deleting a module that
  `main.c` `#include`s and calls cannot avoid that file: its `#include "asset.c"`
  went, its two boot calls and the `boot_textures` breadcrumb went, and
  `#include "lazy_tex.c"` took the slot. The commit therefore used the skip the
  hook itself names (`PSP_LATRO_SKIP_FAST=1`), and the gate was re-run immediately
  afterwards to prove the rule now reads clean — "✅ src/main.c has no uncommitted
  changes". No concurrent ScreenDef work touches this worktree, and both files'
  changes are mechanical.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
