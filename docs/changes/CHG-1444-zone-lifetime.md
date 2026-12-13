---
type: change
status: archived
area: project
tags: [chg, zone,lifetime]
created: |
---

# CHG-1444-zone-lifetime

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2b of the #1333 stack**, split from #1433 because that issue's record is on `main` and one
issue carries one record.

S2a (#1436) landed the mechanism — one slot with `game_save_input_zone()` / `game_restore_input_zone()`
— and converted the stage transitions. Converting the first automated event showed why the events
cannot share it as-is: **an event's save/restore is scoped to the event's lifetime, a stage
transition's to a stage change.** Without a lifetime, a value saved by an event that ends without
reaching its restore (`AUTO_EVENT_GO_TO_END`, an abort) survives, and a later transition's restore
consumes it — putting the cursor back where the player left long ago.

## Approach

`game_discard_saved_input_zone()` gives a saved zone up without restoring it, called from
`automated_event_pop()` — the single place an event ends, which both the completed and the aborted
path reach.

The mechanism **moved from `game_state.c` to `game_util.c`**, which is where the zone's other
helpers already live (`game_util_focus_top_row`) and — the reason that decided it — **the file the
suites compiling the event framework already link**. A call into `game_state.c` from there does not
link on host; three placements were tried before this one and all failed the same way
(7 undefined-symbol blocks). The first two attempts are worth recording because they are the kind
of thing that looks like a test problem and is a placement problem:

1. the call inside the `AUTO_EVENT_END()` macro — a header, so every suite compiling any event file
   references it;
2. the call in `events_actions_generic.c` — that file's suites do not link `game_state.c` either.

Where a shared function lives is a link-set fact in this repo, not a taste question.

## Tasks

- [x] The zone save/restore/discard live beside the other zone helpers
- [x] `game_discard_saved_input_zone()` called where an event ends (covers the abort path)
- [x] Host guard: save → discard → restore must not resurrect the value
- [ ] The eight handlers move onto the slot (their own param slots deleted with them)
- [ ] The `-1` sentinel retired; `game_util_get_de…` returns intent (S3 absorbed)

## Verification

| what | result |
|---|---|
| `test_save_restore_input_zone` (tests/unit/test_game_state.c) | round trip; slot consumed; **save → discard → restore does not resurrect the value** |
| `make` (PSP unity build) | exit 0, 0 errors — the hook compiles in every event file |
| `make test` | exit 0, 494 PASS / 0 FAIL, all suites passed — the link problem is gone |
| `git clang-format --diff` (22.1.8, CI's own command) | no differences |
| `make golden-test` | not run here: nothing calls `game_save_input_zone()` from an event yet, so this is behaviour-neutral |

## Context sync

- [x] No — internal plumbing.

## Notes

- **Behaviour-neutral on purpose.** No handler saves yet, so the discard is a no-op on every current
  path. Landing the lifetime *before* the handlers means their conversion changes only who saves,
  never when a save expires — so a mistake in that 25-site change cannot silently leak a stale zone
  into a transition.
- The `-1` sentinel goes with the handlers, so "no zone" ends up with one representation instead of
  three (`NONE`, `-1`, and the slot's valid/empty state).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
