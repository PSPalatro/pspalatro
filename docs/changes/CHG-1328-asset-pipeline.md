---
type: change
status: archived
area: project
tags: [chg, asset,pipeline]
created: |
---
> **Citations are as-of this record's date.** Some `file:line` references below name code that has
> since moved or been removed — that is what the record is about. They are not stale references
> and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-1328-asset-pipeline

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The 2026-09-10 audit (#1336) found three ways a texture reaches the game and none
of them wired to the others: `tools/svg2psp.sh` converts `assets/generated/svg/*.svg`
into `assets/generated/svg-out/*.png`, which the runtime loads by filename;
`tools/generate_ui_assets.py` writes 20 PNGs, 18 of them `assets/manifest.json`
sources, which are baked into carrays; and that manifest is the only thing
`tools/build_textures.py` reads.

Nothing failed when a step was missing. The committed PNGs were the de-facto
source of truth; `deploy-assets` copied with `cp ... 2>/dev/null || true`, so a
renamed or absent output deployed nothing while the recipe still printed a file
count; and the manifest rule's `$(shell find assets -name '*.png')` only ever saw
PNGs that already existed, so a missing one dropped silently out of the
dependency list. Verified on `main`, not assumed: `tools/generate_ui_assets.py`
had 0 references in the Makefile while 18 of its outputs are manifest sources,
and 11 of the 16 SVG sources have a committed conversion — `make generate-assets`
creates the other five as untracked PNGs that nothing loads.

## Approach

- **`tools/generate_ui_assets.py --list-outputs`** — the script now reports the
  paths it writes, recorded from `Image.save` (the drawing code's own stdout goes
  to stderr so make can parse the list). The Makefile consumes it as
  `$(UI_GEN_OUT)`, so the declared output list cannot drift from the script. This
  matters because four generators write into `assets/originals/` regardless of
  `--outdir`, so the real paths are only knowable from the script.
- **Makefile: the generator is in the build graph** — `$(UI_GEN_OUT):
  tools/generate_ui_assets.py`, and `$(UI_GEN_OUT)` is a prerequisite of the
  manifest rule and of `deploy-assets`, so a deleted or stale output is rebuilt
  instead of silently baked. Measured with all 20 outputs stale: one `make` run
  executes the generator exactly once (make re-checks each target's mtime after
  the first recipe run) and the next run reports "up to date".
- **`scripts/deploy-assets.sh` (new)** — the copy list and its verification, out
  of the recipe and into a script that can be run on its own. Every set must
  match at least one file, a failed copy is fatal, each set reports its count,
  and the #1331 save-dir purge moved here. The `assets/generated/ui/shop/` set is
  marked *optional*: its generator group is not in `GROUPS['all']`, so it matches
  nothing on a default run.
- **The deploy recipe's duplicate PNG copies are gone** — `deploy` re-runs the
  script against `$(PSP_DIR)` only when that differs from `$(ASSETS_DST)`.
- **`scripts/check-asset-pipeline.py` (new)**, wired as `make
  check-asset-pipeline` → `verify-assets` → `pre-merge-check` step 0d, and as a
  step in CI's asset job (with `python3-pil` installed there, since the checker
  asks the generator for its output list). That CI step invokes the script
  directly rather than through `make`: the job has no PSPSDK, and the Makefile
  cannot even be parsed without it (`PSPSDK=$(shell psp-config --pspsdk-path)`,
  then `include $(PSPSDK)/lib/build.mak` — the first CI run of the step died on
  exactly that). The checker only reads the Makefile as text, so it needs no
  toolchain. Six
  assertions: every SVG source has an output or a documented exception (and each
  exception still resolves), the generator is declared in the Makefile and every
  output it declares exists, every manifest source exists, every `.png` name in
  `src/` is in the set the deploy ships or is a documented test-only load (the
  check is name-based, not call-site-based, so the `FONT_ROLES` table in
  `src/graphics.c` is covered), no `cp ... || true` is back in the deploy path,
  and the documented exceptions are still named in the docs.
- **`docs/texture_pipeline.md`** — a "Sources of truth" section states the three
  roots, who owns which name, the build-graph wiring, and the five documented
  exceptions, so the checker and the doc fail together.

Trade-off recorded: the committed UI PNGs do not reproduce byte-for-byte under
the current Pillow (pixels identical, encoder bytes differ across all 20 files).
The gate therefore compares names and sets, not bytes. Re-syncing the committed
artifacts to the current toolchain is left as a follow-up: it rewrites 20
binaries for no pixel change and drifts again with the next Pillow.

## Tasks

- [x] `--list-outputs` on the UI generator
- [x] Generator + its outputs in the Makefile build graph
- [x] `scripts/deploy-assets.sh`: one copy list, fails loudly, reports counts
- [x] Deploy recipe de-duplicated; `deploy` has no `cp ... || true` PNG path left
- [x] `scripts/check-asset-pipeline.py` + `make check-asset-pipeline`
- [x] Wired into `verify-assets` and `pre-merge-check` step 0d
- [x] `docs/texture_pipeline.md` "Sources of truth" + documented exceptions
- [x] CHG record + INDEX row

## Verification

- [x] `python3 scripts/check-asset-pipeline.py` → `✅ Asset pipeline: SVG sources,
      generator, manifest and deploy set agree` (16 SVG sources, 11 with a
      committed output + 5 documented; 20 generator outputs present; 36 manifest
      sources; 21 `.png` names in `src/` against 56 shipped PNGs; 5/5 exceptions
      documented)
- [x] Mutation-tested — each fault injected, then reverted, with the tree
      re-checked green after every revert:

      fault                                          verdict  finding
      new SVG source with no output                  caught   [svg] zz_probe_unbuilt.svg has no output and is not a documented exception
      manifest source missing on disk                caught   [svg] sidebar_bg.svg's exception names assets/generated/ui/sidebar/sidebar_bg.png, which does not exist
      src names a texture nothing ships              caught   [loads] src names zz_probe_missing.png but no deploy set ships it
      deploy regains `|| true`                       caught   [deploy] scripts/deploy-assets.sh:108 copies with `|| true` — a missing asset deploys silently
      doc stops naming an exception                  caught   [docs] docs/texture_pipeline.md does not mention the shop_panel exception
      generator dropped from the build graph         caught   [generator] Makefile has no rule for $(UI_GEN_OUT) — the generator is not in the build graph

- [x] Deploy probes: 50 PNGs into a scratch dir with per-set counts; a required
      set forced empty → exit 1 (`no file matched ... refusing to report a clean
      deploy`); missing destination dir → exit 1; legacy save-dir purge removes
      `*.png` and leaves `SAVEDATA.BIN`
- [x] `make assets/generated/ui/sidebar/sidebar_bg.png` with all outputs stale →
      generator runs once; re-run → "up to date"
- [ ] `make verify-assets`
- [ ] `make test`
- [ ] `bash scripts/pre-merge-check.sh`

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Follow-ups, found while verifying and deliberately not fixed here:

- Five SVG sources convert to a PNG nothing consumes (documented as exceptions in
  the checker and in `docs/texture_pipeline.md`): `sidebar_bg`, `shop_panel`,
  `sidebar_ingame`, `sidebar_shop`, `sidebar_blind_select`. Wiring the SVG in or
  deleting it is a maintainer decision — the runtime texture of the same name
  ships from the generator.
- `assets/originals/rounded_rect.png` / `rounded_rect_border.png` are deployed
  but created procedurally at runtime (`graphics_create_rounded_rect_texture`);
  `assets/originals/rounded_rect_white.png` is produced by nobody; and
  `gen_slot_empty` is unreachable from `GROUPS['all']`. The deploy set preserves
  today's behaviour, so this record is the evidence for pruning them.
- The deploy recipe still has one silent copy left outside the script's sets
  (`-cp settings.ini ... || true`); out of scope for this issue, same class.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
