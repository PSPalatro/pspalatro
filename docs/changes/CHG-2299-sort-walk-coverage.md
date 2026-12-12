---
type: doc
status: done
area: project
tags: [tests, coverage]
---

# CHG-2299-sort-walk-coverage

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Split out of #2298, whose mutation check inverted the finding: neutering the real `ui_sort_layer_walk` (`src/ui/ui_builders.c:185`) failed no host suite — the layer-order sort had zero coverage. The copy is gone (#2298); this adds the missing test where it belongs (`test_blinds_builder.c` already links `ui_builders.c`).

## Approach

New `test_layer_walk_orders_by_layer`: out-of-order layers at top level (incl. a tied pair for stability) plus unsorted grandchildren; assert ascending + stable + recursive order after the call. In-file style (`check()` + `g_checks`, `reset_state()` pool init). No production change.

## Tasks

- [x] Add ordering test (top-level, ties, nested); prove teeth by neutering the real sort (fails) and restoring (green); full build + run; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — new test green (126→130 checks); neutered sort fails it (exit 1), restored green; full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, test-only addition

## LeakSanitizer episode (Linux CI only)
- First CI run failed: 64B leak from the test's own unfreed children arrays → added `ui_tree_destroy(&root)`.
- Second CI run failed identically — but the stack was the *builder's* tree (`blinds.c:390` via `test_baked_tex`), not the new test. Root cause: pool slots are statically owned; `ui_pool_init()` resurrects slots without zeroing them, so the new test's 7 allocs memsets over the previous tree's live slots and wipes one stale `children` pointer, orphaning its array (on main the array stays "reachable" via stale+global pointers, hence green). Fix: destroy the outstanding builder tree via `g_blind_root` first, exactly as a rebuild does. Deeper fragility (reset-before-destroy aliasing across all cases) noted for a follow-up, not widened here.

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
