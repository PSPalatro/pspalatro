---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2515-drawn-seam

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

#2514 proved the case: `sidebar_bg` was 126 in the texture and 118 in the node, and the
test that guarded it **hard-coded 126** — so it passed for as long as the art was being
squeezed. A constant cannot notice that the thing it names has changed.

That is the missing seam. The geometry record (#2513) says how large an object is; nothing
compared that with what the draw path actually asked the hardware for.

## Approach

The paint hook records the quad it issues, and a host test reads it.

- `ui_sidebar_art_quad(UISidebarArtQuad *out)` returns the destination rect **and** the
  texture extent sampled, as issued. Comparing `w` against `uv_w` is the question: equal
  means the object is drawn at the size it was authored.
- The test asserts three things: the copy says a quad was issued (otherwise it proves
  nothing), the drawn size equals `TEX_GEOM_SIDEBAR_BG_W/H`, and a node deliberately set to
  99 px reads as a **mismatch** rather than silently agreeing. The control does not re-lay
  out the tree, because layout would restore the width and hide the defect.
- It covers the real consumer — `ui_draw()` on a built sidebar — not a synthetic node.

## Tasks

- [x] `UISidebarArtQuad` + `ui_sidebar_art_quad()` in `ui/sidebar.h`
- [x] The paint hook records destination and sampled extent on every issued quad
- [x] `test_sidebar_art_is_drawn_at_its_authored_size` — real tree, record comparison, drift control

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (no pixel change; the seam observes the draw)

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
