# Joker Effect System

## JokerEffect Struct

```c
struct JokerEffect {
    int trigger;       // JE_TRIGGER_* bitmask (INIT, SCORING, XMULT, etc.)
    int predicate;     // JP_* enum (always, suit, rank, hand_type, etc.)
    int pred_arg0;     // first predicate argument (e.g., specific suit)
    int pred_arg1;     // second predicate argument
    int action;        // what to do (add chips, mult, xmult, etc.)
    int delta;         // amount (chips/mult value, ×100 for xMult)
    int repeat;        // 0=single trigger, 1=repeat per qualifying card
    int extra;         // bonus effect (debuff, destroy, create card, etc.)
};
```

## Trigger Types

- `JE_TRIGGER_INIT` — pre-scoring initialization (setup joker state)
- `JE_TRIGGER_SCORING` — per-scoring-card trigger (each card played)
- `JE_TRIGGER_HAND` — per-hand trigger (once per hand)
- `JE_TRIGGER_XMULT` — xMult phase (multiplicative, applied after additive)
- `JE_TRIGGER_AFTER` — post-scoring cleanup
- `JE_TRIGGER_SOLD` — when joker is sold
- `JE_TRIGGER_ROUND_END` — at end of round
- `JE_TRIGGER_CARD_DISCARDED` — on discard

## Predicate Types

- `JP_ALWAYS` — always triggers
- `JP_SUIT` — matches card suit (`pred_arg0` = suit)
- `JP_RANK` — matches card rank (`pred_arg0` = rank)
- `JP_FACE` — matches face cards (J/Q/K)
- `JP_ENHANCED` — matches enhancement type
- `JP_HAND_TYPE` — matches poker hand played
- `JP_SEAL` — matches seal type
- `JP_EDITION` — matches edition type
- `JP_RANK_RANGE` — matches score between `pred_arg0` and score `pred_arg1`

## Effect Table

- 150+ entries in `g_joker_effects[]` array (in `joker_effect_table.c`)
- Indexed by `JOKER_TYPE_*` enum (sequential from 0)
- Each entry defines all behavior for that joker type
- Unused joker types have all-0 entry (never triggers)

---
Last generated: 2026-07-18
