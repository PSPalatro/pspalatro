---
type: change
status: active
area: project
tags: [chg, tests, host-test, link]
created: 2026-09-21
---

# CHG-1712-host-test-link-next-blind

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`make test` — the repo's own stated gate — was red on clean `github/main` (3ddae1cb / f18f8788) at
the host-test link step, and only there:

```
Undefined symbols for architecture arm64:
  "_game_go_to_next_blind", referenced from:
      _automated_event_skip_blind in events_actions_blind_booster-<hash>.o
ld: symbol(s) not found for architecture arm64
make[1]: *** [test_events_score] Error 1
make: *** [test] Error 2
```

`1a019a49 fix(#1682): route skip-blind transition through game_go_to_next_blind` (PR #1708, merge
`f9d2e78c`, ancestor of `github/main`) added the call at `src/events_actions_blind_booster.c:300`.
The function is declared in `src/game_api.h:38` and defined in `src/game.c:712`.
`tests/unit/Makefile`'s `ES_SRCS` links `../../src/events_actions_blind_booster.c` (through
`$(EVENTS_CHILDREN)`) but **not** `../../src/game.c` — the target's own comment records the design:
"The game.c functions those pull in are weak-stubbed in test_events_score.c." The target built before
the call existed, so nothing failed until the new reference appeared. The sibling targets that share
`$(EVENTS_CHILDREN)` (`AE_TARGET`, `JE_TARGET`, `EACT_TARGET`, `EBB_TARGET`) all link `game.c` and
were unaffected.

No lane can make `make test` green until this is fixed, which is why it was filed rather than
worked around: the #1700 doc-corpus lane hit it as the control that proved its own failure was not
its diff.

## Approach

Add the missing definition to the file's existing block of `game.c` doubles —
`test_events_score.c`'s "Stubs for game.c functions (weak — real ones win when linked)" — next to
`game_go_to_stage`, the other stage-transition entry point it already compromises on. Same shape and
same weak linkage as its ~60 neighbours, and as `test_stubs.c`'s weak `game_go_to_stage`.

It is inert in this suite: no case drives `AUTOMATED_EVENT_SKIP_BLIND` (the file pushes only
`ADD_SCORE`, `SCORE` and `CASH_OUT`), and the skip transition itself is exercised for real by
`test_events_actions_blind_booster`, whose link set is `EACT_SRCS` and therefore *does* carry
`src/game.c` — that is the suite that pins skip SMALL→LARGE→BOSS and the BLINDS landing in
CHG-1682. The comment added at the stub says both things, so the next reader does not have to
re-derive whether the no-op is load-bearing.

Alternatives considered and rejected:

- **Add `../../src/game.c` to `ES_SRCS`.** The target deliberately does not link it (see its own
  comment): `game.c` is the root of the app's call graph (ui/screen/input/audio), and the ~60 weak
  doubles the file already carries for that surface exist precisely to keep it out. The
  `EACT_SRCS` link set is what "links `game.c`" actually costs, and it is a materially wider set
  than `ES_SRCS`.
- **Put the stub in `test_stubs.c` instead.** No other target links `$(EVENTS_CHILDREN)` without
  `game.c`, so the shared home would not cover a second caller of *this* live reference; it would
  only move the ES-specific gap into a file loaded by every suite. (`test_stubs.c` is the right home
  for the *shared* case — it is where `game_go_to_stage` and #1389's `game_draw_voucher_hint` weak
  stubs live — and there is a shared case here of a different symbol; see Notes.)

## Tasks

- [x] File the issue (#1712) and claim the lease (`scripts/issue-lease.sh claim 1712 <session>`)
- [x] Add `game_go_to_next_blind()` to the `game.c` stub block in `tests/unit/test_events_score.c`
- [x] Reproduce before / verify after on the link alone, then on the whole gate
- [x] Change record + INDEX row

## Verification

- **Before** (this tree at 3ddae1cb, no other change): `make -C tests/unit test_events_score` →
  `Undefined symbols for architecture arm64: "_game_go_to_next_blind" ... make: ***
  [test_events_score] Error 1`. That is the mutant check for this change: deleting the added stub
  restores exactly this error, so the stub is what resolves the reference (not a neighbouring
  symbol or a linker accident).
- **After**: `make -C tests/unit test_events_score` → rc 0 (was 14 warnings + link error; now only
  the pre-existing `-Wunused-label` warnings from the `AUTO_EVENT_*` macros), and
  `./tests/unit/test_events_score` → `All scoring pipeline tests passed`, rc 0.
- **Same target with `dead_strip` off** (`make -C tests/unit test_events_score LDFLAGS=`, the
  #1377 technique for GNU-ld-like resolution): rc 0, no undefined symbols — the fix is not
  Darwin-only.
- **Whole gate**: `make test` → rc 0, `All suites passed` (17717-line log, no failing suite; the
  full unit build relinked `test_events_score` as part of the run).
- Not re-recorded: no golden is affected — no `src/` pixel, draw order or layout changed; this
  change is confined to a host test's link set.
- **Style**: `git clang-format --diff HEAD -- tests/unit/test_events_score.c` → empty diff, so CI's
  Code Style job is satisfied. The body is written multi-line (`{
}`) because `.clang-format` sets
  `AllowShortFunctionsOnASingleLine: None`; the `{}` one-liners in the same block are grandfathered
  lines, invisible to a changed-lines-only formatter, not the style to copy.
- NOT verified: the Linux host-unit job. Every Actions job is refused account-wide (#1532), so
  there is no CI verdict for this commit by either platform.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **Latent sibling of the same defect class, measured, left alone.** `src/game_state.c:652` (in
  `game_switch_stage`, added 2026-08-05 in e3c54390, i.e. long before #1682) calls the same
  `game_go_to_next_blind()`, and the suites that link `game_state.c` without `game.c`
  (`test_seal_pipeline`, `test_sidebar`, `test_ingame_screen`, …) therefore carry the same
  reference. Darwin's `-Wl,-dead_strip` collects the section because nothing in those binaries
  reaches `game_switch_stage`, so it has never failed a gate; relinking `test_seal_pipeline` with
  `LDFLAGS=` surfaces it as `_game_go_to_next_blind` (plus `_game_init_booster_items` and
  `_g_focused_node`, both also defined in `game.c`). This predates #1682, it is not what made
  `make test` red, and the honest fix for it is a decision about whether those suites should link
  `game.c` at all — three symbols in a shared stub is a different change from this one, so it is
  recorded here rather than smuggled in. Fixing it would mean putting all three in `test_stubs.c`
  (the #1389 pattern), where every suite pays for it.
- The pre-existing `reference to undefined symbol` failure mode the gate did catch is the one worth
  noting: `ES_SRCS` is hand-written, so *any* new call from a `$(EVENTS_CHILDREN)` file into
  `game.c` re-breaks this target at link time, with no compile-time signal. The stub block's header
  comment and the added per-stub comment are the map for the next one.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
