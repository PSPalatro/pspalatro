---
type: test
status: done
area: project
tags: [tests, mutation, coverage]
---

# CHG-1973-unit-test-suite-tautologies

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

An audit of `tests/unit/` (88 suites) found four suites that stayed green while
the production code they name was deliberately broken. The largest,
`test_consumable_effects.c` at 2,814 lines, asserted a **copy** of the consumable
effect logic: 91 test functions and exactly one call into production. With the
production Magician enhancement broken it printed 93 PASS lines and exited 0.

The method matters more than the count. Assertion totals and coverage
percentages both read as confident numbers and both lie here — a suite can link
a module, call none of it, and stay green. Every finding below was established by
injecting a real bug, rebuilding, and confirming the suite went red.

## Approach

Fix each suite so it invokes production code, then prove it by mutation.

- `test_consumable_effects.c` rewritten (2,814 → 302 lines) as a table-driven
  suite over the real `automated_event_use_planet` handler. Its old link set
  (`CE_SRCS`) contained no event handler at all, which is *why* it could not call
  production; it now reuses `EACT_SRCS`.
- `test_shake.c`: `NEAR` was `fabs(a-b) < 1e-3` against shake offsets of ~1.6e-3,
  so a 60% error passed. Added a relative tolerance with an absolute floor.
  Removed a case that computed its expectation by calling the function under test.
- `test_move.c`: case (b) claimed to test the velocity clamp via a 2000 px warp,
  but the spring converges to a peak of ~2210 px/s against a 4200 px/s cap — the
  clamp cannot bind at any finite distance, so the assertion passed for the wrong
  reason. Rewritten to drive `vel` past the threshold directly.
- `test_game_state.c`: added `cfg->no_interest` → `modifiers.no_interest`
  propagation, `BACK_DECK_MAGIC` as the negative control.
- `test_events_actions.c`: table-driven coverage of all seven enhancement tarots
  through the real conversion switch.

Two traps worth recording, because both produced a wrong answer first:

- **A table read as its own oracle.** `poker_hand_base_chips[hand] == chips0 +
  g_planet_types[pt].chips` passes when the handler's write is deleted — the index
  and the expected delta move together. Expectations are now literals, and the
  table is asserted separately.
- **Non-unique anchors.** The planet handler contains
  `int poker_hand = planet_type->poker_hand;` twice (a SETUP and an APPLY stage).
  A single-occurrence replace hit the wrong one and produced a bogus "survives"
  for a mutant that is really caught.

## Tasks

- Audit `tests/unit/` by mutation rather than by assertion count
- Rewrite `test_consumable_effects.c` against the real planet handler
- Fix the tolerance and the circular oracle in `test_shake.c`
- Make the velocity-clamp case in `test_move.c` actually reach the clamp
- Cover `no_interest` runtime propagation
- Cover all seven enhancement tarots
- Document the assessment in `docs/audit/`

## Verification

- [x] Tests pass (`make -C tests/unit run`) — 88/88 suites, rc=0
- [x] Build passes (`make clean && make`) — see Notes; the PSP build in this
      checkout is blocked by an unrelated `ICON0.PNG` packaging path
- [x] Mutation-verified: each fix goes red when its bug is reintroduced
- [ ] Visual verification — not applicable, no UI change

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Two changes were made and then reverted, deliberately.** Patches to
`check_ci_local_parity.sh` and `check_hook_fast_lane.sh` to treat an absent
`.github/workflows/ci.yml` as a successful skip were needed on the base this work
started from, where CI was off. Rebasing onto current `main` showed **#1919 had
restored `ci.yml`**, which makes the skip path unreachable — `main` already
carries equivalent handling. Reverted rather than landing dead branches. The same
rebase showed `check-doc-index.py` is green on `main` (125 documents, 0
problems), so an earlier claim that the docs gate was red was an artifact of the
stale base and is retracted.

**`make clean` does not clear `build/generated/`.** After a clean, the texture
generator can fail with `tex_btn_options_28x43.c is not in assets/manifest.json
(orphan carray)`; the generator names its own fix in that message. A reused
worktree can hit this, a fresh clone will not.

**Known-remaining, deliberately not addressed.** One surviving mutant is
*equivalent*, not a gap: the planet handler writes `scoring.*` at
`events_actions.c:912-914`, overwritten by 944-946 before any read and zeroed by
`PLANET_CLEANUP`. Only a render between those stages could observe it, which needs
a render hook rather than a unit assertion. Separately, 29 `src/` modules (~19%)
remain unreachable by host suites, including `graphics.c` (1,782 lines) and
`ui_cashout.c` (362); and `test_graphics.c` copies `get_closest_power_of_2` and
tests the copy — the same tautology class, much smaller.

## See Also

- [[docs/audit/UNIT-TEST-SUITE-2026-10|Unit-test suite assessment]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
