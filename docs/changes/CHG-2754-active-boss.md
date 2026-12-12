---
type: doc
status: done
area: game
tags: [boss, bug]
---

# CHG-2754-active-boss

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Reported while reviewing the blind-select build: **"I'm being forced to play 5 cards despite no
active boss blind."**

That is The Psychic's rule, applied on a blind that is not the boss's. The cause is a conflated
field: `g_game_state.boss.current_boss` is picked at the **start of the ante** (`game_state.c`,
and again on the ante wrap) so the blind-select card can name the boss before the player reaches
it — but every boss **ability** site read the same field with no check that the boss's blind is
the one being played.

The reference does not have the problem because `G.GAME.blind` is the *active* blind there; the
ante's boss for display is a different fact.

## Approach

One accessor, `game_util_active_boss()` — `run.blind == GAME_BLIND_BOSS ? current_boss :
BOSS_TYPE_NONE` — and the ability sites ask it instead of `current_boss`. `current_boss` stays the
display field (blind card, collection, reroll, target score, `game_apply_boss_effect`).

Sites gated:

| site | ability that was leaking |
|---|---|
| `game_util_can_play_hand()` | The Psychic (5 cards), The Eye (no repeat), The Mouth (hand type) — the report |
| `game.c` hand/discard init | The Needle (1 hand), The Water (0 discards) |
| `game_util_get_draw_count()` | The Serpent (always draw 3) |
| `events_score.c` boss phase | The Flint (halves base chips/mult **every round**) |
| `events_score.c` end of round | The Arm (levels the hand down **every round**) |
| `game_util_is_joker_debuffed()` | Crimson Heart / Eclipse joker debuffs |
| `game_items.c` joker sell | Verdant Leaf's one-time un-debuff |

## Tasks

- [x] `game_util_api.h` / `util_boss.c`: `game_util_active_boss()`, used by `can_play_hand`
- [x] `util_boss.c`: `is_joker_debuffed` returns false for the two boss debuffs outside the boss blind
- [x] `game.c`, `game_util.c`, `events_score.c`, `game_items.c`: effect reads gated
- [x] `tests/unit/test_boss_effects.c`: the regression case (Psychic on Small/Big/None, on Boss)
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `test_boss_effects` passes, including `PASS: boss abilities are scoped to the boss blind`
- [x] `edit-gate --budget 300` — see the PR
- [ ] Emulator/hardware look — the reported run replayed by the owner

## Context sync

- [x] No — the spec already says the ability belongs to the blind (`docs/design/specs/boss-blinds.md`)

## Notes

- This was live before the blind-select work; the screen only made it visible (the card names the
  ante's boss, so the player has a name for the rule that should not be running).
- `boss_triggered` (Matador), `boss_mouth_hand`, `boss_eyes_used` and the card `debuffed` flags are
  written by `game_apply_boss_effect()` when the boss blind is *reached*, so they were already
  blind-scoped and are untouched.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
