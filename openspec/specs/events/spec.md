# Event Systems

## Automated Events (Coroutines)

- State machine using Duff's-device-style macros: `AUTO_EVENT_START/STAGE/WAIT/END`
- Each stage runs for one frame; `STAGE_WAIT(n)` pauses for `n` frames
- Timing scaled by `g_current_speedup` via `VARIABLE_TIME(n)` macro
- 23 event types: score, draw, discard, hand_swap, cash_out, sort, buy/sell joker/consumable, use_tarot/planet/spectral, wait, select_blind, open_booster, add_booster_card
- Each event type has params[] array (20 int slots) for stage state
- Handled via g_automated_event_types[] dispatch table

## Entity Events (Animation)

- Fixed-slot queue: `g_events[10]` (`MAX_EVENTS`)
- 6 event types: `EVENT_MOVE_CARD`, `EVENT_ARRANGE_CARDS`, `EVENT_SHOW_NUMBER`, `EVENT_SHAKE`, `EVENT_INTERPOLATE_VALUE`, `EVENT_POP`
- Driven by lerp: `pos = lerp(initial, final, current_time / duration)`
- Card locations: HAND (1), PLAYED (2), JOKER (3), CONSUMABLES (4), SHOP_SINGLES (5), BOOSTER_ITEMS (6)
- `event_run()` called every frame ticks all active events

---
Last generated: 2026-07-18
