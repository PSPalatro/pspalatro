---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2402-test-shadow-guard

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

R-4 of the consolidated risk register (#2310). The cluster #2284/#2288/#2290/
#2296/#2298/#2299/#2302 traces to one process failure: a host suite asserts
against a private copy of production behaviour, so the suite keeps passing while
the shipping code changes — a stale copy silently protects code that no longer
works that way.

Two gaps made this possible:

- `scripts/check-test-reachability.py` (#1288) answers whether a `src/` module can
  be **linked** from a host test. It cannot see that a suite linked nothing and
  restated the function instead — the R-4 shape exactly.
- That guard ran only in the local `scripts/pre-merge-check.sh`; a PR could fall
  out of the test graph with no CI signal.

No check rejected a production function re-implemented inside `tests/unit`.

## Approach

The durable piece is a function-level duplication guard, not a one-off sweep:

- `scripts/check-test-shadow-duplication.py` compares every top-level function in
  `tests/unit/*.c` against every function in `src/**/*.c`, whitespace-normalised.
  **Rule A**: same name and body. **Rule B**: same body, different name, body at
  least 120 normalised characters (a renamed copy; the `#2296` `bg_tune_felt`
  shape). The size floor keeps coincidental one-line helpers from being flagged.
- `tests/unit/shadow-duplication-baseline.txt` lists the copies that cannot be
  linked away without the production surgery #2324 owns, each with a reason. It is
  **shrink-only**: an unlisted copy fails, and a listed copy that has gone fails.
- The `--selftest` drives six fixtures (seeded duplicate, listed copy, clean tree,
  stale row, renamed-above-floor, short-renamed-below-floor) so the gate is proved
  to bite rather than trusted.

Shadow work in the tree:

- **Removed**: `test_events_score.c`'s copy of `game_apply_anaglyph_boss_tag`
  (mirror of `src/game.c:67`). Its CASH_OUT case moved to `test_events_cashout.c`,
  which links the real `game.c`; the ES suite keeps an inert `weak` stub so
  `events_actions.c` still links. Full disposition in the audit report.
- **Retained with reason** (baseline): the one-line accessors `ui_get_focused`
  (`test_input_matrix.c`) and `ui_is_overlay_active` (`test_menu_stubs.c`) — both
  for modules (`ui.c`, `ui_builders.c`) the suite's link set deliberately excludes.
- **Documented, not mechanically caught**: adapted copies (e.g. `ui_sort_layer_walk`
  in `test_input_rail.c`, `game_util_focus_top_row` in the input suites) whose
  bodies differ from production by more than whitespace. These are the reason the
  issue's architecture note asks for a declared adapter seam, and are left to #2324.

Two supporting changes:

- `RUNORDER=reverse` on the `tests/unit` suite runner, so
  `make -C tests/unit run` and `make -C tests/unit run RUNORDER=reverse` is a real
  order-independence probe — the #2302 cross-suite state aliasing is the class it
  catches. It did not exist before; it is added here.
- CI: a new required `test-shadow-guards` job runs the reachability check and the
  duplication check (real tree + self-test) on every PR.

**Change-record id.** `#2317`'s CHG id is already occupied on `github/main` by
`CHG-2317-bound-strcpy.md`, the R-3 (unbounded strcpy) record whose commit
`9b52e9b0` says `fix(#2317)` but describes R-3 of #2310. `scripts/check-chg-record.sh`
rule 2a is fail-closed on an id clash and names the resolution — file a derived
issue and key the record to it — so this landing is keyed to **#2402**, and a
follow-up on that issue records the mislabelled id.

## Tasks

- [x] Audit `tests/unit/**` for shadow copies; record removed / retained+why.
- [x] Convert the one removable behavioural copy (`game_apply_anaglyph_boss_tag`).
- [x] Add `scripts/check-test-shadow-duplication.py` with a shrink-only baseline.
- [x] Prove the check: seeded duplicate fails, clean tree passes (self-test).
- [x] Wire it as `tests/unit/Makefile` target `check-test-shadow-duplication`, in
      `run` and `.PHONY`.
- [x] Add `RUNORDER=reverse` and run both orders.
- [x] Add the required CI job for reachability + duplication.
- [x] File derived issue #2402 and key this record to it.

## Verification

- [x] Build number present: `make -C tests/unit run` derives it (host suite).
- [x] Tests pass: `make -C tests/unit run` green (see below).
- [x] Order-independence: `make -C tests/unit run RUNORDER=reverse` gives the same
      pass/fail as the forward run.
- [x] Duplication guard: `make -C tests/unit check-test-shadow-duplication` exits 0
      (2 listed copies, 0 unlisted) and its self-test passes 6/6.
- [x] Reachability: `python3 scripts/check-test-reachability.py --quiet` exits 0.
- [x] Format: `git clang-format --diff --commit github/main -- src/ tests/` clean.
- [x] Docs: `make check-docs` green (corpus + self-test + fast lane).
- [x] Change record: `bash scripts/check-chg-record.sh` passes.
- [x] Visual verification: not applicable — no UI/runtime change.
- [ ] `make clean && make` — **not run**: this host has no PSP SDK; the change
      touches only `tests/`, `scripts/` and the CI workflow, and the host suite is
      the relevant surface. `tests/unit` links the same `src/` sources the PSP
      build does.
- [ ] CI job execution — **not observed**: Actions is disabled at the repo level
      (billing minutes exhausted), so the new job will not run until Actions is
      re-enabled. The job is added correctly; no CI run is claimed here.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The audit report lives outside the repo at
  `<local>/.opencode/scratchpad/2317-shadow-audit.md` (working note, not part
  of the corpus).
- The `--selftest` fixtures are the durable evidence that the guard bites; they run
  in `make -C tests/unit run` and in the CI job, so a future edit that disarms the
  check fails a visible gate rather than silently weakening it.
- Residual adapted copies (section 3 of the audit) are the strongest argument for
  the declared test-build interface / adapter seam the architecture note proposes;
  they are deliberately out of scope for #2317 and belong to #2324.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
