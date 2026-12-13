---
type: doc
status: done
area: project
tags: [events, ub]
---

# CHG-2718-card-pool-null

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

`game_set_new_card()` returns NULL when `all_cards.card_count >= MAX_CARDS` (1024)
(`src/game.c:992-996`). Four callers check it; three dereferenced it immediately:

- Marble Joker's stone card (`events_actions_blind_booster.c:147`)
- the booster card create stage (`:513`)
- DNA's copy (`events_score.c:223`)

A long endless run reaches 1024 cards (DNA one per hand, Marble one per blind, spectral cards
several), turning a deliberate "pool full" signal into a hard fault.

## Approach

Wrap the card-specific work in `if (card)` and keep the coroutine flowing:

- Marble still waits and advances; it just adds no stone card.
- The booster pick is still consumed and the pack still advances; only the card creation is skipped.
- DNA still waits; it just skips the clone, sort and arrange.

The guards match the four callers that already did this (`challenge.c:599`,
`events_actions_spectral.c:306`, `:439`, `events_actions_blind_booster.c:186`).

## Tasks

- Added the three guards.
- Added `test_select_blind_marble_full_pool()`: sets `all_cards.card_count = MAX_CARDS`, runs the
  select-blind event with Marble, and asserts the coroutine still reaches INGAME and the count stays
  at the bound.

## Verification

- [x] Build — `make edit-gate`: ok (12 suites, 45 s)
- [x] `-Wnull-dereference` at the three sites: **0** (was 14 warnings across the two files)
- [x] `test_automated_events`, `test_events_score`, `test_events_actions_blind_booster` pass,
      including the new full-pool case
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2718. The two sites without a dedicated test (booster create, DNA) share the same guard
shape and are covered by the compiler check; the Marble case exercises the coroutine end to end.
