---
type: doc
status: done
area: tooling
tags: [goldens, verification, gates]
---

# CHG-2617-not-recorded-wiring

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-03 |
| Owner | build agent |

## Context

#2617's prototype (`prototype/2617-not-recorded`, `62be4bad`) named a third verdict beside
pass (0) and could-not-run (2): **exit 3, NOT RECORDED HERE** — no assertion was made. The
state comes from the tree (`scripts/lib/golden-record.sh`): `recorded` (map + a frame),
`map-only` (map, no frames — option 1's public shape), `absent` (no map).

The prototype wired the make targets, `golden-update.sh`, the four record-dependent checks
and the check-phase pool, and its own report named what it had not reached. Those callers
still flattened the third state into the second: `golden-gate.sh` reported
COULD NOT AUDIT (or a harness failure) on a tree that was not broken, `release-gate`'s step
2c inherited that, `verify-loop.sh` failed the integration step on the missing frame, a
direct `golden-sweep.sh` call bypassed the make guard — and `check-golden-fixtures` still
refused to judge the **map**, which needs no frame at all.

Review of PR #2645 found three blockers in the first pass, all now fixed: the new
`golden-record.sh` dependency broke `check-check-family` (a live phase check), the writer
targets demanded the state they produce so `golden-update` could not record on a map-only
tree, and `golden-gate` claimed the anchor report was judged without consulting its exit.

## Approach

Carry the three-state contract into the callers, and split the one check that can judge
half a record.

- **`scripts/golden-sweep.sh`** owns the guard now, so a direct call inherits it.
  `--check-only` (is the harness free?) and `--dry-run` (what would the scope be?) stay
  above it: they answer about the harness and the map, not about pixels, and
  `pre-merge-check`'s step 0a-3 preflight depends on `--check-only`.
- **`scripts/golden-fast.sh`** guards after the docs-only decision. A docs-only diff
  compares zero screens by construction, so it needs no record; `--print-only` still
  refuses, because a screen list must not read as a pixel plan. The two make guards are
  removed so the script is the one owner (and `make golden-sweep
  GOLDEN_SWEEP_ARGS=--check-only` keeps working on a public tree).
- **`scripts/golden-gate.sh`** gains exit 3. The anchor report is git-only and still runs
  on a map-only tree (the map half is judged); a docs-only diff is exempt and still exits
  0. `check-golden-gate:3 -> not-recorded` joins `scripts/lib/verdict.sh`, and
  `verdict_gate_outcome` maps that state to `fail` — the conservative default, not a
  ruling on #2617's open question 3. If the map is present but the anchor report itself
  cannot be produced (no integration ref), the gate exits 2: no half was judged, and the
  sentence that said "was judged" was false.
- **The writer door is separate from the reader door.** `golden-record`, `golden-update`,
  `golden-seq --record` and `golden-scope` need the **map**, not the frames — a recorder
  creates the frames the `recorded` state is made of, and asking it for that state refused
  the only path that can produce it. `golden_require_map` refuses only `absent`, because
  `golden-update` writes anchors into `golden.json` and never creates one.
  `golden-scope.sh` owns that guard itself, so a direct call gets a state report instead of
  a Python traceback on an absent map.
- **`scripts/pre-merge-check.sh` step 2c** gets a `not-recorded)` arm with its own summary
  row. The exit code stays non-zero; the one line to change if the maintainer decides "no
  record ⇒ not the contributor's problem" is `EXIT_CODE=1` in the `not_recorded()` helper.
- **`scripts/verify-loop.sh`** gets a `NOT_RECORDED` step status, `"overall":
  "NOT_RECORDED"` in the JSON and exit 3. Its `PASS` used to cover a run whose only pixel
  gate never ran.
- **`tests/unit/check_golden_fixtures.py`** splits: on the committed record with no frames
  it judges the map (declared sources, closure, anchors, sweep coverage, gate parameters),
  skips checks 1-4, 7 and 8 with one named note, and exits 0/1 on the map. `absent` is
  still exit 3; a synthetic `--record`/`--golden-dir` still requires its frames. The phase
  now runs this check on a map-only tree and excludes only its selftest.

## Tasks

- [x] Branch `feat/2617-not-recorded` from `origin/prototype/2617-not-recorded`
- [x] Guard inside `golden-sweep.sh` and `golden-fast.sh`; drop the duplicated make guards
- [x] `golden-gate.sh` exit 3 + state row in `verdict.sh`
- [x] `pre-merge-check.sh` step 2c: its own `not-recorded` arm and summary row
- [x] `verify-loop.sh`: `NOT_RECORDED` step, overall and exit 3
- [x] `check_golden_fixtures.py`: map-only / absent split
- [x] Selftests: gate arms 12-14, fixtures-selftest map-only arms, pool selftest target
- [x] Before/after measured with the frames moved aside, then restored and hashed
- [x] Review blocker 1: `check_check_family` fixture carries `golden-record.sh` and a frame
- [x] Review blocker 2: writer targets require the map; recording measured on map-only
- [x] Review blocker 3: the anchor claim follows `STALE_RC`; unjudgeable anchors exit 2
- [x] `docs/project/WORKFLOWS.md`: step 2c's three outcomes

## Verification

- [x] `bash tests/unit/check_golden_gate_selftest.sh` — 80 passed, 0 failed
- [x] `bash tests/unit/check_golden_fixtures_selftest.sh` — 83 checks, 83 passed
- [x] `bash tests/unit/check_check_family.sh` — OK (the phase-pool check that was red)
- [x] `bash tests/unit/check_check_phase_pool_selftest.sh` — all cases behave
- [x] `bash tests/unit/check_golden_sweep_scope.sh` — 4 passed, 0 failed
- [x] `bash tests/unit/check_golden_capture.sh` — all cases behave
- [x] `bash tests/unit/check_golden_scope.sh` / `check_golden_json_style.sh` — pass
- [x] `python3 tests/unit/check_golden_fixtures.py --merge-candidate <HEAD>` — rc 0 on the full record
- [x] Map-only + runtime: `make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0"'` records and
      verifies one screen, turning `recorded` from `map-only` (measured with a stub EBOOT/emulator;
      no real EBOOT build)
- [x] `make edit-gate` — `verdict: ok`; `bash scripts/check-chg-record.sh` — ok
- [ ] `make test` / `make check-phase` / `make release-gate` — not run: another agent is
      running the suite, and this branch does not touch `src/` or the goldens
- [ ] `make landing-gate` — not run: it boots the emulator, and no frame can move here

## Context sync

- [x] Yes — updated `docs/project/WORKFLOWS.md` (step 2c now has three outcomes:
      could-not-audit, not-recorded, and the anchor-report-unjudgeable case)

## Notes

- **The map-only split is the interesting case.** Before: `check-golden-fixtures` printed
  one `FAIL menu: no frame at …` per screen and exited 1, which reads as 25 lost files.
  After: it judges the map, exits 0, and says `MAP VERIFIED, PIXELS NOT RECORDED`; break
  the map and the same run exits 1. The prototype had stopped at exit 3, which was honest
  but threw away a judgement the tree could still make.
- **One caller still cannot express three states: `landing-gate.sh`.** Its stage A calls
  `golden-fast`, so it will see exit 3, but its `case` maps every non-0/1/2 code to
  could-not-audit. It already refuses before that on a runtime-less public tree, so the
  message is "no runtime" rather than "no record". It is not touched here because
  `scripts/gates/landing-gate.sh` is #2612's surface and another agent is editing the move
  branch; the honest wiring is a `3 -> not-recorded` arm and exit 3, which is cheap once
  that lands.
- `verdict_gate_outcome` maps `not-recorded` to `fail`. #2617's question 3 ("does no record
  mean the gate fails?") stays open; this is the current behaviour kept explicit, not a
  decision.
- **`make` does not preserve 3.** GNU make turns every failed recipe into its own exit 2,
  so a `make golden-*` caller sees "could not run", not "not recorded"; only a direct
  script call carries 3. That is why the guard is inside `golden-sweep.sh` and
  `golden-fast.sh`, and why the phase excludes by name before running a target.
- **`golden-scope` derives on a map-only tree** — the map is its input, and PR #2645's
  review called the old refusal over-restricted. This decides #2617's question 4 in the
  "derive" direction. Its `--core` and reasons still print, so a caller can see that a
  comparison is not what was produced. An absent map is a state report (exit 3), not a
  traceback.
- **The writer's distinctness check is over the frames present.** A map-only tree that
  records one screen no longer fails `make golden-update` afterwards because the other 24
  frames are still absent. A full record behaves exactly as before.

## Follow-up: the decision record (2026-12-03)

`docs/research/goldens-decision.md` records the option adopted when #2617 closed — keep the
harness and the map, drop the frames — and keeps the measurements that chose it: the four
options' costs, the 18.41 MiB footprint that remains after #2644, the 81-target pool, and the
single map-only exclusion after the fixtures split. It also names the one practical gap the
choice leaves: no public CI job yet runs the host pool while printing a named `NOT RECORDED`
pixel line, because `run_check_phase.sh` turns any exclusion into exit 3 and
`.github/workflows/ci.yml` has no golden-aware job.

Three figures the merge moved are corrected there: the ticket's 28.24 MB is 18.41 MiB now
that #2644 has removed the `.ppst` and the three screenshots from the tracked tree; the
phase pool is 81 targets rather than 70; and a map-only tree excludes one check rather than
two, because `check-golden-fixtures` now judges the map.

`chg-new.sh 2617 goldens-policy` refused a second record for the issue
(`REFUSED: id 2617 is already used in this tree`), and `check-chg-record.sh` names folding
new material into the existing record as the correct move for one issue with one record
(#2008). This section is that fold; the index row is unchanged.

## Follow-up: the public default and the CI mode (2026-12-03)

The decision record named two gaps left by the option. Both are closed here, still under
#2617 because the decision is one issue.

- **The flip tools' default was wrong.** `tools/export_public_tree.py` and
  `tools/first_commit.py` shipped the 68 frames unless `--drop-goldens` was passed, so the
  safe shape needed a flag and a forgotten flag published game-derived bytes. Dropping is now
  the default; `--keep-goldens` opts back in for the private tree whose local pixel gate
  needs the frames. `--help` names #2617 and the adoption date as the reason. The old
  `--drop-goldens` is kept as a no-op that says so on stderr, because the unmerged flip
  runbook (#2650) passes it and a hard removal would break a documented step for no gain.
  The export's summary line now reads `goldens DROPPED — #2617 (adopted 2026-12-03)` (or
  `KEPT by --keep-goldens`), and the "Waiting on #2617" paragraph is gone. Without a
  goldens arm the default refuses (exit 2) rather than guessing a glob; `--keep-goldens`
  there leaves the frame in place and reports it as a finding (exit 1).
- **A map-only tree's phase has a public mode.** `tests/unit/run_check_phase.sh --public-ci`
  (environment form `PSP_LATRO_PUBLIC_CI=1`; `make -C tests/unit check-phase PUBLIC_CI=1`)
  partitions the excluded checks: on a `map-only` tree a `check-golden-*` exclusion is a
  pre-declared pixel non-assertion, printed as
  `Pixels: NOT RECORDED — no licensed copy in CI (no assertion made)`, and the exit follows
  the checks that did run (0 unless something failed). It is not a general skip licence:
  a failed check still exits 1, an `absent` map still exits 3, and a non-golden
  not-recorded target still exits 3. The mode is off by default, so a licensed copy keeps
  the three-state verdict.

Why the flag sits on `run_check_phase.sh` and not on `check-verify-assets.sh` or `make`:
that script is already where the exclusion is decided, replayed by name, and turned into
exit 3. A make-only flag would have to re-derive the skip set (`make` collapses every recipe
exit to 2), and the asset gate judges a different half of the tree. `make` forwards
`PUBLIC_CI=1` and nothing else.

The two-direction proof lives in `tests/unit/check_check_phase_pool_selftest.sh`: a map-only
fixture passes with the exclusion named, and a deliberately broken map — a one-screen
fixture record whose declared source names nothing, run through the real
`check_golden_fixtures.py` — still exits 1 with `FAILED check-golden-fixtures`, even with an
exclusion present. A third case proves an absent map still exits 3.

Not built here: the `.github/workflows/ci.yml` job that would call the mode. Actions is off
in this repository (#2577); the job belongs to the public flip, and `tests/integration/golden/
README.md` now describes the mode instead of the `workflow_dispatch` step that never existed.

Verified on `feat/2617-public-default`:

- [x] `python3 tests/unit/export_public_tree_selftest.py` — 29 passed, 0 failed
- [x] `bash tests/unit/check_check_phase_pool_selftest.sh` — all cases behave
      (public-ci pass, broken map red, absent map 3, plus the pre-existing cases)
- [x] `python3 tools/export_public_tree.py HEAD <tmp>` — 1,643 files / 14.11 MiB,
      68 paths / 18.41 MiB removed (the frames), verdict ok, exit 0
- [x] `python3 tools/export_public_tree.py HEAD <tmp> --keep-goldens` — 1,711 files /
      32.52 MiB, 0 removed, `goldens KEPT by --keep-goldens`
- [x] `python3 tools/first_commit.py --mode squash --out <tmp>` (dry run) —
      `guard rules 8 live + #2617 frames dropped`; `--keep-goldens` says `frames kept`
- [x] `bash scripts/check-chg-record.sh` — ok (amended the existing #2617 record)
- [x] `python3 scripts/check-doc-index.py` — docs corpus ok
- [ ] `make edit-gate` — not run to a verdict: a fresh worktree has no game-derived asset
      set, so the build stops at `make assets-from-game` before reaching the suites. The
      diff touches no `src/` and no asset, and the two selftests above are the checks it
      would select.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
