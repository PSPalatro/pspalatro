---
type: doc
status: done
area: project
tags: [ui, memory-safety]
---

# CHG-2695-ui-safety

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

Four defects found in the code review, batched because they share the UI layer and need no
gameplay decisions:

- **#2695** — `blind_infos[3]` initialised with six strings; the extras are dropped and the
  Small/Boss Blind rows read past the array.
- **#2696** — `graphics_draw_text_formatted()` indexes `g_fonts[font]` unchecked; a font slot left
  at `-1` by a failed load becomes an OOB read.
- **#2700** — `ui_create_subpage_back_button()` dereferenced a possibly-NULL pool node before
  returning, so its callers' `if (back)` guards implied a contract the helper did not keep.
- **#2701** — the UI debug dumps stopped at the first NULL screen root, hiding every screen after
  it.

## Approach

- `blind_infos` is `[6]`, matching the three text pairs the rows render.
- The formatted text entry point carries the same `font < 0 || font >= g_font_count` guard as
  `graphics_draw_text()`, plus `!text`.
- The back-button helper is NULL-safe at each allocation (`row`, `btn`, optional B icon), and every
  caller now guards the result: `ui_run_setup`, `ui_menu`, `credits`, `stats`, and the two
  profile/language modals in `ui_builders`. A failed `btn` destroys the row rather than orphaning it.
- Both dump loops walk a fixed count derived from the array and `continue` on a NULL root, so
  `names[i]` stays aligned.

## Tasks

- Fixed the initialiser count and the font guard.
- Hardened `ui_create_subpage_back_button()` and guarded its six call sites.
- Replaced the root-sentinel loops in `ui_dump_active_roots()` and the texture-to-node dump.
- No host suites added: see the coverage gap below.

## Verification

- [x] Build passes — `make -j8 dev` ok
- [x] `make edit-gate` — **exit 3 (coverage gap)**: build ok, all mapped suites pass, 2 paths are
      linked by no host suite: `src/graphics.c`, `src/debug_state_dump.c`. Both are PSP-only
      translation units (GU calls, printf dump); the font guard is exercised only by the device
      build. The helpers' pool-exhaustion path likewise has no host seam — the pool is a static
      array in `ui_pool.c` and no suite links `ui_common.c`.
- [x] `test_ui_builders` and `test_ui_tree` pass
- [x] `make golden-scope` — all screens (shared infra: `graphics.c`, `ui.c`, `ui_common.c`), but
      only the collection blind-info text is user-visible; the guards change failure paths only
- [ ] `make landing-gate` — could-not-audit in this checkout: the deployed runtime has no
      `Balatro.exe` (no bootable runtime), so no pixel verdict was claimed

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

This branch closes #2695, #2696, #2700 and #2701. The coverage gap is named above as the gate
requires; a `test_ui_common` suite would need `ui_common.c` linked with the graphics stubs, and a
graphics host suite does not exist because the file is PSP-only.
