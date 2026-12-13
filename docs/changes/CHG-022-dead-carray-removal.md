---
type: change
status: archived
area: project
tags: [chg, dead,carray,removal]
created: |
---

# CHG-022-dead-carray-removal

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

`assets/manifest.json` carried 14 `carray` entries whose bytes were compiled into the EBOOT and
that no source could ask for by name. They were leftovers of the sprite-POC loop
(`tools/gen_sprites.py` / `tools/sprite_loop.py`): `coin`, `enemy`, `player_ship`, `powerup`,
`tile`, `demo_sprite`, `heart`, `gem`, `chip`, `chip_green`, `chips`, `chips_block`, `joker_card`,
`chip_blue`. Their `load_key` values (`TEX_GEN_COIN`, …) name enum members that do not exist in
`src/graphics_api.h`, and nothing in `src/` references them — not by key, not as `<name>.png`.

The trap is that a grep *does* see two of them: `"tile"` is a structured-logging field name in
`src/draw_gameplay.c` and `"chips"` a logging key in `src/debug_log_cats.c`. A literal is not a
reference, and a check that cannot tell the difference is worthless for exactly the entries it
exists to find.

## Approach

1. **Delete the 14 entries** from the manifest (50 → 36 entries; 46 → 32 carrays). The source PNGs
   stay in `assets/generated/recipes|specs/` as dev inputs — they are committed, never deployed, and
   `build_textures.py` no longer walks `recipes/` for its unreferenced-PNG warnings.
2. **Add `tools/check_asset_reachability.py`**, which resolves each entry the way the runtime does:
   a texture *key* passed to `graphics_load_texture_by_key` / `graphics_load_texture` /
   `graphics_load_image` (directly or as an element of a `const char *` array that reaches one of
   those calls), the `.png` filename form for `role: runtime_png` entries, or a `load_key` that
   exists in `src/`. Comments are stripped by a real tokenizer before scanning, so a commented-out
   registration is not a reference.
3. **`"dev_only": true`** is the escape hatch for deliberate dev entries: exempt from the
   reachability requirement and excluded from the bake unless
   `tools/build_textures.py --include-dev-only` is passed. `tools/sprite_loop.py` now registers its
   POC sprites that way, so the loop keeps working without shipping dead bytes.
4. **Fix the drift comparison** while in there: `--verify` compared whatever `tex_*.c` happened to be
   in the directory, so an unrelated generated file in it read as DRIFT. It now compares exactly the
   files the bake produces; an undeclared carray is what `orphan_check()` rejects.

## Tasks

- [x] Delete the 14 unreachable manifest entries
- [x] `tools/check_asset_reachability.py` — resolver-context reachability, `--json`, `--selftest`
- [x] `dev_only` support in `tools/build_textures.py` (`--include-dev-only`, exempt, not baked)
- [x] `tools/sprite_loop.py` registers POC sprites `dev_only` and bakes them for its dev build
- [x] Gate: `make check-reachability` ← `make verify-assets`, the `tex_manifest.o` recipe,
      `scripts/pre-merge-check.sh` step 0d
- [x] Docs: `docs/ASSETS.md` (counts + reachability section), `docs/ARCHITECTURE.md` §15,
      `docs/texture_pipeline.md`

## Verification

- [x] `tools/check_asset_reachability.py` FAILS before the change (14 entries, exit 1) and PASSES
      after (36 entries, exit 0) — the pre-fix run is the proof the check can fail
- [x] `--selftest`: 6 reachable forms and 5 dead forms, including the logging-key false positive,
      the commented-out registration, and the `dev_only` exemption
- [x] `make verify-assets` — drift/orphans + reachability + PSP limits, all green
- [x] `make test` — host unit suite passes
- [x] `make EBOOT.PBP` builds; the 14 carrays are gone from `.rodata` and the remaining carrays are
      unchanged (symbol-level before/after comparison)
- [x] Menu frame A/B in PPSSPP: byte-identical before vs after (the removed art is gameplay-only and
      was never drawn)

## Context sync

- [x] Yes — updated:
  - [x] `docs/ARCHITECTURE.md` (§15 entry counts + reachability gate)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The deleted PNGs are **not** removed from the repo: `recipes/`/`specs/` are dev inputs, and
  deleting them would silently break the sprite-POC workflow that produced them. Only their
  manifest registration — the thing that costs EBOOT bytes — is gone.
- Cost measured: 46 carrays → 32; `tex_manifest.o` and `EBOOT.PBP` sizes recorded in the PR.
- `tools/sprite_loop.py`'s "demo_sprite on the menu" claim was already stale: `src/` never loads
  `demo_sprite`, so the loop's boot proof reads the bake log, not a game load. Not changed here
  (out of scope), but it is why deleting the entry does not break the loop.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
