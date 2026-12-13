---
type: doc
status: done
area: game
tags: [blind, save]
---

# CHG-2751-blind-states

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The blind-select card's label carries the blind's state (#2750), but the run only knew how far
the row had advanced (`run.blind`) and a run-long skip count. So every passed blind read
**DEFEATED** — a player who skipped the Small Blind saw it named DEFEATED on the Big Blind's
card, and the reference's fourth word, **SKIPPED**, could not appear at all.

The reference keeps this as data: `G.GAME.round_resets.blind_states[type]` is
`Select` / `Upcoming` / `Defeated` / `Skipped` (plus `Hide`), written when the state changes.

## Approach

**The row is recorded per blind.** `g_game_state.blind_states[3]` holds
`BLIND_STATE_SELECT / UPCOMING / DEFEATED / SKIPPED / HIDE`, and one owner derives the moving
part: `game_blind_states_refresh()` makes the blind being chosen SELECT, everything after it
UPCOMING, and leaves anything before it with the state the run wrote.

**Written where the run learns it** — two call sites, no inference:

- `automated_event_cash_out()` (the event pushed when the blind's score is met) → **DEFEATED**
  for `run.blind`, before the panel rises.
- `automated_event_skip_blind()` (`SKIP_BLIND_INIT`) → **SKIPPED**, because
  `game_go_to_next_blind()` advances `run.blind` and cannot tell a skip from a win.
- A new ante resets the row to UPCOMING before the refresh, or the previous ante's words would
  survive the wrap under Small's card.

**It is saved, and that is the interesting part.** The natural home is `RunState`, but `RunState`
is embedded in `SaveData` **by value**, so a field there shifts every later persisted offset — a
v14 save would land its bytes in the wrong fields. So the live state is a `GameState` field and
the save carries it as a **v15 append** at the end of `SaveData`. `save_struct_size()` gained the
v15 boundary (and its v13 boundary corrected — v13 ended at `max_score`, the rng pair came in
v14), because a v14 file read at the old pre-v13 length would fail its checksum and be treated
as corrupt. A pre-v15 save loads with everything before `run.blind` as DEFEATED, which is what
the screen showed then.

**Read by the screen.** `ui_update_blind_select()` switches on the recorded state for the word,
and a small `blind_state_at()` guard derives the sequence when the row is stale (a warp that
landed mid-row), so a broken record can never paint three SELECTs.

## Tasks

- [x] `src/game_types.h`: the five state constants, `GameState.blind_states[3]`, v15 `SaveData` field
- [x] `src/game_data.c`: `game_blind_states_refresh()`
- [x] `src/game_state.c` / `src/game.c`: run start and each advance refresh the row; the ante wrap clears it
- [x] `src/events_actions.c` / `src/events_actions_blind_booster.c`: DEFEATED on cash-out, SKIPPED on skip
- [x] `src/save.c` / `src/save_run.c`: v15 boundary, save/load, v14 derivation
- [x] `src/screen/blinds.c`: the four words, and the shade, from the record
- [x] Specs: `blind-select.md` states, `ARCHITECTURE.md` save section, `feature-parity.md`

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `test_save_load`: a v15 save round-trips SKIPPED/DEFEATED/SELECT, and the v13/v14/v15
      struct sizes step by append
- [x] `test_events_actions_blind_booster`: a skip leaves SMALL=SKIPPED and LARGE=SELECT
- [x] `test_events_cashout`: reaching the cash-out panel records DEFEATED for the played blind
- [x] `test_blinds_builder`: the row renders SELECT / UPCOMING / DEFEATED / SKIPPED from the record
- [x] Frame: a skipped Small behind the Big — grey state fill with `#888888` text on card 0,
      orange SELECT on card 1
- [ ] Emulator/hardware look — pending (owner)

## Context sync

- [x] Specs updated — `blind-select.md` §1, `ARCHITECTURE.md` §10, `feature-parity.md`

## Notes

- `SAVE_VERSION` 14 → 15; `SAVE_VERSION_MIN_SUPPORTED` stays 8. v8–v14 saves all load, and the
  blind row is derived for them.
- The reference also has `Hide` (a blind not on the deck at all). The port's row always shows
  three cards, so HIDE is defined and never written; the screen treats it as UPCOMING.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
