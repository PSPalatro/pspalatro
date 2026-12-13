---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2415-parallel-suite-run

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

The host suite phase — the loop under `check-color-constants`, which is a prerequisite of
`run` and the target that actually runs every suite (#2017/#2021) — executed its ~110
suites strictly one at a time:

```
for t in $targets; do ./$t > log 2>&1; rc=$?; cat log; ... done
```

Because the loop interleaved live output, the only way to parallelise it without a
nondeterministic report is to collect each suite's verdict first and print afterwards. On
this host the phase is 59.8s wall on a cold checkout (macOS first-exec of freshly linked
sanitizer binaries) and ~5s warm, so the local win is modest — but the serial loop is the
only reason a multi-core host cannot overlap the suites at all. #2317 added
`RUNORDER=reverse` to prove the suites are order-independent, which is what makes a
reordered *execution* safe; nothing consumes the *report* order, so it can be canonicalised.

Separately, cppcheck (pre-merge-check step 1b) is the dominant local cost — roughly 15–20
minutes over `src/` — and `PSP_LATRO_SKIP_CPPCHECK=1` already existed to skip it, but no
workflow page said so.

## Approach

- Keep the recipe where it is. `check-color-constants: all` is deliberately the suite
  runner (#2017/#2021) and `run` depends on it; restructuring targets is out of scope.
- Split the loop in two. An execution phase runs each suite and records its exit code to a
  per-suite `.rc` file under the run-log directory; the existing report/aggregate phase is
  unchanged except that it reads that `.rc` instead of running the binary, and iterates the
  forward list. Per-suite logs are preserved exactly as before.
- Bounded worker pool in POSIX `sh` (no `xargs` dependency, no `wait -n`, which macOS
  `sh` lacks): a sliding window of `jobs` backgrounded suites, `wait`ing on the oldest pid
  when at capacity. `jobs` is `PSP_LATRO_SUITE_JOBS` if set, otherwise
  min(CPU count, `SUITE_JOBS_CAP`, default 8). `jobs <= 1` takes the original foreground
  loop, so `PSP_LATRO_SUITE_JOBS=1` forces serial.
- The report is always emitted in `TEST_TARGETS` order (a `report` list captured before the
  reverse is applied), so a forward run and a reverse run are byte-identical.
  `RUNORDER=reverse` now changes only execution order — a stronger property than #2317's
  "must report the same pass/fail".
- The sanitizer scan is byte-for-byte the serial one — the same two greps against the
  extracted `waivers.pat` — just run at report time against the preserved log.
- `check-*` prerequisites are left serial, deliberately. `check-sanitizer-lane` shells out
  to a nested `make` in the real tree, and `targets` (a prerequisite of `check-test-targets`)
  rewrites the tracked `tests/unit/targets.mk` with a non-atomic `>` redirect; under `-j`
  both race the outer build and each other. Their wall time is the bulk of `make run`, but
  they are not the suite phase this issue targets, and auditing every script for real-tree
  writes is its own change.

## Tasks

- [x] Parallelise the suite loop with a bounded worker pool.
- [x] Preserve per-suite logs and the per-suite sanitizer scan.
- [x] Make the report deterministic (TEST_TARGETS order) and the aggregate unchanged.
- [x] Add the `PSP_LATRO_SUITE_JOBS` override; `=1` forces the serial loop.
- [x] Assess `check-*` parallelisation; left serial with the reason recorded.
- [x] Document the parallel default + jobs override and the cppcheck skip in WORKFLOWS.md.
- [x] Write this change record.

## Verification

- [x] `make -C tests/unit run` green (rc 0).
- [x] `make -C tests/unit check-test-targets` green.
- [x] `make check-docs` green.
- [x] Determinism, serial forward vs parallel forward: byte-identical after normalising the
      two per-process sources of variance — ASLR pointer addresses, and the `time(0)`-seeded
      Erratic count in `test_game_state` (`src/game_state.c:342` re-seeds when `run.seed` is
      empty). The *same* two line ranges are the only raw differences between two **serial**
      runs, which proves they are intrinsic to the suites and not to the loop.
- [x] Forward vs reverse: byte-identical (the report is TEST_TARGETS order for both), and
      the verdict set matches the pre-change serial-reverse run.
- [x] Failure paths: synthetic PASS / FAIL / unwaived-runtime-error / waived-runtime-error
      suites produce byte-identical output and exit code under the old serial loop, the new
      parallel loop, and the new `PSP_LATRO_SUITE_JOBS=1` loop.
- [x] `bash scripts/check-chg-record.sh` passes.
- [ ] Build passes (`make clean && make`) — **not run**: this host has no PSP SDK and the
      change touches only `tests/unit/Makefile` and one docs page.
- [x] Visual verification: not applicable — no UI or runtime change.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- Before/after wall clock for the suite phase on this host (warm; load average ~9.5 on 8
  cores during measurement, so the speedup is understated): standalone over the 126 report
  entries, serial ~5.2s → parallel ~2.3–2.5s; through `make check-color-constants`, 7.6s →
  5.9–6.8s (the remainder is a constant ~2.1s no-op `all` plus ~0.3s of check script). The
  cold first-exec cost (59.8s) is unchanged by parallelism.
- The loop lives under `check-color-constants: all`, not under `run:` directly. That is a
  deliberate consequence of #2017/#2021 and was preserved rather than "fixed".
- Emitting the report in TEST_TARGETS order also removes the one thing that made a reverse
  run's output differ from a forward run's, so the determinism check is now exact rather
  than verdict-only.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
