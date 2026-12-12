# Unit-test suite assessment — 2026-10-01

Assessment of `tests/unit/` (82 suites, 30,232 lines, 3,729 `assert()` calls).

## Verdict

**Keep the suite.** It is fast (all 82 suites run in well under a minute of
wall-clock excluding harness startup), actively maintained (504 commits touching
`tests/unit` since 2025-09 against 1,569 source-touching commits), and it does
bite: 13 of the first 18 injected production bugs turned it red.

Do **not** prune it for size. Two suites needed rewriting or fixing, not
deleting — and one of those turned out to be worth keeping in a different form.

## Method: mutation, not inspection

Coverage and assertion counts both read as confident numbers and both lie. A
suite can link a module, call none of it, and stay green. The decisive question
is: inject a real bug, rebuild, does anything go red?

Two analysis traps were hit and corrected first — both had produced wrong
conclusions:

- A regex over `tests/unit/Makefile` reported `events_actions_tarot.c` as linked
  by **zero** suites. It is linked by six. `$(EVENTS_CHILDREN)` and
  `$(filter-out …)` need real `make -n` expansion.
- `nm -u` on the suite binaries is empty — they are statically linked — so
  "undefined symbols" counts 0 for all 82 suites and looks like a total finding.

Full write-up: `~/.hermes/skills/devops/psp-latro-tests/references/coverage-measurement.md`.

## What was wrong, and what was done

### 1. `test_consumable_effects.c` — rewritten (2,814 → 253 lines)

The largest suite in the repo asserted a **copy** of the consumable effect
logic. It made exactly one call into production (`card_is_stone`) across 91 test
functions. With the production Magician enhancement deliberately broken it still
printed 93 PASS lines and exited 0.

Replaced with a table-driven suite over the real
`automated_event_use_planet` handler, linked via `EACT_SRCS` — the previous
link set had no event handler in it, which is *why* the file could not call
production. Now covers all 12 planets: hand routing, chips, mult, level,
consumption, discovery, the shop-singles source path, the unhandled-zone guard,
and stacking.

Mutation-verified: **12 of 12** injected bugs caught (was 0).

### 2. `test_shake.c` — a 60% tolerance and a circular oracle

`NEAR` was `fabs(a-b) < 1e-3` against shake offsets of ~1.6e-3, so a 60% error
passed. Separately, one case computed its expected value *by calling the function
under test*. Added a relative tolerance with an absolute floor and literal
oracle values; removed the circular expectation.

Mutation-verified: the jitter frequency and amplitude mutants that previously
survived are now caught, along with 6 more.

### 3. `test_move.c` — an assertion that could never fail

Case (b) claimed to test the velocity clamp via a 2000 px warp, asserting
per-frame displacement ≤ 70 px. The spring converges to a peak of ~2210 px/s
against a 4200 px/s cap, so **the clamp cannot bind at any finite distance** — the
assertion passed for the wrong reason while the mutant survived 28 linking
suites. Rewritten to drive `vel` past the threshold directly, which is the only
way to reach the branch.

Mutation-verified: **4 of 4** clamp mutants caught.

### 4. `test_game_state.c` — `no_interest` runtime propagation

Added a Green Deck assertion that `game_start_run()` propagates
`cfg->no_interest` into `g_game_state.modifiers.no_interest`, with
`BACK_DECK_MAGIC` as the negative control. Caught in both directions (removing
the write and negating the condition).

### 5. `test_events_actions.c` — all seven enhancement tarots

Added table-driven coverage of the real conversion switch in
`events_actions_tarot.c`. Six injected tarot bugs now caught; previously the
Empress and Lovers mutations survived all six suites linking that module.

### 6. Two CI guards asserted a workflow that was deliberately deleted

`check_ci_local_parity.sh` and `check_hook_fast_lane.sh` both required
`.github/workflows/ci.yml`, removed in commit `e26c5705`. This blocked
`make run` before a single suite executed. Now: absent CI is an explicit
successful skip, local hook invariants still run unconditionally, and
CI-specific assertions **re-arm automatically** if a workflow reappears
(verified by fault injection).

## Known-remaining gap (not fixable as a host test)

One surviving mutant is **equivalent, not a gap**: the planet handler writes
`scoring.current_poker_hand` / `current_base_chips` / `current_base_mult` at
lines 912–914, which are overwritten by lines 944–946 before any read and then
zeroed by `PLANET_CLEANUP`. Only a render occurring *between* those two stages
could observe them. Reaching that needs a render hook, not a unit assertion.

## Coverage not addressed

`scripts/check-test-reachability.py` reports 29 `src/` modules (~9,375 lines,
~19%) no host suite can reach — including `graphics.c` (1,782 lines),
`screen/blinds.c` (853), `audio.c` (782), `ui_cashout.c` (362, and specifically
flagged as uncovered by the 2026-09 health audit). These need either a host
harness for the graphics/HAL layer or acceptance of the gap.

Separately, `test_graphics.c` copies `get_closest_power_of_2` from
`src/graphics.c` and tests the copy — the same tautology class as item 1, on a
much smaller scale. Not fixed; flagged.

## Verification

- `make -C tests/unit clean && make -C tests/unit run` → **82/82 PASS, rc=0**
- `python3 scripts/check-test-reachability.py` → no module lost reachability;
  4 modules gained (`screen/pause.c`, `screen/runinfo.c`, `ui/ui_run_setup.c`,
  `ui/ui_settings.c`) — baseline updated.
- `src/` tree verified **clean** after every mutation campaign.
- 12/12, 11/12 and 8/8 mutant-verification runs all restored production and
  re-confirmed green.
