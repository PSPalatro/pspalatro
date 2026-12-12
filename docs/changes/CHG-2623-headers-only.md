---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2623-headers-only

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

Once #2606's destination lands (no game-derived file in the tree or its history),
a fresh clone has none of the 20 files `assets/originals/expected.sha256` pins,
and `make -C tests/unit all` fails at the first missing PNG — the issue's
`FileNotFoundError: Jokers_0_0` at `tex_manifest`.

The research on #2623 measured that the host side never needed those pixels:

- the four `#2087` link sets reach `tex_manifest.h`, a 13-line declaration header,
  through `src/card_render_atlas.c:11` and `src/draw_stage_bg.c:4`, and neither TU
  uses a symbol from it;
- no host link set compiles `src/graphics.c`, the only reader of `g_carray_textures`
  (`src/graphics.c:726`);
- the host suites need `tex_geometry.h` (dimensions only, nine sidebar-linking
  suites) and one carray whose source is ours (`test_sidebar_bake` includes
  `tex_sidebar_bg.c`).

## Approach

1. `tools/build_textures.py --headers-only` writes `tex_manifest.h`,
   `tex_manifest.c` and `tex_geometry.h` from `assets/manifest.json` alone, opening
   no PNG. Its optional `--only NAME` also bakes named entries; the tests/unit
   Makefile passes `--only sidebar_bg`, so one run produces both headers and the
   one ours-only carray.
2. The output is marked `PARTIAL BAKE (#2623 ...)` and `--verify` refuses it with
   exit 2 (cannot verify) rather than diffing it against a full regeneration.
3. Host output goes to `build/host-gen/generated`, **not** `build/generated`. The
   root Makefile's full-bake target is `build/generated/tex_manifest.c`, so a
   partial file written there would look up to date to the EBOOT build and be
   linked with most textures missing. `tests/unit` adds `-I../../build/host-gen`.
4. Delete the two unused includes and the four `#2087` order-only prerequisites
   that existed only to supply `tex_manifest.h` to those TUs.
5. Add `scripts/check-host-tests-no-art.sh` (`make check-host-tests-no-art`): it
   copies the working tree source-only, deletes every pinned derived file, asserts
   they are absent and no `build/` came along, runs `make -C tests/unit all`, then
   asserts the headers-only marker, no `build/generated`, and the affected binaries.

Not done deliberately: no placeholder pixels, and no skip rule for absent entries
in `check-asset-geometry` / `check-asset-pipeline` (those still read real PNGs;
`make run` remains red without art — #2623's decision about that is the
maintainer's).

## Tasks

- [x] Add `--headers-only` + `--only` to `tools/build_textures.py`, with a partial-bake marker and a `--verify` refusal
- [x] Delete the unused include in `src/card_render_atlas.c` and `src/draw_stage_bg.c`
- [x] Generate host headers into `build/host-gen/generated`; drop the four dead prerequisites
- [x] Add `scripts/check-host-tests-no-art.sh` and `make check-host-tests-no-art`
- [x] Fix the `docs/card_rendering.md` line citation shifted by the deleted include

## Verification

- [x] `make -C tests/unit all` with all 20 derived files removed: **EXIT=0**, 116 suite binaries
- [x] `test_sidebar_bake`, `test_sidebar`, `test_draw_gameplay`, `test_blinds_builder` run green on the no-art tree
- [x] `make check-host-tests-no-art`: PASS on this branch
- [x] The 20 removed files restored and `shasum -a 256 -c assets/originals/expected.sha256`: 20/20 OK
- [ ] Root `make clean && make` / `make test` were not run: they need the PSP SDK and the game copy, and belong to the release gate

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- `make edit-gate` exits 3 (coverage gap) for `src/draw_stage_bg.c`:
  it is compiled only through the PSP unity build (`main.c` includes it) and no
  host suite links it, which was true before this change. The edit there is the
  deletion of an include that used no symbol from it; there is no behaviour to
  run, and the gate's build stage (`make -j8 dev`) compiles the TU.
- The research measured 588 built binaries on `18500f2e`; this tree's `all` lists
  116 suite targets, and the no-art build produced 116 binaries. The number moved
  with the tree, not with the change.
- The headers-only pass takes ~0.6 s and writes one 128x512 carray; the full bake
  is ~10 s and writes 33 carrays / 35 MB.
- EBOOT builds still use the full bake in `build/generated`; the only root-Makefile
  change is the new `check-host-tests-no-art` target.
- The MBUD/BOOST suites also dropped `-I../../build/generated`, which existed for
  the include that was deleted; both were rebuilt and run green.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
