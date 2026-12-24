---
type: doc
status: done
area: tooling
tags: [discovery, jokers, collection]
---

# Plan: #2857 — make one discovery predicate own the question

**Current** — implemented for #2857; once landed it is the record of the decision.
**Issue:** [#2857](https://github.com/scotthawes/PSP-Latro/issues/2857)

## Problem

`game_item_is_undiscovered()` in `src/undiscovered.c` read the discovery
stores directly while `game_collection_item_known()` in `src/game_util.c` was
the collection-wide owner. Two copies could drift on storage changes.

## Fix

- `game_item_is_undiscovered()` is now a thin raw-item-type → collection
  category/cell map delegating to `game_collection_item_known()`; it handles
  curated planet/voucher order and booster image cells while preserving the
  existing raw-index and OOB semantics.
- Host suites linking `undiscovered.c` without `game_util.c` (`test_undiscovered`,
  `test_draw_gameplay`, `test_motion_budget`) now link the owner's TU
  (`game_util.c` plus already-required game_data/tag_data/util_shop).
- Verified `test_undiscovered`, `test_draw_gameplay`, `test_motion_budget`.

## Verification

- `make -C tests/unit test_undiscovered && ./tests/unit/test_undiscovered`
- `make -C tests/unit test_draw_gameplay test_motion_budget` (and run)
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
