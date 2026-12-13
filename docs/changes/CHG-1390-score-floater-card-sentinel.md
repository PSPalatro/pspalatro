---
type: change
status: archived
area: gameplay
tags: [chg, score,floater,card,sentinel]
created: |
---

# CHG-1390-score-floater-card-sentinel

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The Unit Tests (Host) job reached its run phase on Linux for the first time in #1389's PR
(#1391, merged as `12c49968`; run `34704879179` green). That run was also the first to
execute the suite with ASan and UBSan on — and produced the repo's first sanitizer finding:
two recoverable UBSan out-of-bounds reads in `event_init_show_number`
(`src/entity_event.c:618` and `:623`), each `index -1 out of bounds for type 'Card *[1024]'`.

The `-1` is not corruption, it is the established **"no card" sentinel**:

- the cashout money floaters pass it deliberately (`src/events_actions.c:524`, `:545`) —
  the floater is anchored to the sidebar, not to a card;
- the popup is drawn from `score_number.text` alone (`src/draw_gameplay.c:999`), and nothing
  in the tree ever reads `score_number.card` / `.joker`;
- the sibling accessor `aux_automated_event_get_card_draw` (`src/automated_events.c:141`)
  guards exactly this input with `card_index < 0`.

`event_init_show_number` was the one site that resolved the same (location, index) pair
without that guard, so the sentinel read 8 bytes before the array.

Why only UBSan sees it: the read stays *inside* the same object (the neighbouring struct
member), so ASan's shadow reports no redzone, and the Darwin branch of `tests/unit/Makefile`
drops both sanitizers (#1297) — the same Linux-only visibility that made the whole
#1373–#1389 series invisible until the job was mirrored in a container.

## Approach

- Guard each arm of the `switch(event->card_location)` with `event->card_index >= 0`,
  mirroring the sibling accessor; the existing `card = NULL` / `joker = NULL` initialisers
  remain the sentinel's result.
- **Deliberately not bounded by `card_count`.** The live counts cannot exceed the arrays
  (`MAX_CARDS`, `MAX_JOKERS`), so the sentinel is the only input that leaves them. A
  count-based bound would additionally null the anchor whenever a zone's count lags an index
  captured earlier (the hand shrinks after the index was taken) — a behaviour change this fix
  has no evidence to justify.
- New suite `tests/unit/test_score_floater_card.c` (88th target in `tests/unit/Makefile`,
  same link set as `EVICT_SRCS`: `entity_event.c` + `move_math.c` + `juice_math.c` +
  `test_stubs.c`) asserting (a) HAND + sentinel → `card` NULL and the floater still shown and
  typed, (b) PLAYED + sentinel, (c) JOKER + sentinel, and (d) positive controls — a real
  index still resolves its card and joker, so a guard that nulled the lookup wholesale cannot
  pass the file.

## Tasks

- [x] Guard all three sentinel sites in `event_init_show_number` (#1390)
- [x] Add the regression suite and its Makefile target
- [x] Verify RED→GREEN on the Linux mirror, then the full mirror

## Verification

- [x] **RED (pre-fix, Linux mirror: `psp-ut-linux:24.04`, gcc 13, ASan + UBSan)** — the new
      suite alone: `MAKE_EXIT=0`, then three runtime errors and an assertion abort:
      `entity_event.c:618:43` `Card *[1024]`, `:623:50` `Card *[1024]`, **`:628:48`
      `Joker [1024]`** — a third site this run surfaced that the CI run never did — plus
      `Assertion 'g_game_state.score_number.joker == NULL' failed`, `RUN_EXIT=134`.
- [x] **GREEN (post-fix, same command)** — `MAKE_EXIT=0`, `RUN_EXIT=0`, all four checks PASS,
      `report_lines=0`.
- [x] **Full Linux mirror** (`make -C tests/unit clean`, then `-k` build and `-k run`):
      `MAKE_EXIT=0`, `RUN_EXIT=0`, `All suites passed`, **102 PASS / 0 FAIL**, and
      **sanitizer reports 0** (was 2) with the new suite listed among the 88 targets.
- [x] macOS: `make -C tests/unit check-test-targets` passes; the new suite builds and passes.
- [x] CHG gate: `bash scripts/check-chg-record.sh` — passes.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- CI tolerates recoverable sanitizer reports — the job went green *with* these two — so this
  class can accumulate silently. Failing the run phase on any `runtime error:` line is a
  one-line job change; it deserves its own issue rather than being smuggled into this fix.
- The guard is applied to all three arms rather than the two UBSan happened to print: CI only
  ever exercised HAND and PLAYED, and the new suite immediately found the JOKER arm.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
