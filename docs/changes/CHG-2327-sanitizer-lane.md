---
type: doc
status: done
area: project
tags: [tests, sanitizers, coverage]
---

# CHG-2327-sanitizer-lane

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

#2327 read "host unit tests run with sanitizers disabled". Half of that is right and half is
not, and the difference decides what to build.

CI's `Unit Tests (host)` job runs on `ubuntu-latest`, where `tests/unit/Makefile` compiles every
suite with `-fsanitize=address,undefined` — so the acceptance clause, "touched modules can be
validated with sanitizer-enabled host tests in CI", already held. What was actually missing was
the other half of the evidence line: `ASan/UBSan are disabled on Darwin`. The macOS branch of the
same `ifeq` dropped *both* sanitizers, so a local `make test` on a Mac ran with none, and a
finding a Mac would have caught reached a developer only as a CI failure.

Measured, rather than assumed: Apple clang 15 (Darwin 25.5.0) cannot start AddressSanitizer at
all. It aborts before `main()` with

```
AddressSanitizer: CHECK failed: sanitizer_malloc_mac.inc:189
"((!asan_init_is_running)) != (0)"
```

reproduced by a three-line `malloc`/`strcpy` program with no project code involved — the
toolchain, not our flags. UBSan in the same environment works and reports normally. So Darwin
gets UBSan and Linux keeps `address,undefined`.

The second gap is the one the repository keeps paying for: a sanitizer is a CFLAGS *string*, and
a string is not coverage. Revert the flag — or land a branch that drops it, as this one did — and
every suite still prints PASS in the same column as before. The run log cannot tell an
instrumented green from an un-instrumented one, and #1398 is the same shape one level down.

## Approach

Three parts, in order of what they buy:

1. **Darwin gets UBSan.** One flag pair in the macOS branch of `tests/unit/Makefile`, with the
   `sanitizer_malloc_mac` abort recorded next to it so the next reader does not chase the CFLAG.
   The finding scan in `run` is already platform-agnostic and matches the same
   `ubsan-waivers.txt`, so Darwin and Linux agree on what is tolerated — no second waiver list.
2. **A gate that proves the lane can catch.** `check-sanitizer-lane` builds
   `tests/unit/sanitizer_lane_probe.c` through the Makefile's own `sanitizer-lane-probe` target
   — i.e. with the same CFLAGS the suites use, never a copy, which would drift — and requires a
   diagnostic back. `check-sanitizer-lane-selftest` builds the same probe both ways and requires
   exactly one to report, so the gate cannot degrade into a green light wired to nothing (the
   #2129/#2159 pattern this repo has hit three times). Both are prerequisites of `run`.
   The probe uses UB (an out-of-bounds stack index) rather than a heap error so one probe judges
   both lanes: ASan and UBSan each report it, and it needs no Sanitizer that Darwin lacks.
3. **The expectations are written down** in `docs/project/WORKFLOWS.md`, because the real hazard
   is a developer reading a green macOS run as covering leaks it cannot see.

Judgement calls:

- **Not fixing ASan on macOS.** The abort is in Apple's runtime, pre-`main`, with no project code
  on the stack; there is no CFLAG that reaches it. Chasing one would be the "fix the gate instead
  of the finding" failure. The honest answer is that leak/use-after-free coverage lives in CI.
- **Gate over documentation alone.** Documenting "sanitizers should be on" would not have caught
  the Darwin branch that turned them off, because nothing read the branch that was selected.
- **The probe is not a suite.** Its source is deliberately not `test_*.c`: `check-suites-can-fail.sh`
  would correctly call it vacuous (it returns 0 and asserts nothing), because that is what it is.

## Tasks

- [x] Measure what actually runs per platform (Linux already `address,undefined`; Darwin none)
- [x] Confirm the ASan failure is the toolchain, not our flags (three-line repro, no project code)
- [x] Enable UBSan on Darwin; keep Linux unchanged
- [x] Add the probe, the gate, and the selftest; wire both into `run` and `.PHONY`
- [x] Fault-inject: strip the sanitizer, watch the gate fail, restore it, watch it pass
- [x] Document expectations in `docs/project/WORKFLOWS.md`

## Verification

- [x] Build passes (`make clean && make`) — full PSP build `make EBOOT.PBP` exit 0 (10,953,183 bytes)
- [x] Tests pass (`make test`) — `make -C tests/unit run` exit 0 on macOS with UBSan enabled: 0 suite failures, 0 unwaived findings across all suites; gate proven to bite (FAIL with the flag stripped, ok with it on)
- [ ] Visual verification (if UI change) — n/a, build/test wiring and docs only

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The fault injection is the evidence that matters here: with the probe built sans sanitizer the
  gate exits 1 and says the lane is not instrumented; rebuilt through the Makefile it exits 0 and
  prints the bounds report. That is the difference between a gate and a comment.
- `-fno-sanitize-recover` is deliberately *not* set, matching the Linux lane: UBSan must be free
  to continue so a suite's findings are collected and judged against the waivers, rather than
  aborting on the first one.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
