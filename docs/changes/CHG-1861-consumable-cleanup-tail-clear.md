# CHG-1861-consumable-cleanup-tail-clear

## All consumable cleanup paths now clear the vacated slot

## Context

#1853 fixed a live exploit: a tarot could be applied repeatedly because
`game_use_consumable()` indexed `consumables.items[]` with no range check
against `item_count`, and `TAROT_CLEANUP` shifted the array down without clearing
the slot it vacated. The range guard is the fix that matters and it covers all
three consumable types. The tail-clear is the second layer added at the time.

That second layer was applied to tarot only. The other three cleanup sites had
the same shift-without-clear shape and were left alone.

## Sites

| File | Function | Reachable via |
|---|---|---|
| `events_actions.c` | `automated_event_sell_consumable` | selling a held consumable |
| `events_actions.c` | `automated_event_use_planet` | using a planet from the consumable slots |
| `events_actions_spectral.c` | (spectral use) | using a spectral from the consumable slots |

All three now `memset` the vacated tail, exactly as `TAROT_CLEANUP` does.

## Why the planet path was the same bug

`automated_event_use_planet` shifts the tail, decrements `item_count`, then
clamps `highlighted_item` to `0`. With a single planet held that leaves
`items[0]` as a byte-for-byte copy of the consumed card while the count reads
zero — the identical reachable state to the tarot bug, one level down. It was
not reported, because the #1853 range guard in `game_use_consumable()` already
refuses the out-of-range index. The tail-clear is what makes the array itself
honest, so a second reader cannot be fooled either.

The spectral path clamps to `item_count - 1` rather than `0`, so it was the
least exposed of the three. It is included because the inconsistency across
three sibling functions is exactly what let the tarot defect survive review
twice.

## Honest scope

This changes no behaviour that the game reaches today: the #1853 guard already
blocks reuse for all three types. It removes a latent stale copy so the array
does not depend on a single caller's bounds check for its correctness.

The sell path is included for the same reason — it is the fourth instance of the
same shape, and leaving it out would preserve the inconsistency this change
exists to remove.

## Evidence

- Build: exit 0.
- Unit suite: 42/42, exit 0.
- No test asserts the tail contents for these three paths; the existing #1853
  test covers the tarot guard only. A test for the tail-clear itself is the
  obvious follow-up and is not claimed here.
- Not play-verified. The player confirmed a tarot is spent (#1853); planet and
  spectral reuse are unexercised in play.
