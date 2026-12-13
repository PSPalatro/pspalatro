# Game State

## God Object

- `g_game_state` — single global struct containing all game state
- Contains: scoring state, input state, deck state, hand state, jokers, consumables, shop state, stage state, run state, economy, UI animation state, statistics, modifiers, cashout state
- Every part of the codebase reads/writes this struct directly
- Initialized by `game_state_init()` and `game_init_new_run()` at run start

## Deck Structure

- `all_cards[]` (MAX_CARDS) — every Card struct that exists in memory
- `full_deck` — all 52 cards for the current run (after enhancements applied)
- `current_deck` — remaining cards to draw from
- `hand` — cards currently in player's hand (max 10)
- `played_hand` — cards played this round (max 5)
- `discard_pile` — cards discarded (tracked for boss effects)

## Scoring State

- `scoring.current_base_chips` — chips from poker hand type (Pair=20, etc.)
- `scoring.current_base_mult` — mult from poker hand type
- `scoring.score` — running total score
- `scoring.scoring_card_count` — how many cards in scoring hand
- `scoring.selected_cards_count` — cards selected for play (max 5)
- `hand_score_display` — animated HUD numbers (chips, mult, hand_score, total_score)

---
Last generated: 2026-07-18
