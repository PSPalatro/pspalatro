# CHG-1694-texture-pipeline-verification

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The #1673/#1680 corruption reports needed a clear bake-vs-use answer for the
baked-texture pipeline: are the committed carrays wrong, or are widgets
consuming correct textures wrongly? The bake path was pinned pairwise (#1326
quantiser, #1331 swizzle) but nothing asserted end-to-end that a committed
carray matches its source PNG through the shipping quantiser, and there was no
host-side way to open a texture before the game loads it.

## Approach

Two host-side tools, no runtime needed:

- `tools/open_texture.py` — resolves a manifest name or PNG path, quantises
  through `tools/texture_quant.py` (the single implementation both bakers
  import), writes `build/texture_previews/preview_<name>.png` (4x,
  checkerboard alpha) + `quantised_<name>.png` (1:1, what the PSP draws).
- `tests/unit/test_texture_pipeline.c` (wired into `make test`) — reads
  committed `build/generated/tex_Jokers_0_0.c`, de-swizzles block (0,0),
  asserts it holds the opaque outline-edge pixel 0xFDCB (source (5,1),
  RGBA (191,199,213,255)), and re-derives that pixel through `src/quant.c`
  and the Python module, asserting baked .rodata == runtime == reference.

Decisions worth keeping: the first probe (cream background) encoded to 0xFFFF
and passed trivially against white — replaced with the distinctive 0xFDCB;
the first de-swizzle reversed rows within the block, but the baker's
`swizzle()` writes block (0,0) row-major, verified with a ramp through the
real `swizzle_fast` — de-swizzle is the identity copy.

## Tasks

- [x] `tools/open_texture.py` + live runs (`Jokers_0_0`, `separator_x_16x16`, `BlindChips`)
- [x] `tests/unit/test_texture_pipeline.c` + Makefile wiring (`TP_SRCS`/`TP_TARGET`, `TEST_TARGETS`, rule)
- [x] Mutant control (wrong probe fails RC=1), neighbours green (quant + swizzle parity)
- [x] clang-format clean on the staged file

## Verification

- `./tests/unit/test_texture_pipeline` → `texture pipeline: 9 / 9 checks passed`, RC=0
- Mutant (TARGET_R doctored to 0x12) → `2 / 9 checks FAILED`, RC=1
- `./tests/unit/test_quant_parity` → OK (2048 px); `./tests/unit/test_swizzle_parity` → OK (5 sizes x 3 checks)
- `python3 tools/open_texture.py BlindChips` → both previews written
- `git diff e26c5705..refs/remotes/github/main` over all pipeline paths empty → rebase-safe
- Visual verification: n/a (host tooling, no rendered pixels changed)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Findings for the corruption issues: the bake path is sound; C1 grid is the
  quantiser's flat-fill dither decision (#1641's area), C2–C4 are
  draw/load-side. A pre-load open cannot catch those; they need runtime frames.
- Lease note: the first claim push failed on the #1639 pre-push hook. The
  first diagnosis (stale base) was wrong: the hook's checker fails identically
  (132 problems, RC=1) on clean refs/remotes/github/main — pre-existing doc
  drift, zero failures naming this diff — so the claim and the branch push
  used the documented PSP_LATRO_SKIP_PRE_PUSH=1 escape. An early control that
  read green ran check-doc-index.py directly instead of the hook's checker and
  its RC read the pipe (tail), not the check — both mistakes are recorded so
  the next lane does not repeat them. The red pre-push gate blocks every lane,
  not just this one.
- CWD note: the first version hardcoded repo-root-relative paths and failed
  under the harness (which runs suites from tests/unit); the test now resolves
  the root by probing upward for tools/build_textures.py, the same pattern as
  test_swizzle_parity.c — green from both CWDs, 85/85 suites in the loop.
