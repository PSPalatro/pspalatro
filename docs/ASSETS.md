---
type: doc
status: done
area: assets
tags: [assets, reference]
---

# PSPalatro Asset Pipeline

**Current** — The canonical asset pipeline: source art to shipped texture name.
**Last updated:** 2026-12-02 (#2606: `make verify-assets` composes its checks and reports a third
state — could-not-audit — for the parts that need the game-derived art, so a public tree's asset
gate is neither false-red nor falsely green; a game-derived manifest `src` is deferred, not a
finding. Earlier: 2026-09-10, #1331, the runtime deploy moved out of the save directory into the
game directory, one asset root stated in `src/asset_root.h`, and the drift/orphan/limit checks made
to fire; directory map + retired-name table from the #1324 doc-drift pass)

This is the canonical document for how textures get from source art into the
game. Supersedes the earlier pipeline design docs (`docs/ASSETS.md` pre-2026-08-08
content, `docs/archive/texture_pipeline.md` — see their "Superseded" banners).

## Directory map (the real tree)

Every asset directory in this repo and what belongs in it. The two derived directories are listed
too, because the build writes them; they are not committed.

| Path | Holds | Committed? |
|---|---|---|
| `assets/manifest.json` | the only source of truth — 37 entries (32 `carray`, 5 `runtime_png`; every baked entry must be reachable by name — see below) | yes |
| `assets/originals/atlases/` | 512×512 atlas tiles (`Jokers_0_0.png`, …): the `src` for the 16 tile carrays, **generated** from the user's archive by `make assets-from-game` | **no** (not committed) |
| `assets/originals/textures/` | full atlas sheets and runtime PNGs (`ShopSignAnimation.png`); the four build inputs among them are **generated** from the user's archive (see below) | **no** (not committed) |
| `assets/originals/expected.sha256` | one sha256 per game-derived file — the pin `make check-assets-reproducible` compares against (hashes are ours, the art is not) | yes |
| `assets/originals/user-provided/` | art supplied by the user, not generated | yes |
| `assets/generated/ui/` (+ `ui/sidebar/`) | baked UI PNGs — sidebar widgets, pills, panels | yes |
| `assets/generated/svg/` | source SVGs; `assets/generated/svg-out/` is `tools/svg2psp.sh` output | yes |
| `assets/generated/recipes/`, `specs/` | procedural/AI sprite output and vision specs (`tools/gen_sprites.py`, `tools/sprite_loop.py`) — dev inputs: never baked, never deployed | yes |
| `assets/runtime/fonts/` | BMFont `.fnt` + atlas PNGs, copied to the deploy target | yes |
| `build/generated/` | `tex_*.c` + `tex_manifest.{c,h}` — **emitted by the build**, compiled into the EBOOT | **no** (gitignored) |

No gameplay capture is committed anywhere in this repo: `docs/images/` was removed before
publication (#2609, #2611), because a screenshot of the port rendering the game's art is
game-derived content. `scripts/check-assets.sh` walks `assets/` recursively and holds *every* image
it finds to the 512×512 limit, so a screen-sized image cannot be added there as a substitute for a
capture (`[texture_size] ... exceeds 512x512 max`).

### Game-derived inputs — one explicit step (GH #2616)

20 files are generated into `assets/originals/` by one explicit step, and until #2616 nothing
produced them:

| Derived set | Files | Producer |
|---|---|---|
| Atlas tiles | 16 (`atlases/Jokers_*`, `Tarots_*`, `boosters_*`, `Vouchers_*`) | `tools/split_atlases.py`, cells of 71×95 |
| Textures | `textures/BlindChips.png`, `textures/chips.png`, `textures/ShopSignAnimation.png`, `textures/localthunk-logo-512.png` | resampled/copied from the archive's `resources/textures/1x/` |

```sh
make assets-from-game                              # archive at Balatro V0.11/game.love
make assets-from-game LOVE_ARCHIVE=/path/to/game.love
```

`tools/derive_assets.py` reads the needed `resources/textures/1x/` entries out of the `.love`
file into a temporary directory (nothing outside `assets/originals/` is written), splits the four
atlas sheets, and normalises the textures: `BlindChips` is 714×1054 in the archive and is
nearest-neighbour resampled to 346×512; the LocalThunk logo is a LANCZOS downscale to 512×206
(CHG-1751, because the 1390 px source fails to decode at boot); the other two are re-encoded at
their original size. Measured against the pinned hashes: **20/20 identical**.

`assets/originals/expected.sha256` pins one sha256 per derived file, so the claim is checkable
rather than described:

```sh
make check-assets-reproducible
```

It re-derives into a temp directory and compares both `expected.sha256` and the bytes it just
derived.
With no archive present it prints a `SKIP` naming the archive and exits 0 — nothing was judged,
and the absence is not a failure of the tree.

The build never derives these implicitly. `EBOOT.PBP`, `deploy-*` and `generate-assets` fail with
a message naming `make assets-from-game` while a derived file is absent (the Makefile's pattern
rule exists only for missing derived paths, so a warm tree pays nothing). Host unit tests, docs
checks and `make edit-gate` do not need the archive.

`make check-asset-pipeline` makes the same statement, and it runs first: a manifest `src` that is
absent from this derived set is **deferred, never skipped and never passed** — the line names
`make assets-from-game`, plus `LOVE_ARCHIVE=/path/to/game.love` when no archive is in place, and the
check exits 3 (could-not-audit). A wholesale absence (an export has 19 at once) is one deferred line
carrying the count, not one line per file (#2635). The class changed in #2606 — see "What
`verify-assets` says on a tree with no art" below — because every correct public tree has those
entries absent: calling that a finding made the gate red on the tree it ships, while the checker
never sees the pixels the derivation writes, so it could not clear them either. A missing `src` that
is **not** game-derived is still a finding.

The deploy set is read as a declaration, not as a directory listing (#2606). A literal entry in
`scripts/deploy-assets.sh` ships whether or not its bytes are here yet — on a clean public tree
the game-derived ones arrive only after `make assets-from-game` — so the check prints how many
entries are waiting on the derivation and names them. Resolving the list against the files on
disk instead reported `BlindChips.png` and `chips.png`, which `src/` loads by name and the list
declares, as "shipped by no deploy set": a gate failing on the tree it ships. The other direction
is still a finding — a literal entry that is absent and is **not** game-derived names a file
nothing in this tree produces, so a deploy would refuse the required set.

`editions.png`, `shop_bg_pattern.png` and `shop_inner_234x150.png` are **not** in the derived set:
they are ours, written by `tools/generate_ui_assets.py` and compared pixel-for-pixel by
`make check-ui-asset-drift`. They are regenerated when missing, which is why they are not held to
the explicit-derivation rule.

### EBOOT icon and background — ours, generated (GH #2634)

The EBOOT's two media slots come from the project's own SVG pipeline, not the game:

| Slot | PSP size | Source | Output |
|---|---|---|---|
| `ICON0` | 144×80 | `assets/generated/svg/eboot_icon.svg` | `assets/generated/svg-out/eboot_icon.png` |
| `PIC1` | 480×272 | `assets/generated/svg/eboot_bg.svg` | `assets/generated/svg-out/eboot_bg.png` |

Both outputs are committed and are the Makefile's defaults (`EBOOT_ICON_PNG`, `EBOOT_PIC1_PNG`);
the SVG is the source, so deleting an output regenerates it through the same
`tools/svg2psp.sh` rule as the rest of `svg-out/`. The EBOOT build no longer reads the official
press-kit images `assets/ICON0.PNG` or `assets/PIC1.PNG` — game-derived, not committed since
#2609 (#2607, commit `80a1ddac`). A maintainer who holds the licensed art can still build with it
explicitly:

```sh
make EBOOT.PBP PSP_EBOOT_ICON=assets/ICON0.PNG PSP_EBOOT_PIC1=assets/PIC1.PNG   # local, not committed (#2609)
```

**The artifact is checked, not trusted.** `pack-pbp` exits 0 when a media slot is `NULL`, which is
how an icon-less EBOOT would ship silently once the media stopped being mandatory. The Makefile
sets `PACK_PBP` to `tools/pack-pbp-checked.sh`, which packs and then runs
`scripts/check-eboot-icon.py` over the container: an empty or non-PNG `ICON0`/`PIC1` fails the
build (exit 1 — findings; exit 2 — nothing could be read). `make check-eboot-media` runs the same
check by name against `EBOOT.PBP`; `tests/unit/check_eboot_icon_selftest.py` builds PBPs from
bytes to prove the refusal, including the no-icon case.

Dimensions are reported, not enforced: a licensed `ICON0` that is 144×144 (the press kit's size)
packs with a warning, because the failure this check exists to refuse is *absence*. The generated
pair is drawn at the layout sizes in the table.

`make deploy-ppsspp` copies the runtime PNGs into the **game directory**, next to
`EBOOT.PBP` (`ms0:/PSP/GAME/<PSP_BASE>/`; `Makefile` `ASSETS_DST` = `PSP_GAME_DIR`) —
never into `ms0:/PSP/SAVEDATA/PSPALATRO/`, which is player data (`save.dat`,
`settings.ini`; `src/save.h`).

The root is stated once, in `src/asset_root.h`: the Makefile compiles the same value
in (`-DASSET_ROOT=…`, derived from `PSP_BASE`) that it deploys to, so the deploy and the
loader cannot drift apart. `graphics_load_image` tries the working directory, then that
root, then reports the miss by name (`asset_miss` in `debug.log`) — the pre-#1331
five-path probe ladder and its two `SAVEDATA` guesses are gone. Host builds define no
root at all and read from the repo (`HOST_TEST`).

### Reachability — nothing ships that no code can ask for

A `carray` entry is only worth its `.rodata` if the runtime can name it, i.e.
`graphics_load_texture_by_key("name")`. `tools/check_asset_reachability.py` resolves every manifest
entry the way `src/` does — a texture *key* argument (or an element of a string array passed to one),
or `<name>.png` for `role: runtime_png` entries — and fails when a baked entry matches neither.
Literals that are not texture keys do not count, which is the whole point: `"tile"` is a
structured-logging field name and `"chips"` a logging key, so a grep reads both as live (#1327).
Entries marked `"dev_only": true` are exempt and are never baked unless
`tools/build_textures.py --include-dev-only` is passed — that flag is what `tools/sprite_loop.py`
uses for its POC builds. Gate: `make check-reachability`, wired into `make verify-assets`, into the
`tex_manifest.o` recipe (so a dead entry cannot be compiled in), and into
`scripts/pre-merge-check.sh` step 0d.

### Directory names that no longer exist

Older docs used these; `scripts/check-context.sh` rejects them in current docs:

| Retired name | Real location |
|---|---|
| `src/generated/` (retired) | `build/generated/` (uncommitted since CHG-1072) |
| `assets/svg/` (retired) | `assets/generated/svg/` |
| `assets/textures_generated/` (retired) | `assets/generated/svg-out/` |
| `assets/textures/` (retired as a repo path) | `assets/originals/textures/` locally, after `make assets-from-game`; at runtime the game dir (`ms0:/PSP/GAME/PSPalatro/`) |
| `assets/atlases/` (retired) | `assets/originals/atlases/` locally, after `make assets-from-game` |
| `assets/ui_components/` (retired) | `assets/generated/ui/` |

## PSP texture constraints (non-negotiable)

| Constraint | Value | Enforced by |
|---|---|---|
| Max texture size | 512×512 | `tools/build_textures.py` **and** `scripts/check-assets.sh` (both hard fail) |
| Dimensions | power-of-two (padded automatically) | converter |
| Pixel format | ABGR4444 (16-bit) primary; 8888 for fonts/runtime PNGs | converter / loaders — the 16-vs-32-bit choice is a C call-site decision (`graphics_load_texture_from_image[_16bit]()`), not a filename convention |
| Swizzle | GE T-format, 8×8 blocks — 16 bytes per row step (`src/swizzle.c`: `swizzle_fast` / `swizzle_fast_16bit`, plus one copy per texture tool). All four are pinned against each other by `tests/unit/test_swizzle_parity.c` | converter, `make test` |
| Quantisation | ABGR4444 through one implementation: `src/quant.c` for the runtime, `tools/texture_quant.py` for both bakers (already-4444 fast path included; the Bayer pass is a **gradient** tool — a texel equal to its left/up neighbour is a flat fill and takes the exact level, #1641) — pinned by `tests/unit/test_quant_parity.c` | converter, `make test` |
| Alpha | flat opaque colors preferred; 4444 has only 16 alpha levels — semi-transparent fringes render muddy | art guideline |
| Palette | author colors from the 4-bit-representable set (n×17 per channel) — 4444 washes subtle 24-bit shades (fill #EBF6F8 → (238,255,255)); saturated 4-bit-safe colors read correctly on the PSP | art guideline |

The PSP GE rejects NPOT uploads; the converter pads before emitting carrays, so
NPOT *source* art is fine (e.g. `block_chips_52x31.png` is the full 208×124
sheet → 256×128 padded carray). The
old `check-assets.sh` rule that flagged small NPOT reference art was inverted
and has been removed.

## The pipeline (one of each)

```
source art (PNG / SVG / AI-generated)          assets/generated/recipes|specs/*.png, assets/originals/*.png etc.
        │  one line in assets/manifest.json
        ▼
assets/manifest.json  ── the ONLY source of truth (name, src, role, format,
        │               max_dim, atlas, load_key)
        ▼
tools/build_textures.py  ── the ONE build-path converter
                              (it and the legacy hand-baker `tools/convert_assets.py`
                               both import `tools/texture_quant.py`, the single
                               quantisation implementation; that module mirrors the
                               runtime `src/quant.c` and is pinned to it by
                               `tests/unit/test_quant_parity.c` — see #1326)
   • validates: size ≤512, RGBA 8-bit, orphans (unmanifested tex_*.c fail)
   • converts: RGBA → ABGR4444, pow2 pad, 8×8 swizzle
   • emits:    build/generated/tex_*.c + tex_manifest.c/h  ($(TEX_GEN_DIR);
                build/ is gitignored — these are build artifacts, not committed)
   • --verify:  byte-identity vs the existing build/generated/ files, plus an
                orphan check on that dir (`make check-textures`)
   • --selfcheck: round-trip decode check
        ▼
build/generated/tex_*.c  ── compiled into the EBOOT (.rodata, no runtime copy)
        ▼
src/graphics.c  graphics_load_texture_by_key(load_key)
   carray table → filesystem PNG (`{key}.png`) → archive — the ONE loader
```

### Verification (what can fail, and where)

| Check | Command | Catches | Gated by |
|---|---|---|---|
| Drift + orphans | `make check-textures` | `build/generated/*` no longer reproducible from `assets/manifest.json`, or a `tex_*.c` with no manifest entry | `make pre-merge-check` step 0d |
| PSP limits | `scripts/check-assets.sh` | image > 512×512, audio > 2 MB, unsupported source formats | `make pre-merge-check` step 0d, `make generate-assets` |
| Manifest integrity | `scripts/check-tex-manifest.sh $(TEX_GEN_DIR)` | a generated `.c` not referenced by `tex_manifest.c` (#779) | the `tex_manifest.o` recipe — every build that recompiles the manifest |
| Pipeline guarantees | `make check-asset-pipeline` | one of the six guarantees listed below: an SVG source with no output, a generator output missing or off the build graph, a manifest `src` that does not exist, a `.png` name in `src/` that no deploy set ships, a silent `cp ... \|\| true`, or the committed UI PNGs drifting from what the generator produces (#1428) | `make verify-assets`, `make pre-merge-check` step 0d |
| All asset gates | `make verify-assets` | its five parts together — drift/orphans and the UI pixels, reachability, the pipeline guarantees, reproducibility, and the PSP limits — each with its own verdict; see the next section | run it directly |

Exit codes for `--verify`/`--selfcheck`: **0** = pass, **1** = drift/orphan/mismatch,
**2** = cannot verify (no generated dir yet — run `make` first). Exit 2 is deliberately
non-zero: "not checked" must never read as "passed".

### What `verify-assets` says on a tree with no art

Two of its five parts read the game-derived art: `check-textures` rebuilds
`build/generated/` from the manifest's sources, and `check-asset-pipeline`'s third
guarantee asks that those sources exist. On a public tree — no derived art, by
design — neither can be answered. The other three need no art at all:
`check-reachability`, `scripts/check-assets.sh` (the 512×512 and audio limits), and
the UI half of `check-textures`, which runs before the deferral it shares a target
with.

So the run has three possible outcomes, and they are not the same thing:

| Outcome | What it means | Code from the script |
|---|---|---|
| pass | every part ran and passed | 0 |
| findings | a part failed — a real defect | 1 |
| could-not-audit | nothing was found, and at least one part was never judged because the art is absent | 3 |

**Could-not-audit is not a pass, and it is not red either.** Red would report a
defect on a tree that is correct as published — the failure #2606 fixed elsewhere
(`[loads]` failed on the tree it ships) — and green would be the failure this page
warns about twice: a check that passes because the thing it checks was skipped
(`check-assets.sh` exits 1 when a file's dimensions cannot be read; `--verify`
exits 2 for "nothing to verify"). A public clone's asset gate therefore says
`exit 3 — could not audit 2 of 5 parts` and names the one step that changes that
answer. After `make assets-from-game` the same command is 0.

Through make, every non-zero code arrives as **2** — make's own flattening, and
the reason `check-textures`' two halves live in `scripts/check-textures.sh`
rather than in a recipe: a recipe cannot carry three states, so a composed gate
would see a drift finding and a could-not-audit as the same number. The verdict
line printed by the run is the authority; `bash scripts/check-verify-assets.sh`
is the entry with the real code (0/1/2/3), the same split as
`bash scripts/gates/edit-gate.sh` and `make edit-gate`.

`check-assets-reproducible` is the exception, and it is its own check: with no
archive it prints `SKIP`, exits 0, and the table shows it SKIPPED. That is
#2616's decision ("the absence is not a failure of this tree"), inherited here
rather than overruled — `make check-assets-reproducible` is that question's
authority, and this gate does not restate its answer.

### The six guarantees the pipeline checker asserts

`scripts/check-asset-pipeline.py` is the gate that stops the three ways a texture reaches the game
(SVG → `tools/svg2psp.sh`; `tools/generate_ui_assets.py`; `assets/manifest.json` →
`tools/build_textures.py`) from silently disconnecting (#1328). It asserts:

1. every SVG source has an output, or is a documented, reasoned exception
2. the UI generator is in the build graph and every output it declares exists
3. every manifest source file exists on disk — or is game-derived and absent, which this checker
   defers (exit 3) with the derivation named, because it cannot see the pixels the derivation
   would write. A missing source that is not game-derived is a finding
4. every texture the C code loads by name is in the set `make deploy-assets` ships, or is a
   documented test-only load
5. the deploy path still fails loudly — no `cp ... || true`, and no second, silent copy list
6. the UI generator's output is compared against the committed PNGs by pixel, that comparison is
   reachable from the gate and the deploy path, and no build-path target rewrites those PNGs
   (#1428) — the comparator is `tools/check_ui_asset_drift.py`

Its exception list is checked in both directions, so an entry that no longer corresponds to anything
real is itself a failure and the list cannot rot. One entry stands today: `sidebar_bg` — the SVG's
`svg-out` PNG collides on deploy name with the `assets/generated/ui/sidebar/sidebar_bg.png` carray
source and loses on glob order, while the runtime loads the texture as a carray (`TEX_GEN_SIDEBAR`),
never from the deployed file.

**This page is that checker's document of record** (`DOC` in `scripts/check-asset-pipeline.py`):
it fails when this page disappears, when it stops naming the exception above, or when it stops
naming `tools/check_ui_asset_drift.py`. A sentence here is load-bearing — edit it deliberately.

Drift detection is only meaningful against a generated dir the current run did *not*
just produce, which is why it is gated *before* the clean build rather than as a
prerequisite of the default goal (a prereq would run after regeneration and compare
the generator against itself).

### Manifest schema

```json
{"textures":[
  {"name":"block_chips_52x31","src":"assets/block_chips_52x31.png",
   "role":"carray","format":"4444","max_dim":512,"atlas":null,"load_key":"TEX_GEN_BLOCK_CHIPS"}
]}
```

- `role`: `carray` = baked into EBOOT; `runtime_png` = deployed beside EBOOT and decoded at runtime
- `load_key`: the identifier `graphics_load_texture_by_key()` resolves; may be null (name is used)

### Runtime load paths (what still exists, and why)

| Path | When | Notes |
|---|---|---|
| carray (`tex_*.c`) | manifest `role=carray` | pre-swizzled, .rodata, zero copy — the standard path |
| filesystem PNG | manifest `role=runtime_png`, or key not in carray table | stbi decode + pow2 pad at runtime |
| archive (Balatro.exe / game.love) | original Balatro art | read via libzip at boot; keep — converting to carrays would bloat the EBOOT (~8.5 MB saved by NOT baking archive duplicates) |

### Adding a texture (the whole job)

1. Drop the PNG into an assets dir (AI/procedural output goes to `assets/generated/recipes/` or `assets/generated/specs/`)
2. Add one line to `assets/manifest.json`
3. `make verify-assets` (regenerates, then verifies drift/orphans + PSP limits)
4. Reference it in code via `graphics_load_texture_by_key("<load_key>")`

That's it. Size/format/pow2 violations are refused by the converter — a 900px
sprite fails with a message instead of silently rendering wrong.

### AI / generated sprites

`tools/gen_sprites.py` emits PSP-safe sprites (procedural, stdlib-only, has
`--validate`/`--selfcheck`) into `assets/generated/recipes/` — those are just normal
manifest `src` inputs. The standalone `sprite_poc/` program verifies render
fidelity on-device (emulator) by dumping its own framebuffer; it reads its file
list from the manifest (`sprite_poc/gen_filelist.py`).

`tools/sprite_loop.py --reference <png>` redraws a real game asset as PSP-native
flat pixel art ("redraw, don't scale"): the reference's top-K opaque colors
(K = the recipe's color-slot count) are extracted by pixel count and ordered
darkest→lightest, then mapped onto the recipe's roles (slot 0 = rim/outline …
last = highlight/center). The canvas follows the reference's dimensions unless
`--size` is given. A fidelity check then compares the redraw's palette against
the original's top-K colors (per-channel ±32 tolerance, plus a flatness limit
of K+2 distinct opaque colors) and fails the run if the redraw strays.

`tools/sprite_loop.py --spec <spec.json> [--reference <png>]` renders from a
vision-produced STRUCTURE spec (canvas + grid of cells + cell shape/layers),
fixing the v2 weakness that geometry was never analyzed: a vision agent measures
the reference and the loop draws exactly that. Cell shapes: `rounded_rect_frame`
(1px hollow outline, stepped 3×3 corner cutouts), `rounded_rect_solid`
(concentric ring bands rim/border/band/highlight + fill, corner radius),
`circle` (rim/band/inner/center rings), and the measured Balatro chip via
`corner_cuts` + `rings_side` (stepped-corner silhouette with per-side rings).
`center_icon` overlays a dot/star/star4 at each cell center, and a `"none"`
background yields a fully transparent canvas. `--analyze <png>` writes the
spec-request prompt for the vision agent to
`assets/generated/specs/<name>.spec-request.txt`. With `--reference`, a structure
check verifies the spec canvas == reference dims (hard fail) and reports grid
math + redraw color count.

## Render regression harness

```sh
make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 deploy-ppsspp
```

Boots to the menu, dumps the framebuffer at frame 180 to
`ms0:/PSP/GAME/PSPalatro/frame_base.raw` (480×272 RGBA, 522,240 bytes), exits.
Used to pixel-verify refactors: capture before, capture after, compare sha256 /
`magick compare -metric AE`. `DEBUG_WARP_STAGE` jumps to other screens;
`game_util_rng_seed` (ifdef-gated) makes shop/blind captures deterministic.

## What was deleted (don't look for it)

- `tools/svg2psp.py`, `scripts/build-assets.sh`, `scripts/svg-to-psp.sh` — Morton 4×4 swizzle toolchain, dead (the game only uses 8×8)
- `assets/generated/svg-out/*.tex` — 9.7 MB unreferenced
- `src/main.d` from git tracking — generated dependency file (regenerated by every build)

## Related

- PSP swizzle width limit notes: `docs/archive/texture_pipeline.md`
- Change records: `docs/changes/CHG-005-sprite-poc.md`, `docs/changes/CHG-006-asset-pipeline-standardisation.md`, `docs/changes/CHG-007-sprite-loop.md`

## See Also

- [[docs/texture-mapping|Texture Mapping]]
- [[docs/texture-visual-check|Texture Visual Check]]
- [[docs/architecture/game-systems|Game Systems]]
