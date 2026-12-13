---
type: change
status: archived
area: project
tags: [chg, one,quantisation,implementation]
created: |
---

# CHG-019-one-quantisation-implementation

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

Three code paths turned 8-bit art into PSP ABGR4444, and they disagreed:

| Path | Code | Used by | Dithering |
|------|------|---------|-----------|
| runtime texture load | `src/graphics.c` `convert_8888_to_4444_dithered()` | every archive PNG the game loads (deck tiles, fonts, BlindChips) | Bayer 4×4 |
| legacy hand-baker | `tools/convert_assets.py` `rgba_to_abgr4444_dithered()` | nothing — off the build path | Bayer 4×4 |
| build-path baker | `tools/build_textures.py` `rgba_to_abgr4444()` | **the EBOOT's 46 baked carrays** | none |

So the art compiled into the EBOOT was quantised with a plain `>> 4` — banding on
gradients, the exact thing the runtime dithers away — while the same art loaded
from the archive dithered. On top of that, `tools/build_textures.py`'s docstring
claimed its output was "byte-identical to the output of the legacy
`tools/convert_assets.py`", which was false in both directions.

Found by the #1321 asset-pipeline audit, filed as #1326, and left documented as a
known disagreement by #1343 (`docs/ASSETS.md` said the legacy baker "emits
DIFFERENT pixels").

## Approach

One implementation, in the two languages it has to exist in, pinned to each other.

1. **Runtime side**: the quantisers moved out of `src/graphics.c` **verbatim**
   into `src/quant.c` + `src/quant.h` (same extraction #1331 did for
   `swizzle_fast`). That is what makes the shipped code callable from a host test
   instead of being retyped into one. Build wiring is unchanged in behaviour:
   `src/main.c` includes `quant.c` in the unity TU (the `$(wildcard src/*.c)`
   dependency picks the file up automatically), and the Phase-B dev build
   compiles it as its own TU. `graphics.c` now includes `quant.h`; nothing else
   referenced these functions, so no other TU changed.
2. **Tools side**: new `tools/texture_quant.py` holds the single Python
   implementation — Bayer matrix, `dither_channel`, plain `rgba_to_abgr4444`,
   and `rgba_to_abgr4444_dithered` including the runtime's #1069
   already-4444 fast path. Both bakers import it and their private copies are
   deleted.
3. **The build-path baker now dithers**, so the EBOOT's baked art is quantised
   the same way the runtime quantises the archive art.
4. **A test pins them together**: `tests/unit/test_quant_parity.c` (part of
   `make test`) builds a 2048-pixel gradient fixture in C and in Python
   (`tests/unit/quant_ref.py`), pushes it through the shipped C code and through
   `tools/texture_quant.py`, and requires identical output on both the dithered
   and the plain path. `quant_ref.py` additionally fails if either baker grows a
   private quantiser again, so the *sharing* is tested, not just the pixels.

### Accepted trade-off

This changes baked pixels: a channel moves by at most one 4-bit level (≈1/15),
which is precisely the point of dithering. Measured by running the same sources
through the old tool and the new one (`build_textures.py --outdir`, byte compare):

- 43 of the 46 carrays change; 3 are byte-identical (`tex_Tarots_1_1`,
  `tex_chip_blue`, `tex_demo_sprite`) because the #1069 fast path leaves
  already-4444 pixels alone — flat colour art is unaffected by design.
- 809,057 of 4,578,816 baked pixels change (17.67%), **max nibble delta 1**.
- `tex_manifest.c` byte-identical; no manifest, path or format change.

## Tasks

- [x] Extract `bayer4x4` / `dither_channel` / `convert_8888_to_4444[_dithered]` /
      `convert_8888_to_5551` from `src/graphics.c` into `src/quant.c`/`.h` verbatim
- [x] Include `src/quant.c` in the unity TU (`src/main.c`)
- [x] Add `tools/texture_quant.py`; import it from both bakers, delete both
      private quantisers
- [x] Switch the build-path baker to the dithered quantiser (and fix its
      `--selfcheck` first-pixel expectation, which assumed the plain path)
- [x] Correct the false "byte-identical to the legacy baker" claims in
      `tools/build_textures.py` and the two docs that repeated it
- [x] Correct the moved #1069 comment's own claim ("plain conversion is
      bit-identical to what the dither would converge to" — false for 49 of
      the 64 level/x/y combinations); comment-only, code as moved
- [x] `tests/unit/quant_ref.py` + `tests/unit/test_quant_parity.c`, wired into
      `make test` above `TEST_TARGETS`
- [x] Prove the test can fail (three perturbations, see Verification)
- [x] CHG record + `docs/changes/INDEX.md` row

## Verification

- [x] `make test` — exit 0, **76 PASS / 0 FAIL**, including
      `OK: quantisation parity — src/quant.c == tools/texture_quant.py on 2048 px,
      4 checks; dither active on 1026 px, fast path on 134 px (all exact)`
- [x] Test proven failable three ways, each restored with a verified hash:
      (a) perturb the Python Bayer matrix → FAIL; (b) re-add a local quantiser to
      `tools/convert_assets.py` → FAIL (the sharing check); (c) perturb the C
      Bayer matrix → FAIL. Clean rebuild afterwards → green.
- [x] `make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1` — exit 0 (carrays
      regenerated with the new quantiser; `SELFCHECK PASS`; EBOOT linked)
- [x] `make verify-assets` — exit 0, all generated files byte-identical
      (the generator and its verifier now agree by construction)
- [x] **Golden-covered frame A/B**: menu frame (`frame_base.raw`, 480×272,
      130560 px) captured headless in PPSSPP with the dithered carrays and with
      the git-HEAD plain carrays — **byte-identical, 0 of 522,240 bytes differ**.
      The menu's only texture comes from the archive (already dithered), so the
      requantisation cannot and does not touch it.
- [!] In-game frame A/B (`INGAME_DUMP=1`) — NOT completed; see Notes. The
      headless pass produced no dump (that flow needs the run driven into a
      dealt hand), so the in-game render is asserted from the pixel-level
      bound below, not from a frame capture.
- [x] `bash scripts/check-context.sh` — exit 0

## Context sync

- [x] Yes — updated:
  - [x] `docs/ASSETS.md` — the pipeline diagram's "emits DIFFERENT pixels —
        see #1326" note replaced with the shared-implementation statement
  - [x] `docs/card_rendering.md` §14.6 — same claim in the "adding new card art"
        steps
  - [x] `docs/ASSETS.md` constraint table — new "Quantisation" row naming
        `src/quant.c` + `tools/texture_quant.py` and the pin, beside the
        existing Swizzle row

## Notes

- **In-game frame A/B (open).** The `INGAME_DUMP=1` build was made and booted
  twice (dithered vs git-HEAD carrays) but the dump never landed inside the
  harness timeout — that path waits for a dealt hand. What is verified is the
  bound rather than the frame: dithering moves a channel by at most one 4-bit
  level, and the art it moves is joker/tarot/voucher/card gradients. If a
  capture is wanted, it needs the in-game drive sequence from main.c:574-628,
  not just a boot.
- `tools/convert_assets.py` output changes for exactly-4444 pixels (it now takes
  the same fast path the runtime takes). Nothing in the build consumes its
  output; it stays as the hand-baking escape hatch, now bit-compatible with the
  runtime.
- Which art actually moves: the 43 changed carrays are gameplay art (`Jokers_*`, `Tarots_*`, `Vouchers_*`, `boosters_*`, `chip*`, `gem`, `heart`, `tile_*`, `sidebar_*`, `shop_*`, `block_chip/mult`). Both golden-gated screens draw only archive-loaded textures (`TEX_8BIT_DECK_*`, `TEX_LOCALTHUNK_LOGO`) and procedural fills, so neither can be touched by a carray requantisation — confirmed empirically for `menu:0` by the A/B above.
- The committed `tests/integration/golden/menu_frame_120.raw` is stale — it
  mismatches current mainline builds (52.8% of pixels over tolerance) both
  before and after this change, with identical diff statistics
  (`mean_abs_channel_diff` 5.8619 in both captures), consistent with the
  provenance note already in CHG-1072. Not refreshed here: refreshing a golden
  to accommodate an unrelated pre-existing drift would hide it. The A/B above is
  the honest comparison; the golden needs its own decision.
- `swizzle_fast` is still duplicated between the two Python bakers (pinned, not
  shared, by `test_swizzle_parity.c` since #1331). Moving it into
  `tools/texture_quant.py` — or renaming that module to the more general
  "texture pixel ops" — is the natural follow-up; #1326 was about the
  quantisation disagreement specifically.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
