---
type: change
status: archived
area: build
tags: [chg, check,test,targets,rule]
created: |
---

# CHG-1565-check-test-targets-rule

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`check_test_targets.sh` guarded two directions and missed a third. It required every
target named by `TEST_TARGETS` to be *defined* above `all:`, and every defined suite to
be *named* by `TEST_TARGETS`. Neither asks whether a wired target has a **build rule** —
and a target with no rule does not fail loudly. make falls through to its built-in
`%: %.c` pattern, compiles that one test file without its `*_SRCS` companions (so
`test_stubs.c` is absent), and dies at link.

Measured 2026-09-19: the #1481 merge rebuilt `tests/unit/Makefile` from two refs and lost
the §5.8 block's rule while leaving `$(TEF_TARGET)` in `TEST_TARGETS`. `make test` exited 2
with `Undefined symbols ... "_g_settings", referenced from:
_graphics_draw_text_bmfont_impl`, and `make -C tests/unit check-test-targets` stayed
**green** the whole time. Restored by `3287da43`; this change makes the checker able to
see it, so the next one is caught at commit time rather than by whoever happens to run
`make test`.

## Approach

One more collection and one more branch in the existing awk pass: record every
`$(X_TARGET):` rule line, then flag a target named by `TEST_TARGETS` that is defined
before `all:` but has no rule. It is the third arm of the same `if/else if` chain, so a
target is reported once, by its first applicable fault — an undefined target is not also
reported as rule-less, and an unwired one stays the reverse check's business.

Rule *position* is deliberately not checked. In this Makefile the rules are legitimately
below `all:` (prerequisites expand at parse time, recipes at run time), so only the rule's
existence matters here; the ordering rule already covers the one variable that must be
early.

The self-test gains two cases: the new failure, and a guard that the new check does not
double-report the reverse direction's case. Its existing fixtures carried no rules at all
— true to the old file, but with this change they would have failed for two reasons at
once, so they now carry explicit rules (a fixture that is wrong twice is not a test of
either reason).

## Tasks

- [x] Collect build-rule lines in the checker and flag a wired, early-defined target with none
- [x] Fail with a message naming the target, its definition line, and the fix
- [x] Self-test case for the new direction, plus a no-double-report case
- [x] Give the pre-existing fixtures their own rules so each fails for one reason

## Verification

- [x] `make test` — exit 0, "All suites passed" (the checker is a prerequisite of `run`,
      so the widened version runs on every suite invocation)
- [x] `make -s check-test-targets` — `OK — 79 suites, every one wired, defined before
      all: (line 405), and carrying its own rule`
- [x] `bash check_test_targets_selftest.sh` — 7/7 cases pass
- [x] Control arm on the real file, not just fixtures: deleting the single line
      `$(ES_TARGET): $(ES_SRCS)` from a copy of `tests/unit/Makefile` makes the checker
      exit 1 naming `ES_TARGET ... defined (line 93) but has no build rule`; the
      unmodified file is silent
- [x] `shellcheck check_test_targets.sh` — clean (as it was before the change)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The failure signature worth recognising: make's built-in pattern rule links the test file
alone, so the undefined symbols name the suite's *other* sources, never the test file.
`_g_settings` / `_graphics_draw_text_bmfont_impl` is this shape, as was `_ui_strpool_fmt`
in the #1310 instance of the same mistake.

Two adjacent gaps deliberately left alone, since neither is what this issue describes and
both would want their own evidence: a rule that exists but omits its `*_SRCS` prerequisite
(`$(X_TARGET): $(Y_SRCS)`) still links the wrong set, and a target reached only through a
variable is skipped by design (`*_SRCS` values are matched literally).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
