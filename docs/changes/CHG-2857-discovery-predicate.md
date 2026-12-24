---
type: doc
status: done
area: tooling
tags: [discovery, jokers, collection]
---

# CHG-2857-discovery-predicate

Issue: https://github.com/scotthawes/PSP-Latro/issues/2857

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Two predicates answered "is this item discovered?": `game_item_is_undiscovered`
in `src/undiscovered.c` read the run/profile discovery stores directly, while
`game_collection_item_known` in `src/game_util.c` owned the collection-wide
answer. Nothing kept them aligned.

## Approach

- Rewrote `game_item_is_undiscovered` as a raw item-type → collection
  category/cell map delegating to `game_collection_item_known`:
  - direct cells for jokers/tarots/spectrals;
  - inverse curated order lookup for planets/vouchers;
  - booster raw index scans collection cells for any known image of that
    type/size (preserving undiscovered-while-none semantics);
  - preserves OOB/invalid-type false results.
- Updated unit link sets that include `undiscovered.c` without `game_util.c`
  (`DGP_SRCS`, `UND_SRCS`, `MBUD_SRCS`) to link the owner and its existing
  helpers (`game_util.c` + `game_data.c`/`tag_data.c`/`util_shop.c` as needed).
- Added plan and docs/README row.

## Verification

- [x] `test_undiscovered` — 13 assertions, OK
- [x] `test_draw_gameplay` — OK
- [x] `test_motion_budget` — OK
- [x] `edit-gate --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — internal discovery predicate ownership only.

## Notes

`game_collection_item_known` remains the sole reader of the discovery stores;
future storage changes only need to update that owner.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
