---
type: change
status: archived
area: project
tags: [chg, stage,default,zone]
created: |
---

# CHG-1420-stage-default-zone

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**Phase P3, slice S1 of the #1333 stack** (P1 #1415, P2 #1418, P2b #1419 and P2c #1424 are on
`main`). Tracking issue: #1420.

The scoping found that "retire the second focus model" is the wrong shape for this enum: its own
doc comments call it the input system's dispatch key, and all 29 values have consumers (a handler
table entry, a `switch` case label, or a test assertion). The ownership analysis of the 141 write
sites then showed the real target: entering a stage assigns a "default" input zone, and that one
rule was written out twice — in `game_switch_stage()` and again in `game_go_to_stage()`.

## Approach

`game_default_input_zone(stage, sub_stage, *out)` — the stage-entry default, in one place. It
returns false when a pair has no default, so the caller leaves the zone as it was (which is what
the branches it replaces did by simply not assigning).

Five rules move into it, all previously written out in both functions:

| sub-stage | zone |
|---|---|
| `GAME_SUBSTAGE_DECK_INFO` | `DECK_INFO_CLOSE` |
| `GAME_SUBSTAGE_RUN_INFO` | `RUN_INFO_CLOSE` |
| `GAME_STAGE_INGAME` + `INGAME_WON` | `CASH_OUT_PANEL` |
| `GAME_STAGE_INGAME` + `INGAME_WON_END` | `YOU_WIN_PANEL` |
| `GAME_STAGE_INGAME` + `INGAME_LOST_END` | `GAME_OVER_PANEL` |

Ten assignment sites become two calls. The `DECK_INFO` branch keeps its side effects
(`game_draw_offscreen_deck_info()`, the `current_card_x/y` reset) — only its assignment moved.

**`GAME_STAGE_MENU` is deliberately NOT in the helper.** `game_switch_stage` sets `MENU` and
`game_go_to_stage` never did; a shared rule would have handed the second one an assignment it
never had, so the asymmetry is left visible and open rather than resolved by a refactor. The
equivalence check that found it: five of six rules identical, `MENU` the exception.

## Tasks

- [x] `game_default_input_zone()` with the five shared rules
- [x] Both stage-entry functions call it; ten sites delete
- [x] `MENU` left where it was (asymmetry preserved, not silently resolved)
- [x] Host guard: the five rules, the deliberate `MENU` exclusion, and a no-rule pair
- [ ] S2 (25 automated-event writes), S3 (10 cross-layer writes), S4 (naming + the `previous_`
      shadow) — each its own slice on #1420

## Verification

| what | result |
|---|---|
| `test_stage_default_zone` (tests/unit/test_game_state.c) | five rules map correctly; `MENU` reports no default; a no-rule pair reports none and leaves the caller's zone unchanged |
| `make test` | exit 0, **492 PASS / 0 FAIL**, all suites passed |
| `make` (PSP unity build) | exit 0, 0 errors |
| `git clang-format --diff` (pinned 22.1.8, CI's own command) | no differences |
| `make golden-test` | **not re-run in this PR** — the stage-entry zones it touches are exactly what the menu/blinds/ingame golden screens exercise, so this is the outstanding gate; run it before merging |

## Context sync

- [x] No — internal plumbing; no file ownership, key paths or documented commands changed.

## Notes

- Two of my own earlier claims in the scoping were measurement artifacts, both corrected on #1420:
  "192 writes" (the pattern matched `==`) and "10 write-only values, delete them" (they are the
  dispatch table). The surviving figures are 141 write sites and no dead values.
- The `previous_input_focused_zone` save/restore (`game_start_run`, `game_go_to_stage`,
  `game_go_back_to_previous_stage`) is untouched: it is item D and needs its purpose named first.
- The golden gate is the one thing this PR does not have. Saying so is cheaper than pretending
  the host suites cover a rendered screen.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
