---
type: change
status: archived
area: project
tags: [chg, one,way,check]
created: |
---

# CHG-1550-one-way-check

| Field | Value |
|-------|-------|
| Created | 2026-09-18 |
| Last updated | 2026-09-18 |
| Owner | build agent |

## Context

`tests/unit/check_test_targets.sh` — a prerequisite of `run`, so `make test` and CI's unit-tests job both run
it — verified **one direction only**: every `$(…_TARGET)` *named by* `TEST_TARGETS` must be defined above
`all:`. It could not see the opposite mistake: a `*_SRCS`/`*_TARGET` pair that is defined and **named by
nothing**, i.e. a suite that is never built and never run, while the checker passes and `make test` prints
`All suites passed`.

That is not hypothetical. `SBD_SRCS`/`SBD_TARGET = test_sidebar` — #1285's suite, twelve cases of sidebar
build + update wiring — sat in exactly that state, with no rule and no `TEST_TARGETS` entry, while a
similarly-named `test_sidebar_bake` *was* wired, which is what hid it. It surfaced only when the suite was
needed: `make -C tests/unit test_sidebar` fell through to make's built-in `%: %.c` rule and failed to link,
with `undefined symbols` naming the other sources in its `*_SRCS` (`_g_game_state`, `_ui_build_sidebar`)
rather than anything in the test file. #1543 wired it; this lane makes the mistake impossible to repeat
silently, which is what #1550 asked for.

## Approach

- **The reverse check**, in the same awk pass: a `*_SRCS` whose value names a `test_*.c` builds a suite, so
  its sibling `*_TARGET` must appear in `TEST_TARGETS`. Deliberately conservative — a list that only reaches
  its test file through a variable (the `$(filter-out …)` derived lists) is not judged — so the check cannot
  fire on a legitimate pattern.
- **Direction-aware fix hints.** The original hint told the reader to move a block above `all:`, which is
  wrong advice for an unwired suite; the two failures now carry their own line.
- **A committed self-test**, because a guard that has only ever passed is not evidence: five fixtures in a
  temp dir (`check_test_targets_selftest.sh`) — the clean control, the unwired suite, the target defined
  after `all:`, the target named but never defined, and a Makefile with no `all:` rule that must be a hard
  error rather than a pass. Each asserts the exit code *and* the message.
- **Wired like its neighbours**: a `check-test-targets-selftest` target, a `run:` prerequisite, and a
  `.PHONY` entry.
- The checker's own `WHY THIS EXISTS` header now documents the second direction and the #1285 case, since
  that header is the file's spec.

## Verification

- [x] **The real orphan, from history**: `bash check_test_targets.sh <Makefile at 376eed5c~1>` →
      `ERROR: SBD_SRCS (line 159) builds a suite, but $(SBD_TARGET) is not in TEST_TARGETS — the suite is
      never built and never run`, rc 1. That is the defect this exists for, caught on the tree that had it.
- [x] **Quiet where it should be**: on this branch's Makefile → `OK — 77 suites, every one wired and defined
      before all: (line 389)`, rc 0.
- [x] **The original two cases still bite** (no regression): a target defined after `all:` → rc 1; a target
      named but never defined → rc 1. Both are self-test fixtures.
- [x] **The self-test fires on its own fault**: its first version had a fixture that defined the
      "undefined" variable, the checker legitimately passed it, and the case failed — caught before the
      guard shipped, which is the whole point of committing it.
- [x] `make -C tests/unit check-test-targets-selftest` → five PASS lines and `all cases behave`, rc 0
- [x] `bash -n` clean; `shellcheck -S style` clean on both scripts
- [x] `PSP_LATRO_SKIP_CPPCHECK=1 make pre-merge-check` — the gate, which now runs the self-test as part of
      `make test`; CI cannot run at all (the account's Actions quota), so the gate is the evidence

## Context sync

- [x] No — a checker, its self-test and the Makefile wiring; the checker's own header is its spec and was
      updated with it
- [x] Ran `bash scripts/check-context.sh` — passes in the gate run

## Notes

- The same one-way shape exists in `check-ci-parity`: it asks whether every `make` surface in
  `.github/workflows/ci.yml` has *a* local entry point, not whether that entry point is reachable from
  anything. Not changed here — it is a different question, and this lane should not quietly widen a second
  checker.
- This was the third check this session found to exist in name and never execute, after the conflict-marker
  gate failing open (fixed by #1517/#1518) and the golden frames having no CI job at all (#1511). The
  common shape, worth naming: the guard and the thing it guards were written by the same hand in the same
  pass, and nothing exercised the guard against a tree that should fail it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
