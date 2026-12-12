---
type: change
status: archived
area: build
tags: [chg, test,reachability,guard]
created: |
---

# CHG-1288-test-reachability-guard

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`docs/audit/CODEBASE-HEALTH-2026-09.md` finding 1 measured 35 of 108 `src/*.c` modules
as unreachable from `tests/unit` — neither linked by the test Makefile nor pulled in by a
textual `.c` include, closed transitively. The cold set was part by-design (the HAL shim
cluster, `main.c`) and part genuine gaps the audit named item by item: `audio`, `asset`,
`archive`, `game_loop`, `input`, `stats`, `callbacks`, with `ui_cashout.c`'s cash-out logic
called out as the sharpest single item.

The 2026-08-07 batch of gaps was repaired by hand (#1253) and nothing was left behind to
stop the next one: reachability was a convention, not a check. The failure it permits is
silent by construction — drop a source from `tests/unit/Makefile`, or break a unity
`#include "x.c"`, and the module leaves every host test while the build stays green and
every test still passes. Nothing tests the absence.

Measured on this tree at the time of writing (main `4512a4a2`): **79 of 113 reachable
(70%)**, 34 unreachable.

## Approach

`scripts/check-test-reachability.py` implements the audit's BFS:

- **Roots** — every path named in a `*_SRCS` list in `tests/unit/Makefile`: the test TUs
  themselves plus the `../../src/**.c` links (152 paths on this tree; 0 unresolved).
- **Edges** — `#include "....c"` lines, resolved against the including file's directory,
  then `src/`, then `tests/unit/`. Three bases because this tree writes unity includes both
  bare (`"util_deck.c"`, relative to the sibling) and pathed (`"screen/ingame.c"`).
- **Nodes** — every `src/**/*.c`.
- **Failure rule — drop, not threshold.** The committed baseline
  (`tests/unit/reachability-baseline.txt`, 34 modules) records what is unreachable *now*.
  A module that was reachable and is not anymore fails the check. A module that becomes
  reachable is progress: it is printed as a baseline entry to remove, and `--update`
  rewrites the file. A missing baseline exits 1 rather than passing, so a deleted file
  cannot silently disable the guard. Exit codes: 0 no drop, 1 drop, 2 usage/IO.

Two deliberate rejections:

1. **No percentage target.** Modules unreachable by design will never be reachable, so a
   target would either be unreachable forever or low enough to hide a real loss. Loss is
   what the guard is for; growth is reported, never demanded.
2. **No per-cluster thresholds.** That would encode today's snapshot as policy and make
   progress (a screen gaining a test) look like a violation.

Wired in two places, because CI does not run the gate script:

- `scripts/pre-merge-check.sh` **Step 0f** (fail-closed, before the build step) — the gate
  that actually blocks a merge.
- `.github/workflows/ci.yml`, `unit-tests` job — one step after `make -C tests/unit run`,
  which is where the issue asked for it. Stdlib-only, so no new CI dependencies.

Also generalised `.gitignore`'s `tools/__pycache__/` to `__pycache__/` — the new script is
importable and leaves one behind.

## Tasks

- [x] Implement the BFS check with a by-cluster report
- [x] Commit the measured baseline (34 modules) and record the current numbers
- [x] Wire it as pre-merge Step 0f and as a CI step in the unit-tests job
- [x] Prove it fails on both loss modes and stays quiet otherwise
- [x] Run the full pre-merge gate on this branch

## Verification

Both loss modes, each proven with copy-based backups and a restored tree (never
`git checkout --`, which is how the last lane ate its own edits):

| Probe | Result |
|-------|--------|
| Drop the single `tests/unit/Makefile` link to `src/asset_root.c` | rc=1, `reachability dropped … src/asset_root.c` ✅ |
| Strip `#include "util_deck.c"` from `src/game_util.c` (its only live edge) | rc=1, `reachability dropped … src/util_deck.c` ✅ |
| Control: unrelated edit to a reachable module (`src/game_util.c` comment) | rc=0 ✅ |
| Restore, re-run | rc=0, working tree clean ✅ |
| `pre-merge-check.sh` with the guard forced red | exit 1, 8 PASS / 2 FAIL — the guard's, plus `make test` as that tamper's own consequence ✅ |
| Full `pre-merge-check.sh` on this branch (clean) | exit 0, 10 PASS / 0 FAIL, "ready to merge into main" ✅ |

- [x] Build passes (`make clean && make`) — via the full pre-merge run below
- [x] Tests pass (`make test`) — via the full pre-merge run below
- [ ] Visual verification — n/a (no UI change)

A true negative worth recording, because it looked like a guard failure at first: stripping
`main.c`'s `#include "screen/ingame.c"` does **not** drop `ingame.c`. `main.c` is itself
unreachable from tests, so that edge carries nothing; the live edge is elsewhere. The guard
was right and the first tamper target was wrong.

## Context sync

- [x] No — change is internal, no context update needed (`docs/ASSETS.md` names Step 0d for
      asset gates; the step list is not enumerated in project docs, so nothing to extend)

## Notes

- **The baseline is a floor, not a ceiling.** It records what is unreachable today so the
  check can fail on regression without demanding 100%. `ui_cashout.c` — the audit's sharpest
  single item — is in it: the module becomes reachable as soon as a test links it, and its
  cash-out logic is still untested. This guard makes such a module impossible to *lose*; it
  does not make it tested.
- The graph reproduces the audit's clusters and, read as a diff against the audit, shows the
  modules the intervening lanes brought back in: `draw_ui.c` and `graphics_procedural.c`
  (new tests), the `ingame`/`shop`/`booster` screens, `sidebar.c`, and
  `util_cards`/`util_deck`/`util_joker` via `game_util.c`'s includes.
- `--json` exists for tooling; `--quiet` is what the gate calls, so the report is only noise
  when something is wrong.
- The gate runs **every** step and exits with the accumulated code (`fail()` sets
  `EXIT_CODE=1` and the script ends `exit "$EXIT_CODE"`), so a red step does not stop the
  run. The forced-red run above therefore also shows its own `make test` failure — that is a
  consequence of the tamper, not a second guard firing.
- Follow-up this deliberately does not attempt: making any of the 34 reachable. That is the
  audit's item-by-item work, not the guard's.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
