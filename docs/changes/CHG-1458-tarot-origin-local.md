---
type: change
status: archived
area: project
tags: [chg, tarot,origin,local]
created: |
---

# CHG-1458-tarot-origin-local

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2e of the #1333 stack**, the first handler of the per-function pass that #1455 describes.

`automated_event_use_tarot()` remembered which zone the action started in by writing it into the
event framework's own `params[0]`, then read it back in later stages. That slot is the framework's
scratch space, not the handler's: it is an array indexed for every event, and the handler's use of it
is invisible to anyone reading the framework.

## Approach

A function-scoped local, assigned where the capture was:

```c
enum InputFocusedZone from_zone;      // before AUTO_EVENT_START()
   ...
from_zone = g_game_state.input_state.input_focused_zone;   // in the INIT stage
```

Two placement facts, both learned by breaking the build:

1. **Each `AUTO_EVENT_STAGE` expands to its own braced block**, so a local declared inside one stage
   is invisible to the next — the failure was `'from_zone' undeclared` in a later stage of the *same*
   function. (I first recorded this as "the file has two handlers", which was wrong: it is block
   scope.)
2. **The declaration must be at function scope, before `AUTO_EVENT_START()`.** Placed after the
   macro it compiles for the PSP but the *host* expansion rejects it — `error: expected expression` —
   which is how the divergence surfaced. No initialiser: the jump to a case skips one, and the INIT
   stage assigns before anything reads.

Behaviour is unchanged: same value, same read points.

## Tasks

- [x] `from_zone` at function scope; `params[0]` no longer used as code in this handler
- [ ] The same for planet, sell-consumable and the shop buys
- [ ] The sentinel retired, with the range-test check

## Verification

| what | result |
|---|---|
| `make` (PSP unity build) | exit 0, 0 errors |
| `make test` | exit 0, 496 PASS / 0 FAIL, all suites passed |
| `git clang-format --diff` (22.1.8) | clean |
| `params[0]` in `events_actions_tarot.c` | 0 as code (one mention remains in the explanatory comment) |
| `make golden-test` | not run — no rendering path changed |

## Context sync

- [x] No — internal plumbing.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
