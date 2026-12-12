---
type: change
status: archived
area: project
tags: [chg, zone,busy,sentinel]
created: |
---

# CHG-1455-zone-busy-sentinel

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2d of the #1333 stack**, on #1455. The automated events blank the input zone while their
animation runs by writing `input_focused_zone = -1` — a value outside the enum, written at **seven**
sites across three files, and read by nothing that declares it. The enum already has
`INPUT_FOCUSED_ZONE_NONE = 0`, but that is a *real* zone with a nop handler, so it is not this state:
"no focus at all" and "focus on the no-op target" are different things.

## Approach

Declare it, then use the name:

```c
INPUT_FOCUSED_ZONE_BUSY = -1,   // no focus while an automated action's animation runs
```

Seven sites in `events_actions.c` (2), `events_actions_tarot.c` (1) and
`events_actions_shop_buy.c` (4) now say what they mean. The numeric value is unchanged, so this is
**behaviour-identical** — the point is that the state is now declarable, greppable and testable, which
is the prerequisite for retiring it into the mechanism's empty state in the next step.

## Tasks

- [x] `INPUT_FOCUSED_ZONE_BUSY` declared, distinct from `NONE` in its comment
- [x] All seven bare `-1` writers name it
- [ ] The four handlers onto the two operations (`game_focus_after_action()` for the choice,
      `params[0]` becoming a per-function local) — tarot first, then planet/sell/shop
- [ ] `-1` retired into the mechanism's empty state, with the range-test check

## Verification

| what | result |
|---|---|
| bare `input_focused_zone = -1` in `src/` | 0 (was 7) |
| `make` (PSP unity build) | exit 0, 0 errors |
| `make test` | exit 0, 496 PASS / 0 FAIL, all suites passed |
| `git clang-format --diff` (22.1.8) | no differences |
| behaviour | identical: same value at every site |

## Context sync

- [x] No — internal plumbing.

## Notes

- **A rename that spans two functions is not a rename.** The first attempt also replaced
  `g_automated_event->params[0]` with a local in `events_actions_tarot.c`, and the build caught it
  at once: the file has two handlers, and a local declared in the first cannot serve reads in the
  second. That work needs a per-function pass, which is why it is out of this change rather than
  half-done in it.
- Naming the sentinel first is the same order that worked for the slot (#1444) and the second
  operation (#1450): make the thing declarable, verify it, then move the callers onto it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
