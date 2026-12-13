---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2418-checks-jsafe

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`make -C tests/unit run` spent most of its wall clock in its ~54 `check-*`
prerequisite targets — measured ~5.5 min on an 8-core host, the dominant cost of
the target. #2415 parallelised the suite loop but deliberately left the check-*
prerequisites serial, because parallelising them was unsafe in two ways:

- `targets` (a prerequisite of `check-test-targets`) rewrote the tracked
  `tests/unit/targets.mk` with a non-atomic `> "$OUT"` redirect. Under `-j` that
  races the outer make, a sibling check's make, and itself: a reader can observe a
  half-written, valid-looking but empty list, and an unchanged rewrite bumps the
  mtime of a tracked file.
- `check-sanitizer-lane` drove a nested `make` in the real tree. A nested make that
  inherits the outer `--jobserver-fds` competes for the outer make's tokens (the
  classic sub-make deadlock) and two makes build the same tree concurrently.

## Approach

1. `gen_targets_mk.sh` now stages the output in a temp file beside `targets.mk` and
   renames it into place — same directory, same filesystem, so the rename is atomic
   on POSIX. If the bytes are identical to the existing file it does not write at
   all, so an unchanged `make targets` leaves the tracked file's mtime alone.
2. `check_sanitizer_lane.sh` forces its nested make serial (`-j1`), which disables
   jobserver mode for that build and takes it out of the outer pool. The probe is a
   single object, so there is nothing inside it to parallelise.
3. The check-* prerequisites moved out of `run:` into `CHECK_TARGETS`, run by a new
   `check-phase` target through `run_check_phase.sh`: a bounded POSIX-shell worker
   pool (min(cpu count, `PSP_LATRO_CHECK_JOBS_CAP=8`), `PSP_LATRO_CHECK_JOBS=<n>`
   override, `=1` for serial) that runs each target as its own `make -C . <target>`,
   captures its output to a per-target log, and replays the logs in `CHECK_TARGETS`
   order. Output is therefore byte-identical to the serial prerequisite order and
   does not depend on the worker count. Each nested make is taken out of the outer
   jobserver by stripping `--jobserver-fds`/`-j` from `MAKEFLAGS` (forcing `-j1`
   instead would print GNU make's `-jN forced in submake` warning into the captured
   log, making the phase's output depend on the outer make's `-j`).

`check-color-constants` (the suite runner, not a check) stays a direct prerequisite
of `run`. The two order-only selftests (`check-roadmap-counts-selftest`,
`check-eboot-media-deps-selftest`) are deliberately not in `CHECK_TARGETS`: make
runs each once inside its parent's nested make, and listing them as well would
execute them twice and duplicate their output.

Trade-off: serial `make run` aborts at the first failing check, while the pool runs
every check and reports all failures. That is a strictly more informative failure
mode and does not change a green run.

## Tasks

- [x] Make `targets` write atomically (temp file + rename) and skip an unchanged rewrite
- [x] Make `check-sanitizer-lane` safe under an outer `-j` (nested make forced serial)
- [x] Add `run_check_phase.sh` bounded pool with deterministic, order-preserving replay
- [x] Prove the pool in `check_check_phase_pool_selftest.sh` (order, determinism, verdict)
- [x] Rewire `run` to `all check-phase check-color-constants` and define `CHECK_TARGETS`
- [x] Document the pool and its knobs in `docs/project/WORKFLOWS.md`

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification (if UI change)

Oracle (check-* phase, 54 targets, same order):

- Serial vs parallel output, normalizing only intrinsic per-run differences
  (timings, mktemp suffixes, throwaway-repo shas, a genuine lease race, and a
  load-dependent contention WARN that a serial run emits too) is byte-identical —
  all four captured runs (serial ×2, parallel ×2) normalize to one sha256.
- `make -C tests/unit run` and `make -C tests/unit run RUNORDER=reverse` both exit 0
  and report "All suites passed".
- `make -j8 check-test-targets check-sanitizer-lane check-check-phase-pool-selftest
  check-gate-wiring` run six times: all pass, `targets.mk` content and mtime
  unchanged, no temp files left behind.

Wall clock (8-core host): check-* phase 379–417 s serial → 178–182 s parallel
(~2.2×); a full `make -C tests/unit run` fell from 10:05 to ~5:30–7:20 depending on
host load.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The pool's width is `min(nproc || sysctl -n hw.ncpu, 8)`; `PSP_LATRO_CHECK_JOBS=1`
  restores the exact serial loop, which is the oracle's control arm.
- Timing samples in `check-pre-push-hook` are load-sensitive: under a loaded host
  the slowest sample can exceed half its budget and print a WARN. That WARN appears
  in serial runs too, so it is not caused by the pool.
- Follow-up: #2415 (suite-loop pool) is a sibling change to the same `run` target;
  whichever lands second will need a trivial rebase of the `run:` line.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
