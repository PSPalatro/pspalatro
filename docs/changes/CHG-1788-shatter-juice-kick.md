# CHG-1788-shatter-juice-kick

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1788: glass shatter omitted the reference `juice_up()` kick, substituting
a vibration kick with only a code comment to show for it.

## Change

One line at the shatter call site (`src/events_score.c`):
`event_add_juice(&broken_card->draw, 0.0f, 0.0f)` alongside
`event_add_shatter`. Zero args select exactly the reference defaults
(scale pop 0.11, random rot ±0.16 on the cosmetic stream); the existing
reduced_motion gate inside `event_add_juice` applies. The vibration kick
stays — it is the port's documented rumble→pixels convention, not part of
this deviation.

## Verification

- New `test_shatter.c` section (c): shatter + juice on one DrawObject —
  kick alive while the burn runs, both slots free (24f/42f), juice
  identity restored, shatter end-state (alpha 0) kept. Green with (a)(b).
- Full `make all` unit loop: green (see PR).

## Notes

- Particle tuning from the issue (timer/scale/speed/lifespan collapsing
  to one burst flag) was already verified per-parameter in #998's record;
  nothing left open there.
