---
type: doc
status: in-progress
area: project
tags: [jokers,spectral,legendary]
---

# CHG-2868-soul-pool

Issue: https://github.com/scotthawes/PSP-latro/issues/2868

## The confirmed bug

`case SPECTRAL_TYPE_SOUL` in `src/events_actions_spectral.c` carried its own pool:

```c
int legendary_pool[] = { JOKER_TYPE_TRIBOULET, JOKER_TYPE_CANIO,
                         JOKER_TYPE_YORICK, JOKER_TYPE_CHICOT };
int idx = game_util_rand(0, 3);
```

Four of the five legendaries. **Perkeo could never be created by The Soul**, and
the other four were each 1/4 instead of 1/5.

The pool is now `game_legendary_pool()` in `game_data.c`, derived by scanning
`g_joker_types` for `JOKER_RARITY_LEGENDARY` — there is no second list to fall out
of step. `test_soul_float` walks the whole joker table and requires the pool to be
exactly the legendaries it finds, with no duplicates.

## The guard

The reported tray symptom — every owned joker drawing the undiscovered card —
cannot come from the '?' overdraw (`game_draw_joker` passes `q_item_type = 0`), so
it is either a joker type outside the table or a stale tile handle. The first is now
refused instead of read: `game_draw_joker` returns early and logs
`joker_tray / type out of range` with the type and the joker count, at most once a
second. That distinguishes the two candidates on the next occurrence.

## A scripted reproduction of the reported path

The tray symptom is not reproducible by hand at will, so `test_events_actions`
now scripts it: two jokers owned, The Soul in the consumables, the spectral event
run to completion, then 60 entity-event ticks for the materialize-in burn. It
asserts what the report doubted —

- the two owned jokers keep their types (nothing rewrites the row);
- the created joker is a legendary from the pool;
- every joker keeps a type inside the table, and `draw.alpha` / `draw.scale`
  above zero once the burn completes.

It passes, which **clears the state path**: The Soul does not corrupt the tray.

Building it exposed a real test-infidelity fault: the file's `add_joker()`
memset the joker and never initialised its draw object, so `draw.alpha` was 0 for
every joker that file created. Any "is this drawable" assertion in that suite was
therefore either vacuous or wrong. The helper now calls
`game_init_draw_object()`, as `game_init_joker()` does.

That leaves the resource path as the leading explanation for the report — a stale
`g_joker_tiles[]` handle after the pack loads its textures — so `game_draw_joker`
also logs `joker_tray / no tile for joker` when its lookup returns no texture,
beside the out-of-range-type line.

## Ectoplasm's state, scripted (#2875)

`test_events_actions` also scripts the other spectral the owner reported: using
Ectoplasm from the consumables must spend the card, cost exactly one hand slot,
leave the joker row intact, and set exactly one Negative (with
`negative_count` agreeing). It passes, so the "nothing changed" half of that
report is not state — a negative joker's *look* is drawn with a GL logic op
(`GU_COLOR_LOGIC_OP` + `GU_COPY_INVERTED`), unlike every other edition, and the
atlas table the draw path uses has placeholder cells for Polychrome and Negative.
Tracked as #2875.

## Tests

- `test_soul_float`: the pool equals the table's legendaries (5), no duplicates.
- `make edit-gate`: 71 suites, 0 failures.
