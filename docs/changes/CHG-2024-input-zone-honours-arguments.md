---
type: change
status: done
area: game
tags: [chg, game, input, focus-zone, 1831, 1846]
created: |
---

# CHG-2024-input-zone-honours-arguments

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`game_default_input_zone(enum GameStage stage, enum GameSubstage sub_stage, enum InputFocusedZone *out)`
(`src/game_state.c:1127`) takes the stage and substage as **parameters**. Two
branches then delegated:

- `src/game_state.c:1148` — the `GAME_STAGE_SHOP` branch
- `src/game_state.c:1181` — the `GAME_STAGE_BLINDS` branch

both doing `*out = (enum InputFocusedZone)game_util_get_default_focus_zone();`
— and that callee (`src/util_shop.c:350`) switches on
`g_game_state.stage_state.stage` and `.sub_stage`.

**On the SHOP and BLINDS paths the parameters were dead.** The answer was whatever
the global currently held, no matter what the caller passed. It worked only
because `game_go_to_stage()` assigns the globals *before* calling — an accident of
one caller, not a contract.

This matters because `game_input_update()` dispatches on that one field alone
(`src/input/game_input.c` ~line 136), so a zone computed from the wrong stage
routes input to a handler for a screen the player is not on. That is the shape of
both #1831 (the shop froze when returning from a pack) and #1846 ("Next Round does
nothing" / a blinds loop). Those were fixed at the call sites; this is why they
are reachable.

Found by `c2` while working #1782.

## Approach

**Pass the values through; do not re-table.** The comments at
`game_state.c:1145-1147` and `1177-1180` are right that delegating rather than
duplicating is what stops the two default tables from drifting, and that property
is preserved: there is still exactly **one** table.

- `util_shop.c` grows `game_util_default_focus_zone_for(stage, sub_stage, screen_layer)`
  holding the table, with the globals read as parameters.
- `game_util_get_default_focus_zone()` is **kept** and now delegates to it, feeding
  it the globals. Kept rather than replaced because four other call sites
  (`game_util.c:749`, `events_actions.c:1080`, `events_actions_tarot.c:822`,
  `debug_warp.c:127`) genuinely mean "where am I now", and rewriting them is scope
  this issue does not have.
- `game_state.c` calls the parameterised form with its **own** `stage` and
  `sub_stage`.

**`screen_layer` is still passed from the global, deliberately.** The caller does
not carry it, and neither branch can be reached with `LAYER_CASH_OUT` set: the
cash-out case is reached only through the `GAME_STAGE_INGAME` case of the table.
Passing a global here is honest about what is known, rather than inventing a
default that could disagree.

Rejected: dropping the parameters and making the function `void`. Smaller diff, but
the two call sites have stage/substage pairs that differ from the globals precisely
in the transitions the function exists for, so it would have preserved the trap and
removed the evidence of it.

## Tasks

- [x] Write the test first, with globals deliberately set to something other than
      the arguments, and show it failing on unmodified product code
- [x] Add the parameterised table in `util_shop.c`; keep the void form delegating
      to it so there is one table
- [x] Change both `game_state.c` branches to pass their own arguments
- [x] Add the weak stub for the new symbol in `test_stubs.c` and
      `test_events_score.c` — the void stub does not cover it, and 12 targets link
      `util_shop.c`
- [x] Confirm `test_shop_focus_zone`, `test_game_state`, `test_game_util`,
      `test_events_score` all still link and pass
- [x] Change record with its INDEX row

## Verification

Failing before the fix — `test_shop_focus_zone` against unmodified product code,
4 new checks failing and all 23 pre-existing checks passing:

```
FAIL: SHOP honours its arguments, not the globals (globals were MENU)
FAIL: SHOP honours the SUBSTAGE argument (booster), not the globals
FAIL: BLINDS honours its arguments, not the globals (globals were SHOP)
FAIL: BLINDS never answers with a SHOP zone even when the globals say shop
FAILED (4 failure(s))            rc=1
```

Passing after — same target, same checks:

```
ALL PASS (0 failure(s))          rc=0    29 PASS
```

- `make pre-merge-check` — rc 0
- `make check-docs`, `scripts/doc-status.py --check`, `scripts/check-chg-record.sh` — rc 0
- `test_game_state`, `test_game_util`, `test_events_score` — rc 0, no link errors

**The test bites because the globals and the arguments disagree in every case.**
With them in agreement the buggy code and the correct code return the same thing,
so a test written against the correct specification would have passed against the
defect. Each case sets the globals to a *different* stage from the arguments, and
one case pins the exact #1846 pair — globals at SHOP-main, arguments saying
BLINDS.

Not run: no PPSSPP session, so no on-device navigation. This is a pure input-layer
value computation with no render path, so the host suite is the gate.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

`game_default_input_zone()` already handled `GAME_SUBSTAGE_DECK_INFO`,
`GAME_SUBSTAGE_RUN_INFO` and the `INGAME` end-state substages by argument. Only the
two delegated branches were affected — which is likely why the defect survived so
long: most of the function did exactly what its signature promised.

The two pre-existing delegation checks (`game_default_input_zone agrees with
game_util_get_default_focus_zone for the shop`) still pass. That is now a weaker
statement than it looks — with globals and arguments in agreement it cannot fail —
but they are left in place rather than weakened deliberately; the new checks are the
ones that discriminate.

Refs: #1831, #1846, #1782 (where `c2` found it).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]