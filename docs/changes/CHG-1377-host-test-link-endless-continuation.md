---
type: change
status: archived
area: build
tags: [chg, host,test,link,endless,continuation]
created: |
---

# CHG-1377-host-test-link-endless-continuation

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

`test_input_matrix` was the second target to fail on Linux once the `malloc/malloc.h`
blocker (#1373) was cleared, and it fails for a reason that is structurally invisible here:
`tests/unit/Makefile`'s `IMX_SRCS` does not link `src/game.c`, yet
`src/input/input_game.c:625` calls `game_continue_endless()`, which `game.c:78` defines.
Apple's linker (`-Wl,-dead_strip`, the Darwin branch's LDFLAGS) discards the section holding
that call before symbol resolution, so the missing definition never surfaces on the dev
machine; GNU `ld` resolves every reference in a live section and fails the link
(`undefined reference to 'game_continue_endless'`, `make: *** [test_input_matrix] Error 1`).

Reproduced on Darwin by relinking with `dead_strip` off (`make -C tests/unit
test_input_matrix LDFLAGS=`): exactly one undefined symbol, `_game_continue_endless`,
referenced from `_game_input_update_you_win_panel` in `input_game.o`. The test file already
documents this class of symbol — "Symbols referenced by the five input files but not defined
in this target ... Linux binutils (unlike Apple ld) requires them at link time" — so this was
an omission from that block, not a new category. No case exercised the you-win panel, which
is why nothing on the input side flagged it either.

## Approach

Fix the omission the file already provides a home for, and close the coverage gap that hid it:

1. Add `void game_continue_endless(void)` to the existing block of strong doubles, as the
   only recording member there (`g_continue_endless_count`) so the path can be asserted
   rather than merely linked.
2. `ui_get_focused()` returned a hard `NULL` while the file already declared an unused
   `g_focused_node`; return it instead, so focus-dependent paths are reachable and every
   existing case keeps its behaviour (`g_focused_node` defaults to `NULL`).
3. Add case 5: `game_input_update_you_win_panel()` — CROSS on the focused node's action 52
   (`endgame.c`'s Endless Mode button) continues the run; CIRCLE backs out to the menu with
   no continuation.

Deliberately **not** adding `../../src/game.c` to `IMX_SRCS` (the other candidate fix): the
target already defines its own doubles for the `game_*` surface it drives (`game_go_to_stage`,
`game_shop_reroll`, ...), and linking `game.c` would collide with them, and pull the shop/run
graph into an input test the file explicitly keeps out of the link.

## Tasks

- [x] Add the missing strong double with a recording counter
- [x] Make `ui_get_focused()` return `g_focused_node`
- [x] Cover the you-win panel path (endless continuation + back-out)
- [x] Verify under the Linux link condition (no `dead_strip`) and run the full suite

## Verification

- [x] Linux link condition reproduced, then cleared: `make -C tests/unit test_input_matrix
      LDFLAGS=` → before: `Undefined symbols: _game_continue_endless` (exit 1); after: exit 0.
- [x] `make -C tests/unit run` → exit 0, `All suites passed` (case 5 PASS included).
- [ ] Build passes (`make clean && make`) — not run here; no source or build-system change
      outside `tests/unit`, which CI's Unit Tests job covers.
- [ ] Visual verification — n/a, no rendering change.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The asymmetry is the lesson: the same target builds and runs green on macOS, so a
  Darwin-only run cannot gate this class of bug. Any new call from the five input files into
  the game surface must land in that block, or the Linux link breaks while local runs stay
  green.
- Process note: two `make` invocations in `tests/unit` at once produced interleaved output
  (`FAILED: 2 suite(s)`, `[test_dissolve] Error 1`) that looked like real failures and was not
  — the serial re-run is green and its exit code is the reliable signal.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
