---
type: change
status: archived
area: project
tags: [chg, asset,storage,org]
created: |
---

# CHG-008-asset-storage-org

| Field | Value |
|-------|-------|
| Created | 2026-08-09 |
| Last updated | 2026-08-09 |
| Owner | <agent> |
## Context

Asset storage grew organically; inventory found real defects: 32/49 manifest
srcs were absolute stale worktree paths (cross-machine broken), repo-root shell
accident files (~4MB) and stale duplicate PNGs, dangling tool references.

## Approach

Group assets by GENERATION PATTERN (regenerable vs original); manifest stays
the single source of truth with all-relative srcs. Memstick deploy layout
unchanged (repo-side move only).

- originals/ — Balatro-extracted + user-provided (atlases, textures, bg, editions, shop textures)
- generated/recipes/ — gen_sprites.py recipe output
- generated/specs/ — spec JSONs + spec-driven outputs (chips, chips_block, joker_card)
- generated/ui/ — generate_ui_assets.py output
- generated/svg/ + generated/svg-out/ — hand-authored SVG + svg2psp output
- runtime/fonts/ — fonts deployed beside EBOOT

## Tasks

- [x] 121 git mv renames into pattern dirs
- [x] Junk deleted: `%s` (4.1MB), `-g`, `-D_PSP_FW_VERSION=600`, 16 stale root PNGs
- [x] Manifest: 49 entries all relative (32 abs poles paths fixed)
- [x] Tools/Makefile/gen_filelist/sprite_loop updated in lockstep
- [x] Regenerated carrays (header comments now relative)

## Verification

- [x] build_textures --verify BYTE-IDENTICAL (45 carrays)
- [x] sprite_loop + gen_sprites selfchecks PASS; sprite_poc builds
- [x] Render regression: post-reorg frame sha == pre-reorg (bbb2f541) — identical
- [x] Memstick layout unchanged (SAVEDATA 121, GAME 119, zero name diffs)

## Notes

- Dangling draw_core loads (balatro_title, rarity_×4, close_button, crt_overlay,
  modal_panel — not produced/deployed) flagged as follow-up, NOT touched.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
