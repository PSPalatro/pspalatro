---
type: change
status: archived
area: project
tags: [chg, voucher,focus]
created: 
---

# CHG-1488-voucher-focus

## Decision

For #1488, the owner chose to focus remaining shop items after a voucher purchase,
rather than always moving to Next Round.

## Change

`automated_event_buy_voucher()` now calls `game_focus_shop_after_action()` after
its existing redeem wait. The helper selects the first occupied shop single and
updates its highlight, or selects Next Round when no singles remain. Voucher
effects and animation timing are unchanged.

## Verification

- Shop-buy host suite passed, including a new sparse-shop regression that selects
  slot 1 instead of an empty slot 0 or the previous highlight at slot 2.
- Existing empty-shop voucher test continues to assert Next Round focus.
- `git diff --check` passed.
- PSP/emulator verification and broader pre-merge checks are recorded in the PR.

## Context sync

No architectural or workflow changes; the deferred decision from CHG-1466 is resolved.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
