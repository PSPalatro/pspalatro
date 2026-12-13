---
type: change
status: archived
area: project
tags: [chg, sell,consumable,shared,rule]
created: |
---

# CHG-1462-sell-consumable-shared-rule

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2g of the #1333 stack**, third of the per-function pass (#1455's remainder).

`automated_event_sell_consumable()`'s `SELL_CONS_RESTORE` stage re-derived where focus belongs:

```c
        if (g_game_state.consumables.item_count > 0)
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        else
            g_game_state.input_state.input_focused_zone = game_util_get_default_focus_zone();
```

That is the decision `game_focus_after_action()` (added in #1451) already encodes.

## Approach

The four lines become the shared call:

```c
        game_focus_after_action(INPUT_FOCUSED_ZONE_CONSUMABLES);
```

No local is needed, unlike tarot (#1458) and planet (#1460): this handler never stored its origin in `params[0]`, because its origin is the consumables row itself.

## Tasks

- [x] The end-of-action choice calls the shared rule; the hand-written copy is gone
- [ ] The four shop-buy handlers
- [ ] The sentinel retired; the range-test check

## Verification

| what | result |
|---|---|
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, 496 PASS / 0 FAIL, all suites passed |
| `git clang-format --diff` (22.1.8) | clean |

## Context sync

- [x] No — internal plumbing.

## Notes

- This change was landed, thrown away and re-applied within one session, and the cause is worth
  keeping: a landing script with `set -u` but **not** `set -e` let a refused transform continue into
  a commit and push, producing a record with no source change in it. Reacting to that, a second
  wrapper's exit code was believed over its log — the log said `PASS=496 FAIL=0` while the wrapper
  exited non-zero — and a working change was reset away. **`set -e` in every landing script, and read
  the log before believing an exit code.**

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
