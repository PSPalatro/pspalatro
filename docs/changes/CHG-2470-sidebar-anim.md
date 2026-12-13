---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2470-sidebar-anim

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The sidebar's entry animation wrote `anim_off_y` onto the panel root and nothing moved.
The root is `no_fill`: it paints nothing of its own, and the art, the widget overlays and
the sign are drawn through raw quads that read `n->x`/`n->y` directly, so the offset never
reached a coordinate that got painted. The test asserted the *field*, which the write did
set — so it passed while the screen was still.

That is the failure mode worth naming: a test that asserts the write rather than the
result cannot tell an animation from a no-op, and the bug it fails to catch looks green.

## Approach

One rule, applied at the two ends.

- **The offset reaches every node that paints.** `ui_update_sidebar_data()` computes the
  band offset once and writes it to the whole subtree, not just the root — one statement,
  so the panel and its values cannot move by different amounts.
- **The painters read a painted rect.** `ui_sidebar_painted_x/y()` are the only way the
  art blit, the widget overlays and the sign obtain coordinates. Before, three painters
  read `n->x`/`n->y` and silently ignored the offset; now "the offset was assigned" and
  "the pixels moved" are the same expression.
- **Timing is the documented value, executed as written:** `SIDEBAR_SLOT_ENTRY_SECS`
  0.25 s (the reference's 0.05 + 0.15 beats), eased out, gated by `reduced_motion`. It
  was already correct; the movement was what was missing.
- **Magnitude stays the band-relative fraction** (0.25 of the 70 px header box = 17.5 px),
  measured in the test rather than asserted in prose.

## Tasks

- [x] `ui_sidebar_painted_x/y()` in `ui/sidebar.h`, used by all three painters
- [x] The entry offset written to the whole sidebar subtree, not the `no_fill` root
- [x] `test_sidebar_entry_animation_moves_the_painted_rect` — asserts the painted rect,
      and that panel and value label move by the same amount
- [x] Control run: with the propagation reverted, the test fails with
      `the panel moved 17.50 but its value label moved 0.00 — they came apart`

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — the entry is transient, so the settled golden frames do not contain it; the pinned-capture proof is the painted-rect test below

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
