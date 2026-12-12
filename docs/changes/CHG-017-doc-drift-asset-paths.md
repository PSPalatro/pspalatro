---
type: change
status: archived
area: project
tags: [chg, doc,drift,asset,paths]
created: |
---

# CHG-017-doc-drift-asset-paths

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

GH #1324 (milestone v1.7). After CHG-1072 moved the generated carrays out of the
source tree, the documentation kept describing the pre-CHG-1072 pipeline. Seven
claims were filed against the docs; every one of them was re-verified against the
source before being touched, and the sweep turned up more of the same class:

1. `docs/ASSETS.md` framed the pipeline as "one manifest, one converter, one
   loader" while `tools/convert_assets.py` (a different baker, different pixels)
   is still referenced by four other docs.
2. `docs/ARCHITECTURE.md` §15 listed **four** asset origins and omitted the
   largest one: the compiled-in carrays (`build/generated/tex_*.c`, 46 manifest
   entries), which is what most sidebar/UI/atlas art actually resolves to.
3. `docs/ARCHITECTURE.md` §15 gave the filesystem origin as `ms0:/PSP/GAME/PSPalatro/`
   only, while `Makefile:254` deploys runtime PNGs into `SAVEDATA/PSPALATRO/`
   (`src/graphics.c:218-259` probes the deployed copy first, then the EBOOT dir).
4. Four spellings of the generated directory were in circulation
   (`src/generated/`, `build/generated/`, `assets/generated/svg/`, `assets/svg/`).
5. `docs/texture_pipeline.md` claimed 35 textures; the manifest has 50 entries.
6. `docs/card_rendering.md` told authors to hand-bake textures with
   `tools/convert_assets.py` — the non-build baker.
7. `.maestro/playbooks/asset-pipeline.md` budgeted "~8MB" of texture memory and
   named `ABGR32`/`CLUT4` formats that appear nowhere in the code.

Found during the sweep (not in the filing): `check-context.sh` — the gate step
that is supposed to catch exactly this — **could not fail for this class**, because
line 55 hardcoded `[[ "$path" == *src/generated/* ]] && continue`; the retired
directory was exempt from existence checking. `docs/texture-mapping.md` §4.1–4.7
named five directories that do not exist (`assets/textures/`,
`assets/textures_generated/`, `assets/ui_components/`, `assets/ui_components/sidebar/`,
`assets/atlases/`) and two `.opencode/agents/context/*.md` files pointed at
`src/generated/`. `docs/texture_pipeline.md` was also wrong about the format.

## Changes

**Docs — corrected to the verified tree**

- `docs/ASSETS.md` — new *Directory map (the real tree)* table (every asset
  directory, what it holds, whether it is committed) and a *Directory names that
  no longer exist* table mapping each retired spelling to its real location. This
  is the single asset reference the other docs now point at. Clarified that
  `tools/build_textures.py` is the one **build-path** converter.
- `docs/ARCHITECTURE.md` §15 — origins table now matches
  `assets/manifest.json` + `Makefile:248-261` + `src/graphics.c:218-259`: carrays
  added as origin 1, filesystem origin corrected (deployed `SAVEDATA/PSPALATRO/`
  first, EBOOT dir fallback), and a dated verification note naming what was
  checked and what is still stale (`atlas_init` / `atlas_set_region` no longer
  exist in `src/` — `ATLAS_TEX_*` survives only in comments in `draw_core.c`).
- `docs/texture-mapping.md` — §4 headings now name the real directories; runtime
  tile PNGs are described as the deployed `ms0:/PSP/SAVEDATA/PSPALATRO/<name>.png`
  rather than a repo path; SVG outputs listed as the 11 files actually in
  `assets/generated/svg-out/` (`close_button.png` / `sidebar_ingame.png` do not
  exist anywhere and were dropped); `ShopSignAnimation.png` corrected from
  "loaded via carray" to its real `runtime_png` role.
- `docs/texture_pipeline.md` — `build/generated/tex_manifest.c`, with the count
  dated (35 at writing, 50 manifest entries today).
- `docs/card_rendering.md` — author instructions now say to add a manifest entry
  and run the build-path converter, with `convert_assets.py` marked legacy.
- `docs/font_test_research.md` — SVG source and baked-output paths repointed to
  `assets/generated/svg/` and `assets/generated/svg-out/`.
- `.maestro/playbooks/asset-pipeline.md` — formats corrected to ABGR4444 (16-bit,
  carrays) / 8888 (fonts, runtime PNGs); the "~8MB texture budget" line replaced
  with the real constraint (PSP VRAM is 2 MB; carrays cost EBOOT `.rodata`).
- `.opencode/project/GIT_WORKFLOW.md` — rewritten. It documented a
  `develop`/`master`/`origin` flow that does not exist; it now documents the real
  one (single `main` on the `github` remote, `origin` is a stale local mirror,
  one issue = one worktree, pre-flight claim, CHG record, `verify-fix-sha.sh`).
- `.opencode/agents/context/{graphics,tools}-programmer.md`,
  `.opencode/skills/{psp-shop-system,psp-texture-rendering}/SKILL.md` —
  `src/generated/` → `build/generated/`.
- `tools/svg2psp.sh` — header comment claimed output in
  `assets/textures_generated/`; the script writes `assets/generated/svg-out/`.

**Verification — made able to fail**

- `scripts/check-context.sh` — two new checks over the current-reference docs
  (`docs/*.md`, `.opencode/*.md`, `.opencode/project/*.md`,
  `.opencode/agents/context/*.md`, `.maestro/playbooks/*.md`):
  - **check 3** every `assets|src|build` directory reference resolves (directories
    under `build/` are build output and exempt);
  - **check 4** no current doc points at the retired `src/generated/`.
  Both accept a line that names a dead path *while saying it is dead* (removed /
  retired / no longer / moved / legacy …), which is what the new ASSETS.md table
  does. Removed the hardcoded `src/generated/*` skip that made the file check
  blind to this class, and replaced two `((N++))` increments with
  `N=$((N+1))`: under `set -e`, `((0++))` returns status 1 and aborted the script
  at the first violation, hiding every later one.
- `scripts/pre-merge-check.sh` step 0 — the CHG-count step diffed
  `origin/main...HEAD` (the stale local mirror) and reported *every* CHG landed
  since the mirror was last synced as "added by this branch" (32 files observed on
  the #1325 merge). It now resolves the real mainline (`github/main`, falling back
  to `origin/main`), prints the base it used, and warns instead of asserting when
  no base resolves.
- `scripts/README.md` — documented `check-context.sh`'s scope (it was not listed
  at all).

## Verification

| Check | Result |
|---|---|
| `bash scripts/check-context.sh` | exit 0, 2.2s — 3/3 checks pass |
| check 3 can fail | planted `docs/ASSETS.md` row naming `assets/nowhere_at_all/` → FAIL + exit 1 |
| check 4 can fail | planted bare "carrays live in `src/generated/tex_x.c`" → FAIL + exit 1 |
| cue exemption works | planted row naming a dead dir *and* the word "moved" → no false positive |
| `make verify-assets` | exit 0 — 46 carrays, all 48 files byte-identical, 99 files / 0 violations |
| `bash scripts/check-assets.sh` | 0 violations on `assets/` (21 false positives before #1325) |

The check is already wired into the merge gate at step 0b
(`scripts/pre-merge-check.sh:100`), so these rules run on every merge without new
wiring.

## Decisions

- **The check's scope is the repo's own contributor-facing docs.** Cloned
  third-party skills under `.opencode/skills/` (`codemap`, `clonedeps`, `simplify`)
  reference *other* projects' trees, and `psp-build/SKILL.md` contains a generic
  PSP makefile template (`assets/pack.h: assets/textures/*`, `tools/pack_assets.py`
  — none of which exist). Including them would manufacture the false-positive noise
  that makes a check ignorable, which is the failure mode #1325 had just fixed.
- **The two real skill hits were fixed by hand** (`psp-shop-system`,
  `psp-texture-rendering` both directed readers to `src/generated/`), without
  widening the check's scope.
- **No manifest-count assertion was added.** The manifest-derived counts in
  `docs/ASSETS.md`/§15 carry a dated verification note instead: a gate that fails
  on every unrelated texture addition would punish other work for a doc they did
  not touch.
- The manifest is not a doc source generator: `docs/ASSETS.md` names it as the
  single origin and the counts are dated, which is the acceptance's stated
  alternative to generating §15.

## Follow-ups

- `.opencode/skills/psp-build/SKILL.md` documents a directory layout
  (`src/game/`, `src/render/`, `src/audio/`) that does not exist in this repo, and
  `docs/visual-animation-audit.md` still routes authors through
  `tools/convert_assets.py`. Both are the "two bakers" question (#1326).
- Asset PNGs are deployed into `ms0:/PSP/SAVEDATA/PSPALATRO/` — the same directory
  as `save.dat`. Documented, not fixed here (#1331).
- `docs/ARCHITECTURE.md` numbers two sections `## 15.` (Testing at :484, Asset
  Loading at :563) and `## 14.` sits *after* both. Renumbering was left alone
  because "§15" is cited by other docs and the issue itself, so which one is
  canonical needs a decision first.

## References

- Issue: #1324 (milestone v1.7 — asset & UI pipeline)
- Predecessor: CHG-016-asset-verification-gates.md (#1325)
- Source of truth: `assets/manifest.json`, `Makefile:248-261`, `src/graphics.c:218-259`
- Gate: `scripts/check-context.sh` (step 0b), `scripts/pre-merge-check.sh` step 0

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
