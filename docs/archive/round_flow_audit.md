---
type: doc
status: deprecated
area: gameplay
tags: [round, audit, historical]
---

# Round/Ante Progression Flow Audit

**Historical** — Round and ante progression flow audit. Dated record (2026-07-16); it reads as what was found then, not as guidance now.
Audit date: 2026-07-15
Issue: #82

## Full Round Progression

```
MENU ──▶ BLINDS ──▶ INGAME ──▶ (score ≥ blind) ──▶ CASH_OUT ──▶ SHOP ──▶ BLINDS (next ante)
              ▲                                              │
              │                                              ├── (no pending booster) ──▶ BLINDS
              │                                              └── (tag booster pending) ──▶ SHOP (booster) ──▶ BLINDS
              │
              └── (ante 8, boss) ──▶ YOU_WIN
              
INGAME ──▶ (score < blind, hands = 0) ──▶ Mr. Bones (25%)? ──▶ YES: continue with 1 hand
                                                            └── NO: GAME_OVER
```

## Transitions Verified

| Transition | Trigger | Code Location | Status |
|-----------|---------|---------------|--------|
| Menu → Blind Select | Player picks "Play" | `game_state.c:511` via `game_go_to_next_blind()` | ✅ |
| Blind Select → InGame | Player picks a blind | `game_go_to_stage(GAME_STAGE_INGAME, ...)` | ✅ |
| InGame → Score | Player presses Square | `game_input_update_hand_select()` (`input/input_game.c`) | ✅ |
| Score → Cash Out | Score ≥ blind threshold | `events_score.c:1568` — `AUTOMATED_EVENT_CASH_OUT` | ✅ |
| Cash Out → Shop | Cash out animation ends | `events_actions.c` | ✅ |
| Shop → Next Blind | Player presses "Next Round" | `game_go_to_next_blind()` (`game.c:568`) | ✅ |
| Shop → Blind Select | After `game_go_to_next_blind()` | `game.c:620` — `GAME_STAGE_BLINDS` | ✅ |
| Score → You Win | Ante 8 + Boss + score ≥ blind | `events_score.c:1564` | ✅ |
| Score → Game Over | Hands = 0 + score < blind | `events_score.c:1596` — with Mr. Bones save at 25% | ✅ |

## Ante Scaling

`game_get_ante_base_score()` in `game.c:6`:

| Ante | Easy (mode 0) | Normal (mode 1) | Hard (mode 2) |
|------|---------------|-----------------|---------------|
| 1 | 100 | 100 | 100 |
| 2 | 300 | 300 | 300 |
| 3 | 800 | 900 | 1000 |
| 4 | 2000 | 2600 | 3200 |
| 5 | 5000 | 8000 | 9000 |
| 6 | 11000 | 20000 | 25000 |
| 7 | 20000 | 36000 | 60000 |
| 8 | 35000 | 60000 | 110000 |
| 9 | 50000 | 100000 | 200000 |

Scaling matches Balatro V0.11 reference.

### Blind multipliers

- Small blind: 1.0× base
- Big blind: 1.5× base
- Boss blind: varies per boss (via `game_util_get_boss_mult()`)

## Blind Rewards

Computed in `automated_event_cash_out()` (`events_actions.c`):
- Small blind: 3 + ante (base)
- Big blind: 5 + ante×2 (base)
- Boss blind: 7 + ante×3 (base)
- Modified by vouchers, tags, and jokers

## Game Over Conditions

1. **Out of hands** — `score < blind_score` AND `current_hands == 0`
   - Mr. Bones joker saves at 25% threshold (once per run)
2. **No explicit bankrupt check** — Player can continue to next blind even at $0 wealth. This matches Balatro behavior.

## You Win Condition

- Ante 8 + Boss blind + score ≥ blind score

## Continue/New Run

- `game_save_run()` / `game_load_run()` (`save.c`) — preserves full game state
- `game_restart_game()` (`game_state.c:214`) — clean slate, destroys all trees, resets state
- Verified by `test_save_load`: save → wipe → load → verify round-trip

## Verified Gaps

1. **No explicit bankrupt check for wealth ≤ 0 when entering shop** — This matches Balatro (no forced game-over from being broke). ✅ intentional
2. **No ante 8 boss guarantee check** — Should verify the boss draw logic doesn't loop infinitely if ante = 8 and all bosses exhausted. Need to check `game_util_pick_boss_blind()`.
3. **Challenge inflation counter** — Incremented in `game_go_to_next_blind()` (game.c:579). ✅
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
