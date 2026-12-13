---
type: change
status: done
area: test
tags: [chg, tests, menu, tooling]
created: |
---

# CHG-1954-menu-suite-guard-rename

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

Follow-up to #1939 (PR #1946, merged). `tests/unit/check_test_targets.sh` decides
which Makefile variables build a suite by matching `/^[A-Z_]+_SRCS[ \t]*[:?]?=/` —
a block only enters the reachability guard if its name **ends in `_SRCS`**.

The menu suite landed as `MDSRCS`, which does not. The guard therefore never
inspected it, and `check-test-targets` reported `OK — 86 suites, every one wired`
while saying nothing about the menu suite. Verified against merged main: the guard
output contains zero occurrences of it.

The suite is not broken — it builds, runs and passes. It is **unprotected**: drop
`$(MD_TARGET)` from `TEST_TARGETS` and nothing goes red. That is the silent
wiring-drop class the guard exists to catch (#1293, #1310, #1323), now blind for
one suite.

This was not caught by `make pre-merge-check` in #1939 because the guard passed
while ignoring the block — the same false-green shape, one level down.

## Approach

Rename `MDSRCS` → `MD_SRCS` in `tests/unit/Makefile` (both the assignment and the
build rule's prerequisite), and leave a comment at the definition so a future
tidying pass does not put it back.

One file, three lines. No test or production code changes: the suite's inputs and
behaviour are untouched.

## Tasks

- [x] Rename the source list in the Makefile block
- [x] Update the build rule prerequisite to match
- [x] Comment the definition with the reason (so it survives a tidy-up)
- [x] Prove the guard now catches the suite when it is unwired
- [x] `make test` green

## Verification

- [x] Guard now names the suite. With `$(MD_TARGET)` removed from `TEST_TARGETS` in
      a scratch copy of the Makefile:
      `ERROR: MD_SRCS (line 242) builds a suite, but $(MD_TARGET) is not in
      TEST_TARGETS — the suite is never built and never run`
      Under the old name on main, that same check finds nothing (grep count 0).
- [x] `check-test-targets: OK — 86 suites, every one wired` with the renamed block
- [x] Tests pass (`make test`) — `test_menu_draw` rebuilt from clean and green
- [ ] Build passes (`make clean && make`) — unchanged from #1939; the PSP toolchain
      is not present in this environment and `make pre-merge-check` reports the
      psp-build steps as skips. The gate was run green in #1939 on the same tree
      minus this rename.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

No production code touched; `src/screen/menu.c` remains byte-identical to main.

The lesson worth keeping: a guard that reports `OK` is only evidence about the
things it can *see*. A block named outside its matching pattern is silently out of
scope, and the green result reads identically to a real pass. When a guard is
added or a block is added under it, prove the guard names the new thing — the
negative control here is unwiring the target and watching for the ERROR line, not
watching for the OK.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
