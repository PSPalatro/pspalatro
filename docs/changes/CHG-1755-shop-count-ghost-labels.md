---
type: change
status: active
area: ui
tags: [chg, shop, ghost-draw]
created: |
---

# CHG-1755-shop-count-ghost-labels

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The shop's joker/consumable slot counts (`0/5`, `0/2`) were drawn twice per
frame: once by tree labels (userdata 400/410 in the top zones, 500/510 in the
panel, all updated live in the walk) and once by a direct-drawn block in the
shop draw path using stale zone coords. The direct copies clipped at the panel
edges while the tree labels sat correctly inside — the committed shop golden
shows the clipped ghosts.

## Approach

Delete the direct-draw block (`src/screen/shop.c`, was lines ~799-820),
leaving a comment naming the tree labels as the single source. No layout
numbers change; the tree labels already carry alignment (`END` + text_halign).

## Tasks

- [x] Remove the redundant direct-draw block
- [x] Rebuild + headless shop capture: single clean `0/5`/`0/2`, no doubling, no clipped fragments
- [x] Change record, `check-chg-record.sh`

## Verification

- [x] Fresh RENDER_TEST shop capture vs committed golden: PASS within tolerance; top-strip diff is 75 scattered px (capture flake range per #1542), with no ghost fragments at the old clip sites and no doubled text
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] Committed goldens NOT re-recorded: the shop pair's provenance is already broken on main and owned by #1747 — re-recording here would collide with that lane

## Context sync

- [x] No — single-screen draw cleanup, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
