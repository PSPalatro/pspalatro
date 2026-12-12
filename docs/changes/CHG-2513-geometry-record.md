---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2513-geometry-record

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

Every texture is described by literal numbers at each hop and nothing compares the
descriptions. The manifest carries name, src, role, format, max_dim and atlas for all 37
textures — provenance — and **no geometry**, so "how big is this object" was answered by
whichever literal was nearest.

The measured consequence: `sidebar_bg` is baked at 126, drawn into a 118-wide node and
sampled with a 126-texel UV, and its fallback samples 118. One texture, three sizes, no
comparison, every gate green.

## Approach

The record gains the missing half, and the two halves are compared.

- **`assets/manifest.json` carries `w` and `h`** for every entry, taken from the PNGs.
- **`tools/check_asset_geometry.py` fails when they disagree**, naming both numbers and
  the file. A missing size is a finding too: an entry without geometry is the old state.
- **The build emits `tex_geometry.h`** (`TEX_GEOM_<NAME>_W/H`) from the same entries the
  carrays come from, so a consumer reads the record instead of re-typing a number, and the
  header cannot describe a different set of objects than the build produced.
- **`validate_entry` enforces the same equality**, so the build cannot bake a record the
  gate would then reject. Two paths, one rule.
- **No pixels change.** This ticket adds the record and the checks; the consumers are
  rewired in #2514, where the goldens that move will be recorded.

## Tasks

- [x] `w`/`h` on all 37 manifest entries, equal to the PNG size
- [x] `tools/check_asset_geometry.py` — exit 0 agree · 1 disagree/missing (naming both numbers) · 2 unreadable
- [x] `check-asset-geometry` target in the root Makefile, and the step in the gate's asset block
- [x] `write_geometry()` emits `build/generated/tex_geometry.h`
- [x] `validate_entry` rejects a manifest size that disagrees with the file
- [x] `tests/unit/check_asset_geometry.sh` — agrees, disagrees, absent, unreadable, and the repo's own entries

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — no pixel change in this ticket (#2514 owns the rewiring)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
