---
type: change
status: archived
area: project
tags: [chg, event,queue,eviction]
created: |
---

# CHG-1061-event-queue-eviction

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (2026-08-15, PSP-26/#1054) found an event-queue
robustness gap (`src/entity_event.c:74-95`): when the queue saturates,
`event_get_empty_slot()` force-completed the oldest event by setting
`active=false` **without running its completion side-effects**, leaving stale
visual state on recycled DrawObjects:

- an evicted `EVENT_JUICE`/`EVENT_EXPLODE`/`EVENT_SHATTER` leaves
  `draw->juice_scale/juice_angle/alpha` mid-animation — a recycled card can
  draw one frame with a stale multiplier;
- an evicted `EVENT_SHOW_NUMBER` leaves `score_number.show_score_number=true`
  until the next hand start (self-healing at `game.c:445`);
- `g_event_seq` is an ever-incrementing signed `int` — wraps after ~2^31
  inserts, after which "oldest" eviction can pick a brand-new event (signed
  overflow is UB and the `<` comparison inverts).

## Approach

1. **Run completion logic on eviction** — new `event_complete()` helper in
   `src/entity_event.c`: forces `current_time = duration` (and consumes any
   remaining `start_delay`, which is always 0 at natural completion), calls
   the event's own `func` once, then frees the slot. The force-eviction path
   in `event_get_empty_slot()` uses it, so an evicted event finishes exactly
   as it would at `current_time == duration`: juice restores identity,
   explode/shatter burn out and restore, the score floater hides, and
   interpolated values snap to their target instead of freezing.
2. **Wrap-safe seq** — `g_event_seq` and `struct Event.seq` are now
   `unsigned int`; the oldest-pick `<` comparison is unsigned and stays
   correct across the 2^32-insert wrap (active seq span is bounded by
   max-duration × events-per-frame, ≪ 2^31).
3. **Unit test** — new `tests/unit/test_event_eviction.c`: fills the queue
   past MAX_EVENTS (64) with juice/explode/show-number events, asserts no
   stale juice/alpha/score-number state after eviction, verifies the
   completion ran through the real funcs (burst/shake counters), and pins
   strict oldest-first ordering over 200 fill/evict cycles.

Existing `test_event_queue_overflow_no_silent_drop` updated: the oldest
evicted interpolate event now snaps to `end_value` (1.0) instead of freezing
at start, and the test drains the queue before its local value array goes
out of scope (eviction now writes through `value_pointer`, so an active
event must not reference a dead stack array).

## Verification

- **New test catches the bug**: with the old `active=false` eviction the
  suite fails on `show_score_number` staying true; with the fix it passes.
- **Gates**: `make dev` ✅ · `make -j8` ✅ · `make test` ✅ (all suites) ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.

## Files

- `src/entity_event.c` — `event_complete()` helper; eviction runs it;
  `g_event_seq` unsigned
- `src/events_api.h` — `struct Event.seq` unsigned
- `tests/unit/test_event_eviction.c` — new suite (stale-state + ordering)
- `tests/unit/test_automated_events.c` — overflow test: eviction completes
  to end_value; drains queue before stack array goes out of scope
- `tests/unit/Makefile` — wire in `test_event_eviction`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
