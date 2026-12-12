---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2514-sidebar-bg-one-size

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

`sidebar_bg` was described by three sizes at four hops: baked at **126**, drawn into a
**118**-wide node, sampled with a **126**-texel UV, with a fallback that sampled **118**.
Nothing compared them, so every frame downscaled the art by 0.937 and no gate could see it.

#849 had already tried to fix this: it moved the **bake** from 118 to 126 to match the
126-wide UV. That moved the squeeze rather than removed it — the node stayed at 118, so a
126 texture was still being drawn 118 wide. The lesson is the record's, not the number's:
three places held the same fact and none of them was the owner.

## Approach

**The frame wins: 118×272.**

The panel's documented frame is `4,0,118,272` (#2466, resolved from the spec), and the node
already draws at that size. So the bake is the outlier: it is 8 px wider than the thing it
is drawn into, and the downscale is the cost of that difference. Baking at 118 makes the
bake, the node, the UV and the fallback state one size, and since the panel's footprint does
not change, the visible difference is only where the 0.937 resample was aliasing baked
detail — which is the defect, not a redesign.

The alternative — the art wins at 126 — was rejected: it would move the playzone 8 px and
re-record every gameplay screen, to contradict a frame that was resolved from the spec one
ticket earlier.

- **The bake** is generated at 118 (`gen_sidebar_bg`), with its comment corrected to record
  why the previous attempt did not land.
- **The UV** reads `TEX_GEOM_SIDEBAR_BG_W/H` from the record (#2513) instead of the literal
  `126.0f`. That was the second copy of the number, and the one nothing compared.
- **The fallback and the node** were already 118; they now agree with the record rather than
  by coincidence.

## Tasks

- [x] `gen_sidebar_bg` bakes 118×272; composite render matches
- [x] `assets/generated/ui/sidebar/sidebar_bg.png` regenerated at 118
- [x] Manifest `sidebar_bg` `w` 126 → 118
- [x] `sidebar.c` UV reads `TEX_GEOM_SIDEBAR_BG_W/H`
- [x] `tex_geometry.h` emits 118/272
- [x] Goldens re-recorded only where pixels move (see Verification)

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — gate golden step; moved screens named in the PR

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
