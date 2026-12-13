---
type: change
status: archived
area: project
tags: [chg, boss,warning]
created: |
---

# CHG-1539-boss-warning

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |
| Issue | #1539 |
| Related | #1537 (found it), #1481/#1479 (animation front), #1482 (map) |

## Context

The reference warns a player **while the hand is still being chosen** that the boss will
reject it, and gives that warning feedback: the parse-highlighted pass asks the boss about
the highlighted cards and arms `G.boss_throw_hand` (`cardarea.lua:162-171`), and
`game.lua:2495-2517` then shows a warning box, juices the blind sprite and plays `chips1`
at `rand()*0.1+0.55`, vol 0.12.

This port enforces the same boss rules (`game_util_can_play_hand()`, `src/util_boss.c:351`)
but consults them **only when the player presses play** — `src/input/input_game.c:291`
(CROSS) and `:497` (SQUARE), each doing `if (!game_util_can_play_hand()) return;`. So the
outcome matches the reference, but the refusal is **silent**: nothing tells the player
*why* the play did nothing. `git log -S"debuff_hand"` over `main` returns nothing — the
reference's highlight-time check has never existed here, so this is an omission rather
than a traded-away simplification.

## What changed

- `src/util_boss.c` — `game_util_boss_warning_update()`, `..._active()`, `..._text()`.
  The update recomputes a bool each frame from **`game_util_can_play_hand()` itself**,
  so the warning cannot desync from the enforcement when a rule changes: there is one
  predicate, not two. It is guarded to hand-picking (`GAME_STAGE_INGAME` +
  `GAME_SUBSTAGE_INGAME_PICK_HAND` + a non-empty selection) because the predicate's
  inputs outlive the round — `current_boss` is still set in the shop, where the
  predicate would happily answer a question nobody asked.
  On the transition into the warned state (not per frame, as the reference gates on the
  warning box's first creation) it sets the text from `g_boss_desc[boss][0]` — the port's
  existing per-boss line, e.g. "Must play 5 cards" — plays `SFX_CHIPS` at
  `cosmetic_random_float(0.55, 0.65)` / vol 0.12, and logs `boss_warning active_i=1` under
  `DBG_CAT_BOSS` (in the default set). Clearing logs `active_i=0` at DEBUG.
  The pitch jitter comes off the **cosmetic** stream, never gameplay RNG (#853): the
  reference's `math.random()` is cosmetic and #1485 established the same rule for `tarot2`.
- `src/game_loop.c` — calls the update in `game_update()` **after** `game_input_update()`,
  so the warning reflects this frame's selection rather than last frame's.
- `src/screen/ingame.c` — `game_draw_ingame()` draws the two lines, small (reference scales
  0.7/0.6), only while the warned state holds. It reuses the transient-text band below the
  hand where the port already draws "Selected: N" rather than inventing a position, because
  the layout around it is being migrated (#1332/#1494/#1496).
- `src/game_util_api.h` — the three declarations.
- `tests/unit/Makefile` — `../../src/util_boss.c` added to `IG_SRCS`, which is the only
  suite that compiles `screen/ingame.c`. `util_deck.c` needed no addition: it is
  unity-included from `game_util.c` (Makefile:176), which `IG_SRCS` already links, so
  `cosmetic_random_float` was already resolvable.
- `tests/unit/test_ingame_screen.c` — sections 7-10, and the removal of the local
  `game_util_get_blind_name` stub. That stub returned a fake `"Blind"`; now that
  `util_boss.c` is linked, the real function wins, and keeping both was a duplicate symbol.

## Verification

- Host, `test_ingame_screen`: **passes**, including the four new assertions — on with a
  rejected hand (1 card vs The Psychic's exactly-5), off with an accepted one (5), off
  outside hand-picking *though the predicate would still refuse* (the stage guard), and off
  with nothing selected. The on/off pair is what makes the test non-vacuous: it cannot pass
  with the warning stuck either way.
- **Teeth check, because a green assertion proves nothing on its own:** deleting the stage
  guard from the update and rebuilding makes the suite fail at
  `test_ingame_screen.c:148` (the shop case), which is exactly the guard's assertion.
- After restoring, the first re-run **still failed** — a stale binary, not a regression:
  the relink had not fired, so the mutant object was still in place. Removing
  `tests/unit/test_ingame_screen` and rebuilding gives a clean pass. Re-measuring the same
  code twice is what caught it.
- Golden screens are unaffected by construction: the warning requires an active boss blind
  and a rejected selection, and the dumped frames are neither. The sweep confirms it rather
  than assuming it.
- Full host suite + PSP build as recorded on the PR.

## Not done here, and why

- **The blind-sprite juice** (`juice_up(0.05, 0.02)` in the reference). The sprite is the
  sidebar's blind chip, and `src/ui/sidebar.c` is being rewritten by an in-flight lane
  (#1494's layout migration); adding a scale there now would collide with it for a
  three-line effect. Left on #1539 with this reason.
- **Boss-rule parity.** Whether `game_util_can_play_hand()`'s rule set covers exactly the
  bosses the reference's `debuff_hand` overrides do is a wider audit than this change, and
  it is the one question that could show the warning as incomplete. Stated on #1539 rather
  than assumed here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
