---
type: change
status: archived
area: project
tags: [chg, event,zone,slot]
created: |
---

# CHG-1450-event-zone-slot

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2c of the #1333 stack**, on #1450. S2a (#1436) landed the slot and converted the stage
transitions; S2b (#1445) gave the slot a lifetime so an event that aborts cannot leak a saved zone
into a later transition. This is **step 1 of the handlers' conversion, landed alone on purpose.**

The spectral handler saved and restored the zone through the event framework's own param slot:

```
events_actions_spectral.c:16    #define USE_SPECTRAL_SAVED_ZONE         0
                          41    int zone = g_game_state.input_state.input_focused_zone;
                          63    AUTO_EVENT_SET_VAL(USE_SPECTRAL_SAVED_ZONE, zone)
                         484    int zone = AUTO_EVENT_VAL(USE_SPECTRAL_SAVED_ZONE);
                         485    g_game_state.input_state.input_focused_zone = zone;
```

## Approach

Three edits, no behaviour change: `game_save_input_zone()` beside the capture (the local stays — it
is read two lines later to decide whether the spectral came from the consumables), the store into
the param slot deleted with its `#define`, and the restore replaced by
`game_restore_input_zone()`.

The frame is: capture at stage init → the event runs → restore in the final stage, with S2b's discard
at `automated_event_pop()` covering the abort path (a no-op after a successful restore, the point
when the event never reached it).

**Why this lands alone.** The auto-play path has no screen test — the collection screens are not in
the golden set and neither is a mid-run spectral. If this shape is right, the remaining seven
handlers are copy-work; if it is wrong, one handler has to be reverted rather than eight.

## Tasks

- [x] Spectral saves through the slot; its param slot and `#define` are gone
- [ ] The other seven handlers (grouped by file: `events_actions.c` 7 sites,
      `events_actions_shop_buy.c` 12, the rest one or two each)
- [ ] The `-1` sentinel retired with them, plus a check that no range test ever sees it
- [ ] `game_util_get_de…` returns intent instead of assigning the zone (S3 absorbed)

## Verification

| what | result |
|---|---|
| `make` (PSP unity build) | exit 0, 0 errors |
| `make test` | exit 0, **495 PASS / 0 FAIL**, all suites passed |
| `git clang-format --diff` (22.1.8) | no differences |
| `make golden-test` | not run: the spectral path is interactive and no golden screen enters it |
| **manual pass** | **outstanding** — one spectral used from the consumables, then Back/abort from the same screen, is the claim no test here can make |

## Context sync

- [x] No — internal plumbing.

## Notes

- The `-1` sentinel is still written by the other seven handlers, so "no zone" still has three
  representations until step 2. That is deliberate: retiring it in step 1 would leave it written by
  handlers that no longer exist in the new form.
- The first attempt at this conversion deleted the local `zone` along with the assignment and broke
  the build (`'zone' undeclared`, two lines later). The local is a *read* of the zone, not the save;
  the build caught it immediately, and it is worth knowing before the next seven.

## Step 2 — the second operation (#1450, same branch)
**P3 S2c step 2 of the #1333 stack**, on #1450. Reading the 24 remaining sites before converting them
showed they are not the pattern step 1 converted (#1451, the spectral handler): spectral puts back
*the same zone*. These handlers remember which screen the action came from in the event's own
`params[0]` — a value they read at twelve places mid-event — and at the end they **choose** where
focus belongs:

```c
if      (params[0] == INPUT_FOCUSED_ZONE_CONSUMABLES)   zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
else if (params[0] == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
else                                                    zone = game_util_get_default_focus_zone();
```

The default branch is the point: the row the action came from may be empty by the time the animation
ends. `game_restore_input_zone()` puts back exactly, so converting these to it would return the
cursor to an empty consumables row — a behaviour change on the auto-play path that no test in this
repo would catch, which is why step 2 stopped and this is a design step rather than copy-work.

## Approach

Two named operations instead of one:

| operation | who | semantics |
|---|---|---|
| `game_restore_input_zone()` | stage transitions, spectral | put back exactly what was saved |
| `game_focus_after_action(from_zone)` | tarot, planet, sell, shop buys | the container if it still holds something, else the default |

This change adds the second, with its guard, and nothing calls it yet — behaviour-neutral, so the
sites' own conversion cannot be confused with the operation's correctness. `-1` retires into the
mechanism's empty state when those sites move, not before.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
