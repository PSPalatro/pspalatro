---
type: change
status: archived
area: project
tags: [chg, planet,origin,local]
created: |
---

# CHG-1460-planet-origin-local

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2f of the #1333 stack**, the second handler of the per-function pass (#1455's remainder),
identical in shape to the tarot handler in #1458.

`automated_event_use_planet()` remembered which zone the action started in by writing it into the
event framework's `params[0]`, then read it back across stages. Same fix: a function-scoped local,
declared before `AUTO_EVENT_START()` and assigned in the INIT stage.

## Approach

Scoped to the planet function's line range rather than applied file-wide, because
`events_actions.c` also uses `params[0]` for **unrelated data** in `automated_event_discard`
(the selected card index) and `automated_event_draw_cards` (a countdown). A file-wide rename would
have silently rewritten those. The same mechanism check applies as #1458: function scope, before the
macro, no initialiser.

## Tasks

- [x] `from_zone` at function scope; the planet handler no longer uses `params[0]`
- [x] discard / draw_cards / hand_card_swap's `params[0]` untouched (asserted)
- [ ] sell-consumable: no local needed — its end-choice maps directly onto `game_focus_after_action()`
- [ ] The four shop-buy handlers; the sentinel retired; the range-test check

## Verification

| what | result |
|---|---|
| `make` (PSP unity build) | exit 0, 0 errors |
| `make test` | exit 0, 496 PASS / 0 FAIL, all suites passed |
| `git clang-format --diff` (22.1.8) | clean |
| `params[0]` elsewhere in `events_actions.c` | unchanged (asserted before the write) |

## Context sync

- [x] No — internal plumbing.

## Notes

- **The same pattern is not the same edit.** `params[0]` is per-handler scratch, and this file's
  other users store a card index and a countdown in it. The transform was therefore confined to the
  planet function's range and asserted to leave the rest alone.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
