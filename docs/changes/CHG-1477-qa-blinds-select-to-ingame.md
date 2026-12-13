---
type: change
status: archived
area: project
tags: [chg, qa,blinds,select,to,ingame]
created: |
---

# CHG-1477-qa-blinds-select-to-ingame

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

`tests/integration/cases/` held four cases and none of them drove the game past
the menu with real input: `boot_menu`, `warp_menu` and `menu_state_restore` stay
on the menu, and `warp_blinds_pause_selftest` opens an overlay without changing
stage. Every committed BLINDS/INGAME/SHOP picture was captured through the debug
`WARP` verb, so "a player can enter a round" was neither tested nor proven.

The documented way in was worse than untested. Both `save_states/README.md` and
`save_states/qa_scripts/README.md` carried a NAV RECIPE - `LEFT x2 -> CROSS :
MENU -> RUN_SETUP`, "empirically verified on this host" 2026-08-22. Re-measured
on `main` these holdings do not enter RUN_SETUP: they end the guest.

| from the boot focus (COLLECTION), 15-frame holds | result |
|---|---|
| `LEFT` x1 -> `CROSS` | press registered, no `[QA_STAGE]`, guest alive |
| `LEFT` x2 -> `CROSS` | guest ends (`hal_kernel_exit_game`), 3/3 runs |
| `LEFT` x3 -> `CROSS` | press registered, no `[QA_STAGE]`, guest alive |
| `LEFT` x4 -> `CROSS` | `CROSS` absent from the input log, guest alive |

That is the EXIT minefield `warp_menu.case` warns about, and the stale recipe
pointed straight at it. Measured with the hermetic QA driver on
`pspalatro_v<build>_1423c2e1`; short (3-frame) presses are dropped by the
unthrottled QA build, so 15-frame holds are used throughout.

## Approach

Assert the seam that exists today instead of the one that does not:

    WARP BLINDS -> CROSS -> [QA_STAGE] stage=2 (INGAME) prev_stage=1

`debug_warp_to()` direct-writes the stage and emits no marker; only
`game_switch_stage()`/`game_go_to_stage()` log `[QA_STAGE]`. So `stage=2` can
appear in `blinds_select_to_ingame` only through the real transition, driven by
the BLINDS handler's CROSS -> `automated_event_push(AUTOMATED_EVENT_SELECT_BLIND)`
(`src/input/input_game.c:363-385`). The companion case, `ingame_pause_selftest`,
proves the round screen routes input once there.

Both cases use 15-frame holds and WARP as the starting point, because the menu
route is still blocked by B1 (`game_start_run` freeze) and by the focus order
above. Out of scope, deliberately: playing a hand and crossing to SHOP - deck
order comes from the game RNG and the shop capture needs a win-probability
retry loop (`save_states/README.md`), so neither can be asserted deterministically.

`qa_case.sh` also gained `QA_CASE_NO_KILL=1`, which skips its host-wide
`close-ppsspp.sh` pkill (blocker B2 in `save_states/README.md`) so a case can be
run on a machine that is running other sessions' emulators. Default behaviour is
unchanged.

## Tasks

- [x] Add `tests/integration/cases/blinds_select_to_ingame.case`
- [x] Add `tests/integration/cases/ingame_pause_selftest.case`
- [x] Correct the NAV RECIPE blocks in both save-state docs with the measured table
- [x] Annotate the B1 repro so its stale menu step is not copied
- [x] Guard `qa_case.sh`'s host-wide pkill behind `QA_CASE_NO_KILL=1`

## Verification

- [x] `qa_case.sh` PASS `blinds_select_to_ingame` - `[QA_STAGE] stage=2 (INGAME)
      sub_stage=0 layer=0 prev_stage=1` after `step 3/4 buttons=0x4000 for 15 frame(s)`
      (QA EBOOT built at `1423c2e1`, `QA_CASE_RUNTIME` pinned to a private copy)
- [x] `qa_case.sh` PASS `ingame_pause_selftest` - `[QA_STAGE] stage=2 (INGAME)
      sub_stage=12 layer=4 prev_stage=2`
- [x] Control: `qa_case.sh` PASS `warp_blinds_pause_selftest` (unchanged, same runner)
- [x] `QA_CASE_NO_KILL=1` honoured - the run printed the skip line and no sibling
      emulator was signalled
- [x] `make test` / pre-merge gate green
- [ ] Visual verification - not applicable (no drawing change)

## Context sync

- [x] No - change is internal to the test harness and its docs, no context update needed

## Notes

- Cases are run by hand (`bash tests/integration/qa_case.sh <case>`); CI has no
  case job, so these are regression artefacts for whoever drives the emulator,
  not a CI gate. `make golden-test` is unaffected.
- The two new cases are the first that assert a stage change caused by injected
  input rather than by `WARP`; they are the natural place to extend once B1 and
  the focus order are fixed (#1333 covers the focus model).
- Evidence excerpts were kept under `<local>/tmp/qa_case_*_<name>/markers_excerpt.txt`
  for the run referenced above; nothing from `<local>/tmp` is committed.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
