---
type: doc
status: done
area: project
tags: [ui,asset,pipeline,2026,09,10]
---
> **Citations are as-of this record's date.** Some `file:line` references below name code that has
> since moved or been removed — that is what the record is about. They are not stale references
> and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# UI & Asset Pipeline Audit — 2026-09-10

**Auditor:** orchestrator (asset/UI analysis session)
**Date:** 2026-09-10
**Base:** `github/main` @ `1ffbd14c` (worktree `analysis/ui-asset-pipeline`)
**Source:** full-pipeline analysis of asset generation (`tools/`, `assets/`), runtime asset loading (`src/graphics*.c`, `src/archive.c`), and UI construction (`src/ui/`, `src/screen/`)
**Method:** three parallel read-only deep-dives (generation pipeline / runtime loading / UI construction), followed by independent re-verification of every HIGH finding by the orchestrator against the source. RESEARCH ONLY — no implementation code was modified, nothing was built.

**Severity:** **HIGH** = will cause a defect, blocks work, or a stated guarantee is false | **MEDIUM** = latent risk, cost multiplier, or misleading signal | **LOW** = hygiene

**Verification:** every finding below marked ✓ was re-checked by the orchestrator directly (`file:line` read or grep), not accepted from the sub-analysis. Findings marked *[reported]* were confirmed by one analysis pass only. Items marked *[inferred]* are reasoning, not observation.

---

## 1. Summary

The asset system has three good ideas, each sabotaged by an unfinished migration: a hermetic build-time texture baker, a refcounted runtime asset layer, and a declarative UI tree with a real layout engine. In all three cases the **new mechanism exists, is documented as authoritative, and is not what actually runs** — while the old mechanism it was meant to replace is still fully wired up.

Three properties hold across the whole area:

1. **Every guarantee in the docs is unenforced.** Byte-identical converters, drift FAILS the build, one manifest / one converter / one loader, a name-to-handle cache, refcounted assets that never double-load. All are written down; none are true, and nothing fails when they stop being true.
2. **Nobody can answer "where does this asset come from?"** Four mechanisms deliver textures (ELF carrays, `.love` zip, loose PNGs, embedded fonts), the manifest describes only two of them, and the loader probes five candidate paths at runtime because deploy and loader disagree about the asset root.
3. **State is global, single-instance, and unowned.** Textures, focus, IDs, pool slots and screens are all process-wide singletons with no lifecycle owner, which is why exhausting any of them is a crash rather than a degraded screen.

**Indicative scale:** 50 manifest textures (46 carray / 4 runtime PNG) delivered by 4 mechanisms; **12–14 carrays baked into the EBOOT that no code loads**; ~485 hard-coded node geometry assignments in the UI layer; 342 references to one focus model, 216 to a second, 77 to a third, bridged by a 5-integer magic table.

| # | Finding | Sev | Area | Ver |
|---|---------|:---:|------|:---:|
| G1 | Two texture bakers emit different pixels; code claims byte-identical | HIGH | Gen | ✓ |
| G2 | Orphan-carray guard hardcodes a directory that does not exist | HIGH | Gen | ✓ |
| G3 | Drift detection documented as a build gate; it is an optional target | HIGH | Gen | ✓ |
| G4 | `--verify`/`--selfcheck` default to a non-existent directory (crash) | HIGH | Gen | ✓ |
| G5 | 5 of 16 SVG sources have no built output; the real source is another generator | HIGH | Gen | ✓ |
| G6 | SVG-derived textures bypass the manifest and load by filename | HIGH | Gen | ✓ |
| G7 | 12–14 carrays baked into the EBOOT that nothing loads | HIGH | Gen | ✓ |
| G8 | `load_key` is dead metadata, and the docs define it wrongly | MED | Gen | ✓ |
| G9 | Three validators; the wired one reports failure as "not available — skipping" | MED | Gen | ✓ |
| G10 | Generation is not hermetic; a generator writes into `assets/originals/` | MED | Gen | ✓ |
| G11 | Any PNG anywhere under `assets/` triggers a full 46-carray rebake | MED | Gen | ✓ |
| G12 | Four asset-directory spellings; the "canonical" doc is the most stale | MED | Gen | ✓ |
| L1 | The refcounted asset layer (`src/asset.c`) has zero callers | HIGH | Load | ✓ |
| L2 | The same asset is decoded twice; nothing prevents duplicate loads | HIGH | Load | ✓ |
| L3 | No memoization; the documented `tex_get()` cache has no implementation | HIGH | Load | ✓ |
| L4 | No VRAM residency; telemetry reports main-RAM bytes as "texture_vram" | HIGH | Load | ✓ |
| L5 | No eviction path; the 96-slot cap fails silently | HIGH | Load | ✓ |
| L6 | 16-bit archive loader leaks the decoded image on failure | HIGH | Load | ✓ |
| L7 | First-use texture loads happen mid-draw-frame | MED | Load | *[reported]* |
| L8 | The byte counter is not a usable budget signal | MED | Load | ✓ |
| L9 | 8888 vs 4444 format choice is ad hoc per call site | MED | Load | *[reported]* |
| L10 | Swizzle logic exists in three copies; two are byte-identical | MED | Load | ✓ |
| L11 | libzip return values unchecked on the archive path | MED | Load | *[reported]* |
| L12 | No agreed asset root: 5-path runtime probe, 7-path archive probe | MED | Load | ✓ |
| U1 | Layout engine is decorative — every screen overwrites its output | HIGH | UI | ✓ |
| U2 | Three focus models bridged by magic userdata integers | HIGH | UI | ✓ |
| U3 | Pool exhaustion aborts in release; 32 of 35 allocs unchecked | HIGH | UI | ✓ |
| U4 | Node text is a borrowed pointer into a 128-slot ring buffer | HIGH | UI | ✓ |
| U5 | Screens build themselves inside their own draw function | HIGH | UI | ✓ |
| U6 | The declarative `specs/` layer and its diff engine are dead in production | HIGH | UI | ✓ |
| U7 | Shared focus list is overwritten by any screen that rebuilds it | MED | UI | *[reported]* |
| U8 | `ui_find_by_id` ignores its root; IDs are a global namespace | MED | UI | ✓ |
| U9 | Per-frame state sync by recursive string lookup | MED | UI | ✓ |
| U10 | Per-screen construction duplicated; the shared helper is bypassed | MED | UI | ✓ |
| U11 | Layout geometry is coupled to baked texture pixel dimensions | MED | UI | ✓ |
| U12 | Subpage helper hardcodes main-menu focus and a screen blacklist | MED | UI | ✓ |
| U13 | Two pools share the `ui_pool_` prefix | LOW | UI | ✓ |
| U14 | Unity-build include order is load-bearing | LOW | UI | ✓ |

### 1.1 Line applicability — which findings are already fixed elsewhere

This audit was cut from `github/main` @ `1ffbd14c`, but `project-isolation/psp-self-contained` is the line under active development. Every headline finding was therefore re-checked against **both** lines. Two of them are **already fixed on isolation and still broken on main** — stranded fixes, not open work:

| Finding | `github/main` | `project-isolation/...` | Note |
|---|---|---|---|
| **U3** pool exhaustion | **aborts** — live `assert` at `ui_pool.c:46`, cap 384 | **fixed** — `return NULL;  // #1252: graceful NULL`, cap 512 | #1252 closed 2026-09-07 as *"Fixed in 236e09c1"* — that commit is **not** an ancestor of `main`, `developer`, or `origin/main` (isolation line only). The fix is *also* sitting unreviewed in **open PR #1269** (branch `issue/1252-ui-pool-null` → `main`, commit `0f1bf41e`). Closed as fixed while the fix was unmerged. |
| **L12** asset root | 5-path probe incl. 2 `SAVEDATA` fallbacks | `SAVEDATA` probe paths removed entirely (0 matches) | the deploy half (`ASSETS_DST` → `SAVEDATA`) still stands on both lines |

Everything else behaves the same on both lines, and was checked rather than assumed: the manifest is identical (50 textures, 46 carray / 4 runtime PNG, `atlas` set on **0**), `src/asset.c` is dead on both, `graphics_procedural.c` is 537 lines with `tex_get()` unimplemented on both, `build_textures.py` has no dithering on either, `check-textures` is a prerequisite of nothing on either, and the UI markers agree within ±1 (three focus models at 366/216/77, `position_nodes()` still called directly after `ui_layout()`).

**Consequence for triage:** these two should not be filed as new work — they belong to the divergence problem (#1315) and to #1252's own thread. The other 34 findings are live on the line the project is actually developing, and are what the issues below cover.

---

## 2. Asset generation

### G1 — Two texture bakers that emit different pixels, documented as byte-identical · HIGH ✓
`tools/build_textures.py:66` claims *"Conversion (byte-identical to tools/convert_assets.py)"*. It is not: `build_textures.py:72-74,157` quantises with plain `>> 4`, while `convert_assets.py:75-85,140` applies **Bayer 4×4 ordered dithering** first. The runtime archive decoder matches the *dithered* variant (`src/graphics.c:599` `convert_8888_to_4444_dithered`, used at `:684`).

So build-baked carrays and runtime-decoded PNGs quantise differently, and the same source art baked by the other tool produces visibly different banding on gradients. `docs/card_rendering.md:1004` instructs developers to use that other tool.

**Consequence:** "why does this gradient band differently from that one" has no answer in the code, and regenerating with the documented tool silently changes pixels.

### G2 — The advertised orphan guard is a no-op in the build · HIGH ✓
`tools/build_textures.py:44` sets `GEN_DIR = REPO_ROOT / "src" / "generated"` — a directory that **does not exist in this tree**. `orphan_check(entries)` (`:215-223`) takes no directory argument and globs that module constant, so it always finds zero files and never fires. The Makefile passes `--gendir build/generated` (`Makefile:73`) to a flag the orphan check ignores.

The comment at `Makefile:76-79` states this guard *"hard-fails the build instead of silently re-wasting ~1.85 MiB."* It does not. Only `scripts/check-tex-manifest.sh:12` (which does honour its argument) performs any check, and it is not on the build path (see G3).

### G3 — Drift detection is documented as a build gate; it is an optional target · HIGH ✓
`docs/ASSETS.md:39-40`: *"--verify: byte-identity vs committed generated files (wired into the build as `make check-textures` — drift FAILS the build)"*.

Verified chain: `Makefile:33` `all: deploy-ppsspp`; `Makefile:272` `.DEFAULT_GOAL := all`; `Makefile:336-338` `deploy-ppsspp: deploy-assets` + `PSP_DIR=` + `deploy`. `check-textures` appears only at `:87` (its own rule) and `:634` (a `.PHONY` list). **Nothing depends on it.** Drift fails only if a developer remembers to type the target.

The same doc (`:73`) tells users to run a *"`make assets`-equivalent"*; no `assets` target exists (the real one is `generate-assets`, `Makefile:556`).

### G4 — Standalone verification commands crash on a fresh checkout · HIGH ✓
`tools/build_textures.py:22` documents `--verify` as *"diff vs src/generated/, writes nothing"*, and `:373` defaults `gendir` to that same module constant. With `src/generated` absent, the `iterdir()` at `:270-271` raises `FileNotFoundError`. The Makefile passes an explicit `--gendir` (`:88`), so only the documented ad-hoc path is broken — and a developer who "verifies" that way learns nothing.

### G5 — Five SVG sources have no built output; the real source is a different, unwired generator · HIGH ✓
16 SVG sources are tracked under `assets/generated/svg/`; only **11** outputs exist in `assets/generated/svg-out/`. Missing: `shop_panel`, `sidebar_bg`, `sidebar_blind_select`, `sidebar_ingame`, `sidebar_shop`.

The sidebar texture actually shipped does **not** come from the SVG: `assets/manifest.json:19` sources it from `assets/generated/ui/sidebar/sidebar_bg.png`, produced by `tools/generate_ui_assets.py` — which is referenced by the Makefile **zero** times (`grep -c generate_ui_assets Makefile` → `0`).

**Consequence:** editing `sidebar_bg.svg` has no effect and produces no error. The real input is the un-versioned output of a hand-run script. `tools/svg2psp.sh:4` documents yet another output directory (`assets/textures_generated/`) than the one it writes (`:27-28`).

### G6 — SVG-derived textures bypass the manifest entirely · HIGH ✓
`src/draw_core.c:456-467` loads `blind_panel_small.png`, `social_x.png`, `language_globe.png`, `b_button.png` and `rarity_{common,uncommon,rare,legendary}.png` via `graphics_load_texture()` — a third load path. **None of these names appear in `assets/manifest.json`** (verified absent). They reach the device only because `deploy-assets` copies whatever happens to be on disk (`Makefile:249`), with the copy's failure suppressed: `cp assets/generated/svg-out/*.png $(ASSETS_DST)/ 2>/dev/null || true`.

**Consequence:** a fresh clone can ship an EBOOT missing blind panels / rarity badges / B-button art, and the only symptom is the magenta checkerboard fallback discovered by playing.

### G7 — 12–14 carrays are baked into the EBOOT and never loaded · HIGH ✓
Independently re-derived (manifest carray names vs string literals in comment-stripped `src/`):

**12 with no literal at all:** `coin`, `enemy`, `player_ship`, `powerup`, `demo_sprite`, `heart`, `gem`, `chip`, `chip_green`, `chips_block`, `joker_card`, `chip_blue`.
**2 more dead by effect:** `tile` appears only as a `debug_log_event` category label (`src/draw_gameplay.c:672,674`), and `chips` only in a **commented-out** registration (`src/asset.c:157`).

Nothing checks the manifest→code direction: `scripts/check-tex-manifest.sh:24` proves each generated `.c` is `#include`d by `tex_manifest.c`, not that any *name* is used. The sprite-POC asset set is compiled into the shipping EBOOT permanently, with no mechanical answer to "do we still need this".

### G8 — `load_key` is dead metadata, defined wrongly in the docs · MED ✓
Of 50 manifest entries, `load_key` is set on 15 and `null` on 35, and **nothing reads it** — the runtime key is the manifest `name` (`src/graphics.c:964-965,969` `strcmp(ct->name, load_key)`). `docs/ASSETS.md:59` describes it as *"the identifier `graphics_load_texture_by_key()` resolves"* and `:54` shows an example (`"load_key":"TEX_GEN_BLOCK_CHIPS"`) in a format no real entry uses. `"load_key": "TEX_GEN_COIN"` reads like an exported symbol; `grep TEX_GEN_COIN` finds nothing. Two names for one concept, one of them fictional.

`atlas` is likewise present in every entry and **set on 0 of 50** — the manifest advertises an atlas mechanism nothing uses.

### G9 — Three validators; the wired one launders its own failure · MED ✓
`Makefile:564`: `@bash scripts/check-assets.sh 2>/dev/null || echo "  check-assets.sh not available — skipping"`. A **non-zero exit means violations were found** — and it is reported to the developer as "not available — skipping". The script never gates anything. Its own limits disagree three ways: header says *"max 256x256"* (`:5`), the test is `> 512` (`:72`), the message says *"exceeds 1024x1024 max"* (`:73`). It also scans all of `assets/` including `assets/originals/` archive art that is never PSP-bound, producing false positives.

Three overlapping validators exist (`scripts/check-assets.sh`, `tools/build_textures.py`, `scripts/check-tex-manifest.sh`); **zero** gate a build.

### G10 — Generation is not hermetic · MED ✓
`tools/split_atlases.py:7-9` reads from `Balatro V0.11/game_unpacked/...`, which `.gitignore` excludes — the atlas source is **unavailable on a fresh clone**, while its outputs are committed (`assets/originals/atlases/`, 16 files). On a missing source it prints `[SKIP]` and continues with **exit 0** (`:23-25`) — a silent no-op that looks like success.

`tools/generate_ui_assets.py` writes into `assets/originals/` — a generator writing into the tree named "originals" — and those paths are then manifest *sources* (`assets/manifest.json:33-34,40`). Pillow is an unpinned hard dependency (`build_textures.py:37-40`, `convert_assets.py:16-20`); there is **no** `requirements.txt` or `pyproject.toml`.

**Consequence:** "regenerate everything" cannot exist as an instruction, and no fresh checkout can reproduce the committed atlas or sidebar inputs.

### G11 — Staleness is inverted: half the pipeline over-triggers, half never validates · MED ✓
The carray rule's prerequisites are `assets/manifest.json tools/build_textures.py $(shell find assets -name '*.png')` (`Makefile:57-59`). Any PNG added anywhere under `assets/` — including gitignored `assets/user-provided/` — forces a full 46-carray rebake. Conversely, the SVG→PNG relationship has **no** staleness check at all: nothing compares an SVG to its output, and there is no `--verify` analogue for `svg-out`. A stale PNG deploys silently and permanently.

### G12 — Four asset-directory spellings; the "canonical" doc is the most stale · MED ✓
Live and documented paths for generated output: `src/generated/` (docs and several tools), `build/generated/` (**the real one**, `Makefile:50-51`, moved by CHG-1072), `assets/generated/svg/` (real), `assets/svg/` (`src/graphics_api.h:165`, stale comment), `assets/textures_generated/` (`tools/svg2psp.sh:4`).

Doc drift, all verified:
- `docs/ASSETS.md:38,43` — emits/compiles `src/generated/tex_*.c`. Wrong; it is `build/generated`.
- `docs/texture_pipeline.md:90` — *"35 textures"*. The manifest has **50 entries / 46 carrays**.
- `docs/ASSETS.md:16` — swizzle is *"the only swizzle in the repo"* (8×8). `.opencode/skills/psp-rendering/references/texture-loading.md:10,14` describes a 16-pixel-wide block layout that `.opencode/skills/psp-texture-rendering/SKILL.md:92` itself declares *"found to be incorrect … has been removed"*. The code agrees with 8×8.
- `.maestro/playbooks/asset-pipeline.md:10,12` — *"ABGR32 or CLUT4/8 format"* (the pipeline is ABGR4444 only) and *"VRAM budget: approx 8MB for all textures"* (the PSP has **2 MB**). It also never mentions `build_textures.py` or `manifest.json`.
- `docs/card_rendering.md:1004,1007` — points at `tools/convert_assets.py` and `src/generated/tex_manifest.h`.
- `.opencode/skills/psp-shop-system/SKILL.md:677-679` — claims `generate_ui_assets.py` emits carrays into `src/generated/`. Doubly wrong.

**Consequence:** three of the four in-repo "how do I add a texture" guides send a developer to a dead tool, a dead directory, or a wrong swizzle.

> **Correction to an earlier working note:** `make bake` **does** exist (`Makefile:546`, `bake: scripts/bake_frames.c`) — it bakes animation frames, not textures. The playbook's error is using it for the texture workflow, not citing a phantom target.

---

## 3. Runtime asset loading

### L1 — The refcounted asset layer has zero callers · HIGH ✓
`asset_load` / `asset_unload` are declared (`src/asset.h:49,55`) and fully implemented (`src/asset.c:88-143`) with **no caller anywhere in the repo** (grep excluding the file's own definitions). `asset.h:8-9` promises *"Refcount tracker: load/unload, never double-load"* and *"Load-on-demand for dynamic textures"*; `ASSET_LAZY`/`ASSET_DYNAMIC` (`asset.h:32-33`) are never assigned. Only `asset_init()` (`src/main.c:265`) and `asset_register_boot_textures()` (`:306`) run — populating a table nothing consumes. The per-frame load budget is listed as *"future work"* (`asset.h:22`) and was never started.

**Consequence:** the cache, eviction and refcounting that `asset.h` describes do not exist. A developer who calls `asset_load()` gets a second, divergent loading path.

### L2 — The same asset is decoded twice; nothing prevents it · HIGH ✓
`BlindChips.png` is loaded at `src/draw_core.c:357` **and** again at `src/ui/ui_builders.c:149` (`get_blind_chips_tex()`) — two independent `stbi_load` decodes, two swizzles, two pool slots, two handles that can disagree. Both entries are `role: runtime_png` in the manifest, so this is a genuine duplicate, not a format alias. Editions art has the same shape: `ui_builders.c:180` loads `editions.png` while the card path draws editions from `TEX_ENHANCERS` (`src/card_render_atlas.c:149-152`).

### L3 — No memoization; the documented cache was never written · HIGH ✓
`graphics_load_texture_by_key` (`src/graphics.c:966`) re-resolves from scratch on every call and linearly scans all 46 carray entries per key (`:968-977`) — `shop_tex_init()`'s 18 keys cost ≈828 `strcmp`s. Instead of a cache, four ad-hoc guards exist: `g_shop_tex_inited` (`draw_gameplay.c:611-615`), `tile_loaded` (`:639-643`), `s_editions_tex == -2` (`ui_builders.c:176-184`), `g_crt_overlay_tex == -2` (`draw_core.c:809-821`).

`src/graphics_procedural.c` ends at line **537** with a block comment describing *"Simple name-to-handle cache … cached for subsequent calls … Usage: int h = tex_get("Enhancers");"* — **and no implementation follows it**. A documented API that does not exist.

### L4 — Textures are not in VRAM, and the telemetry mislabels them · HIGH ✓
`struct Texture` holds a `uint8_t *data` (`src/externs.h:32-39`) from `malloc`/`memalign`, handed straight to `sceGuTexImage(0, w, h, w, g_textures[texture].data)` (`src/graphics.c:1062-1063`) with no VRAM allocation, copy or `sceGuTexFlush` anywhere. Yet `src/debug_state_dump.c:107` reports this as **`texture_vram: %d bytes`**.

**Consequence:** the binding constraint is main RAM, not the 2 MB of VRAM the docs discuss; a memory investigation chases VRAM that is not being used. Whether GE reads from main RAM carry a real performance cost is *[inferred]* unmeasured — no code path copies to VRAM.

### L5 — No eviction path; the 96-slot cap fails silently · HIGH ✓
`MAX_TEXTURES` is 96 (`src/externs.h:30`). `graphics_destroy_texture` (`src/graphics.c:996-1006`) is called **only** from the dead `asset.c` (verified: `asset.c:68,109,137`), so slots are consumed for the process lifetime: ~30 boot handles + fonts + 16 tiles + 18 shop/sidebar + procedurals. When the table fills, loaders return `-1` with a `stderr` line and at best a `debug_log_event` (`graphics.c:742-746,755`), and `graphics_load_texture` is explicitly silent — its own comment says *"silent fail — textures missing from archive are expected"* (`:950-952`). Slot count appears in no telemetry.

**Consequence:** exhaustion renders as missing or blank art with no on-screen signal — "why is this icon gone" is undebuggable from `debug.log` unless you already suspect the cap.

### L6 — The 16-bit archive loader leaks the decoded image on failure · HIGH ✓
```c
// src/graphics.c:853-863
int texture_slot = graphics_load_texture_from_image_16bit(&image, start_x, start_y);
if (texture_slot == -1)
    return -1;                  // <- image.data never freed
graphics_destroy_image(&image);
```
Every sibling loader frees on all paths (`graphics.c:848-850`). The failure trigger is `MAX_TEXTURES` reached or `malloc` failure (`:647-661,671-674`) — **exactly when memory is scarce**. Each failed load leaks `w*h*4` bytes.

**Consequence:** on a texture-budget-exhausted device, repeated screen entries leak progressively and can turn a soft miss into an OOM.

### L7 — First-use loads happen mid-draw-frame · MED *[reported]*
`shop_tex_init()` is called from `draw_screen_chrome()` (`src/draw_gameplay.c:851`), itself called from per-frame screen draws (`src/screen/ingame.c:802`, `blinds.c:804`, `shop.c:196,923,935`). Its first invocation blocks a draw pass on ~18 synchronous archive decodes and swizzles. Same for the CRT overlay (`draw_core.c:813-818`) and editions/BlindChips on first collection draw. `src/asset.c:8` states it plainly: *"sceIo is synchronous (all loads block)"*. `tile_load()` was deliberately preloaded at boot (`src/main.c:336`) — the pattern was not applied to sidebar/shop.

### L8 — The byte counter is not a usable budget signal · MED ✓
`graphics_load_image_from_archive` adds `image bytes + file_size` then immediately subtracts `file_size` (`src/graphics.c:410-414`) — a transient spike of the whole compressed file. The counter mixes decoded intermediates with live textures, counts 8888 and 4444 identically, and never decrements for carray slots (`owns_data=false`, `:997-1002`) though it increments for them on load (`:762-770`). No peak watermark. It only ever grows and overstates at load boundaries.

### L9 — Format choice is ad hoc per call site · MED *[reported]*
The generic `graphics_load_texture` produces `GU_PSM_8888` (`graphics.c:948-957`); fonts are deliberately 8888 for alpha (`:327-329`); 8BitDeck tiles use 8888 (`draw_core.c:304,312`); everything else 4444. A `by_key` miss that falls through to the filesystem path **doubles** that texture's footprint. Nothing states the intended format per asset.

### L10 — Swizzle logic exists in three copies · MED ✓
Runtime `swizzle_fast` (`graphics.c:779-807`) and `swizzle_fast_16bit` (`:813-841`) are **byte-identical modulo the function name** (verified by diff). The bake reimplements the same 8×8-block layout in Python (`tools/build_textures.py:77-89`). The C/Python pair must be changed in lockstep by hand; no test pins them together — `--selfcheck` (`build_textures.py:24`) only checks a first-pixel round-trip.

**Consequence:** a future swizzle change to one copy silently corrupts an entire asset class with no build error.

### L11 — libzip return values unchecked · MED *[reported]*
`archive_load_file_entry` calls `zip_fopen`, then `zip_fread(f, buffer, *file_size)` and `zip_fclose(f)` with **no NULL check on `f`** and no check of bytes read (`src/archive.c:114-116`). A missing entry reports size 0 (`:121-128`), indistinguishable from an empty file. The buffer is then passed to `stbi_load_from_memory` (`graphics.c:399-409`), so a corrupt entry can yield garbage rather than the intended fallback.

### L12 — No agreed asset root · MED ✓
`graphics_load_image` probes **five** candidate paths per file (`src/graphics.c:429-446`): the name as given, `ms0:/PSP/SAVEDATA/PSPALATRO/{f}`, `ms0:/SAVEDATA/PSPALATRO/{f}`, `ms0:/PSP/{f}`, `ms0:/{f}`. The comment at `:424` says *"The PSP's fopen CWD may not match where assets are deployed"* — the mismatch is papered over inside the loader. `archive_open` repeats the pattern with seven attempts (`src/archive.c:15-23`).

Meanwhile assets are deployed into the **save directory** (`ASSETS_DST` → `SAVEDATA/PSPALATRO`, `Makefile:241`), while `docs/ARCHITECTURE.md:571` states the filesystem origin is the game dir — and `docs/ARCHITECTURE.md:563` calls the whole thing *"Asset Loading — Single Source of Truth"* listing four origins, **omitting the ~50 compiled-in carrays** entirely.

**Consequence:** every genuinely missing file costs 5 blocking `fopen`+decode attempts; asset deployment collides with the save-isolation work (#1302/#1316); the architecture doc describes a model that does not exist.

---

## 4. UI construction

Sizes: `ui_builders.c` 1752, `ui.c` 1330, `ui_run_setup.c` 1213, `ui_def.c` 717, `ui_settings.c` 708, `sidebar.c` 645, `ui_common.c` 284, `ui_pool.c` 82.

### U1 — The layout engine exists and is systematically overridden · HIGH ✓
`src/ui/ui_run_setup.c:1039-1042` calls `ui_layout(g_run_setup_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT)` and then immediately `position_nodes()` (`:729-1020`) under the comment `// Fix positions`. That function performs **112 absolute `x/y/w/h` assignments** and **29 `ui_find_by_name()` lookups**, including index-walking into grandchildren (`n->children[c]->children[gc]->x = ...`), with rects copied verbatim between sibling nodes (`:737` `rs_panel`, `:745` `rs_panel_bg`).

Across the UI layer there are **~485 `->{x,y,w,h,min_w,min_h} = <literal>` assignments** (`sidebar.c` 142, `ui_run_setup.c` 112, `ui_builders.c` 39, `blinds.c` 29) against 486 in the whole `src` tree — i.e. essentially all hard-coded node geometry lives in the UI.

The engine itself is real (`ui.c:159-220` hbox, `:222` vbox, `:320` `ui_layout`; `ui.h:46` margins, `expand_w/h`, `halign/valign`). It is simply not the source of truth at runtime.

### U2 — Three focus models bridged by magic integers · HIGH ✓
Counts across `src`: `ui_anim.highlighted_item` **342 references in 20 files**, `input_focused_zone` **216**, `g_focused_node` **77**. The bridge is `ui_sync_overlay_focus()` (`src/ui/ui.c:1123-1170`) with `int focus_ud[] = {821, 831, 850, 860, 841};` and the comment `// 821=deck, 831=stake, 850=PLAY, 860=Back, 841=seed`. Tree navigation is used in only 3 files. `src/ui.h:217-221` documents the duality in the API itself: *"bridges legacy highlighted_item with tree g_focused_node"*.

**Consequence:** a new screen must implement its move/click path twice and register its IDs in a `switch`; missing either yields the exact invisible/1-frame-late cursor bug `ui.h:218-219` records as fixed.

### U3 — Pool exhaustion aborts in release builds; 32 of 35 allocations are unchecked · HIGH ✓ *(main only — fixed on isolation, see §1.1)*
```c
// src/ui/ui_pool.c:44-48
if (g_free_head < 0) {
    LOG_WARN("UI NODE POOL EXHAUSTED (%d/%d)", g_pool_used, POOL_CAPACITY);
    assert(!"UI node pool exhausted — increase POOL_CAPACITY");  // #329
    return NULL;
}
```
**`NDEBUG` is never defined** anywhere in the repo (verified across `*.c`, `*.h`, `Makefile`, `*.mk`) — so that `assert` is live in release PSP builds. Of 35 `ui_create`/`ui_pool_alloc` assignment sites, only 3 are null-checked within ±3 lines; the unchecked set includes the widget builders themselves (`ui.c:830,839,849,939`), plus `screen/blinds.c:93,106,179`, `screen/shop.c:1150,1169`, `screen/stats.c:88`.

Capacity is quoted **three different ways**: the truth is `POOL_CAPACITY` 384 (`ui_pool.c:20`); the debug overlay prints `peak %d/512` (`draw_core.c:765`, whose comment says *"capacity is POOL_CAPACITY (512)"*); and the state dump appends `ui_pool_capacity: 256` (`debug_state_dump.c:110`).

**Consequence:** #1269-style exhaustion is a hard abort or a NULL deref, never a degraded screen — and a tester reading the on-screen peak compares it to 512 or 256 while the real ceiling is 384.

### U4 — Node text is a borrowed pointer into a 128-slot ring · HIGH ✓
`src/ui.h:58` `const char *text;` (non-owning); `ui_button`/`ui_label` assign `n->text = text;` with **no copy** (`ui.c:858-871,873-886`). Formatted text comes from a global ring:
```c
// src/ui/ui_builders.c:1375-1400
#define UI_POOL_SLOTS 128
#define UI_POOL_STR_LEN 64
static char g_ui_pool[UI_POOL_SLOTS][UI_POOL_STR_LEN];
g_ui_pool_idx = (g_ui_pool_idx + 1) % UI_POOL_SLOTS;   // ui_pool_fmt
buf[63] = ' ';                                        // hardcoded, not UI_POOL_STR_LEN-1
```
60 call sites feed node text. After 128 further formatted calls, an existing node's text is silently another screen's string. No owned-string constructor exists (0 call sites).

**Consequence:** silent wrong-label bugs appearing only when ≥129 formatted strings are produced between a node's build and its draw — two screens building in one frame is plausible. Reproducing it is guesswork.

### U5 — Screens build themselves inside their own draw function · HIGH ✓
`ui_settings_draw()` opens with `if (!g_settings_root) {` and builds the entire backdrop/panel/vbox/content/focus inline (`src/ui/ui_settings.c:661-703`). `ui_run_setup.c:1198-1206` repeats the pattern. Destruction is smeared over **34 `ui_tree_destroy(...)` sites in 14 files**; `ui_destroy_run_setup()` exists (`ui_run_setup.c:1211-1213`) but callers bypass it.

**Consequence:** allocation happens mid-frame (which is also where the pool assert fires), no component owns a screen's build/destroy pair, and a missed destroy leaks pool slots — feeding U3 — or leaves a dangling `g_focused_node`.

### U6 — The declarative layer and its diff engine are dead in production · HIGH ✓
`specs/run_setup.spec` has drifted from the code on every element checked: spec `rs_panel` `70,26 340x220` vs code `80,26 320x220` (`ui_run_setup.c:737-740`); `rs_back_btn` `250,247 100x22` vs `290,206 78x20` (`:1004-1007`); `rs_start_btn` `130,247 100x22` vs `180,206 80x20` (`:986-988`); `rs_card_pre` `240,89 32x44` vs `158,66 48x64` (`:823-826`).

The diff engine built to support declarative updates — `ui_tree_apply_diff` (`ui_def.c:397`), `ui_build_or_update` (`:670`), `ui_clear_diff_cache` (`:712`) — has **zero non-test callers** (verified: only `tests/unit/test_ui_tree_diff.c`). Two competing declarations of truth, no generator, no binding test.

### U7 — The shared focus list is a single global that screens overwrite · MED *[reported]*
`g_focus_list[MAX_FOCUS_BUTTONS]` / `g_focus_count` (`ui.h:177-178`, cap 64 at `game_constants.h:11`); `ui_build_focus_list` resets it and silently drops nodes beyond both the 64 cap and an internal 128 stack (`ui.c:711-729`). `game_state.c:519-524` must repair it by hand with the comment *"sub-page builders overwrite g_focus_list with their own nodes"*.

### U8 — ID lookup is a global namespace; the root argument is ignored · MED ✓
```c
// src/ui/ui.c:1260-1263
struct UINode *ui_find_by_id(struct UINode *root, int id) {
    (void)root; // hash lookup is global — IDs unique per active screen
```
Meanwhile two roots are deliberately kept live at once for the shop stage (`ui.c:47-50`), plus sidebar and overlay trees. "IDs unique per active screen" is convention only; a collision returns whichever node was inserted last, with no warning.

### U9 — Per-frame state sync by recursive string lookup · MED ✓
103 `ui_find_by_name`/`ui_find_by_id` call sites, many inside update and draw paths: **12 inside `ui_update_run_setup_data()`** (`ui_run_setup.c:1064-1097`), which runs every frame (`:1203`); **18 inside `ui_update_blind_select()`** (`screen/blinds.c:547-597`); 9 inside `game_draw_shop()` (`screen/shop.c:596-799`). `ui_find_by_name` is a recursive `strcmp` DFS (`ui.c:1272-1283`). A NULL result is treated as "nothing to do", so a rename silently stops a screen from updating. The clean alternative already exists and is unused here: `ui_set_ref()` data binding (`ui.h:191-194`, `ui.c:1176`).

### U10 — Per-screen construction duplicated; the shared helper is bypassed · MED ✓
`ui_build_settings()` (`ui_settings.c:612-657`) and the `if (!g_settings_root)` block inside `ui_settings_draw` (`:661-703`) are the **same ~40 lines twice**, differing only in parent and layout root. `ui_create_subpage_panel()` (`ui_common.c:91-106`) does exactly this job and is bypassed. Panel chrome is further gated by a screen blacklist in the generic helper (`ui_common.c:244-245`). Cross-module logic duplication is explicit: `sidebar.c:12-23` reimplements `blind_chip_target()` with *"Keep in sync with blinds.c."*

### U11 — Layout geometry is coupled to baked texture dimensions · MED ✓
`sidebar.c:31` declares element 509 as `118.0f` wide but the draw call uses `126.0f` UV width (`:86`) against a baked texture. The overlay table hard-codes raw texture indices into a caller-owned array (`:32-42`) bound by `tex_count` (`:59`), indexed against another module's `g_shop_tex[]` order. Nothing asserts that declared and drawn sizes agree, so a re-bake that changes output size silently shifts or clips the UI — the class of the black-sidebar regression.

### U12 — Generic subpage helper hardcodes main-menu focus and a screen blacklist · MED ✓
`ui_common.c:276-283` always runs `ui_draw_focus_border()` (which operates on `g_menu_root`, `ui.c:592-595`) before the subpage focus pass, across 15 call sites — four of which pass `NULL`. `NULL` is not "no panel": the helper falls back to a procedural 440×250 rounded panel (`:246-258`) which legacy callers then paint over. Encoding "which screens draw their own chrome" as a `sub_stage` blacklist inverts the dependency — the helper must learn about every new screen.

### U13 — Two different "pools" share the prefix · LOW ✓
`ui_pool.c` is a `UINode` block allocator; `ui_builders.c:1375-1400` is an unrelated string ring; both expose `ui_pool_*`. `ui_pool_get_peak` tells you nothing about the 60 formatted-string labels.

### U14 — Unity-build include order is load-bearing · LOW ✓
`sidebar.c:1-3` — *"Unity-built: included from main.c … Must be included AFTER ui/ui.c"*. `ui_pool.c:2` — included from `ui.c` (not an independent TU). `ui.c:950-951` declares an extern defined in a file included *after* it. `ui.h:211,227` declares `ui_find_by_name` twice. Files cannot compile or link independently, which is costly for splitting `ui_builders.c` or driving UI code from a host test.

---

## 5. Cross-cutting causes

1. **The new mechanism is added, the old one is never removed.** `asset.c` (refcounting), `ui_def.c`'s diff engine, the `ui_layout` engine, the `specs/` layer — all are present, documented, and dead, while their predecessors keep running. Every one of these doubles the number of places a change must be made and makes the docs actively misleading.
2. **No single owner of "where assets live".** Deploy writes to `SAVEDATA`; the loader probes five paths; the architecture doc names the game dir; four mechanisms deliver textures and the manifest describes two. Nothing can be validated because there is no agreed invariant.
3. **Guards that cannot fail.** The orphan check globs a non-existent directory; `check-textures` is not in the default goal; `check-assets.sh`'s non-zero exit prints "not available — skipping"; `--selfcheck` round-trips one pixel. The pattern is consistent enough to be a convention: **verification exists in name, not in effect** — which is why #1296's golden-frame gate could not fail.
4. **Global single instances with no lifecycle.** Texture table, UI pool, focus list, ID hash, screens. Exhaustion or overwrite is always a crash or silent corruption, never a degraded screen, and none of the four expose a trustworthy counter.
5. **Documentation sprawl as a symptom.** 14 documents (~4,000 LOC) describe this pipeline — `ASSETS.md`, `texture_pipeline.md`, `texture-mapping.md`, `texture-visual-check.md`, `card_rendering.md`, `UI_DESIGN.md`, `visual-style-guide.md`, plus skill and playbook copies. Several contradict the code and each other (G12). No doc is authoritative, so in practice the code is.

---

## 6. What is genuinely well built

- **Build-time carray baking** — moving 382k LOC / 37 MB of derived data out of git into `build/generated/` with order-only prerequisites, with the measured reasoning recorded (`CHG-1072`, `Makefile:63-70`), is the right call. `tex_manifest.o` compiled separately to protect the unity TU likewise.
- **Zero-copy carray path** — 16-byte-aligned `__attribute__((aligned(16)))` arrays used in place with `owns_data=false` (`graphics.c:759-765,997-999`), so hot UI art (jokers, tiles, sidebar) needs no filesystem or archive access at all.
- **Universal visible fallback** — `TEX_GEN_MISSING` (magenta checkerboard) is created before any archive is touched (`draw_core.c:233-236`) and every boot load has an explicit `<0 → missing` branch. Missing art degrades legibly, not to black. Procedural fallbacks exist for scanlines and 9-slice panels.
- **Bounded slot scans** — the `while (slot < MAX_TEXTURES …)` + explicit `"No free texture slot (fragmented)"` guard (`graphics.c:487-495,653-661,751-757`) is a real fix against walking off the table (#1251).
- **Pool design** — contiguous block + free list + no per-node malloc + documented fragmentation reasoning (`ui_pool.c:1-12`), including its own exception (children arrays still `realloc`).
- **A real mini-layout vocabulary** — `ui_measure_text_node` (`ui.c:292`), margins in CSS order (`ui.h:46`), `halign/valign`, `expand_w/h`, `max_w/max_h`, `no_fill`; and **ref-based data binding** (`ui_set_ref`, `ui.h:191-194`) which is the correct answer to U9 and is simply not adopted.
- **Honest in-code history** — `PSP-180: reduced from 512→384`, `#329`, `#831 split`, `Migrated to ScreenDef declarative format`. This audit was possible because the code records its own migrations.
- **Destination-side deploy guards** (`Makefile:310-318`) — *"destination-side guard is the robust chokepoint"* — the right pattern, with the reason written down.

---

## 7. Recommended direction (no work scheduled — for discussion)

Ordered so that each phase makes the next one checkable. Phases 0–1 touch no runtime behaviour.

**Phase 0 — make the docs true (hours).** Fix `ASSETS.md`, `texture_pipeline.md`, `card_rendering.md`, `graphics_api.h:165`, `.maestro/playbooks/asset-pipeline.md`, the two `.opencode` skill references, and `ARCHITECTURE.md` §15 (which must at minimum admit the carrays). Correct the `--verify` default and the `.maestro` VRAM/format claims. No code change, immediate value: three guides currently send people to dead tools.

**Phase 1 — make the guards real.** Pass the generated directory into `orphan_check` (one argument); wire `check-textures` into the default chain; stop laundering `check-assets.sh`'s exit code; add a manifest→code reachability report (would have caught G7 mechanically); add a test pinning the C and Python swizzles together; single-source `POOL_CAPACITY` and report the true value in both telemetry paths. These are small, and each closes a class rather than an instance.

**Phase 2 — one asset root.** Declare the asset root in one place, delete the five-path probe and the seven-path archive ladder, and stop deploying assets into the save directory. This is the prerequisite for anything else being verifiable, and it intersects the save-isolation work already in flight (#1302/#1316).

**Phase 3 — decide the loading layer's shape.** Either implement `asset.c`'s advertised cache/refcount and route loaders through it, or delete `asset.c` and document the 96-slot lifetime model honestly, and fix the 16-bit leak (L6) regardless. Add slot-count telemetry and the real byte accounting. Then move first-use loads off the draw path (L7), using the existing boot-preload pattern.

**Phase 4 — UI consolidation.** Pick one focus model and delete the other two (U2); give screens an explicit build/destroy owner (U5); replace per-frame `ui_find_by_name` with the existing `ui_set_ref` binding (U9); and either generate `position_nodes()` from the specs or delete `specs/` — the current state (both present, both authoritative, neither enforced) is the worst of the three options.

---

## 8. Open questions

1. **Steady-state texture slots vs the 96 cap** — ~75–85 estimated from call sites; unconfirmed without booting, and several `TEX_*` entries may be unused *[inferred]*.
2. **Does the UI pool actually approach 384 in play?** Nothing records a per-stage peak. This is the crux of #1269 and cannot be answered statically.
3. **Is the string ring (U4) hit in production?** Requires ≥129 formatted strings between build and draw; plausible (shop + sidebar building in one frame) but unconfirmed at runtime.
4. **Are the 5 unbuilt SVGs deliberate?** `CHG-006-asset-pipeline-standardisation.md` is the likely record; nothing checked states it either way.
5. **Does anything validate or generate `specs/`?** No Makefile rule or test was found; *[inferred]* hand-written and unvalidated.
6. **Is `sidebar.c`'s 118-vs-126 width a deliberate content-vs-texture distinction or drift?** No comment covers it.
7. **Which `ScreenDef` screens are actually wired** (vs hand-built)? Not enumerated; `ui_run_setup.c`, `ui_high_scores.c`, `blinds.c`, `shop.c` mix both paradigms.
8. **Does GE reading textures from main RAM cost measurable performance?** No VRAM path exists in code; not profiled. *[inferred]*

---

## 9. Method & caveats

- All findings are against `github/main` @ `1ffbd14c` in the `analysis/ui-asset-pipeline` worktree. The sibling `PSP-latro-1` checkout is on a different branch and differs in 9 of 22 `src/ui/` files — line numbers here will not all match it.
- `VERSION` does not exist on `main` (it is present only on the `project-isolation` line, reading `0.14.2`) — noted for anyone cross-referencing version banners.
- No build was run, so byte-size figures for dead carrays are arithmetic from `file`-reported dimensions, not measured output (*[inferred]*).
- Every HIGH finding was re-verified by the orchestrator against source after the parallel deep-dives returned. Where the two disagreed, the document carries the re-derived number — e.g. the dead-carray count was reported as 14 and re-derived as 12 strict / 14 by effect (G7).
- One earlier working note was **wrong and is corrected here**: `make bake` exists (`Makefile:546`); it bakes animation frames.
- No implementation code was modified. Findings are analysis only; the recommendations in §7 are not scheduled work.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
