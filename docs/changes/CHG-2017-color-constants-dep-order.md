---
type: fix
status: done
area: project
tags: [build, tests, harness]
---

# CHG-2017-color-constants-dep-order

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`make test` — and therefore `make pre-merge-check` — is **red on a pristine `github/main`**.
Measured on a clean detached worktree with no local commits:

```
$ make -C tests/unit test
HARNESS ERROR: test_draw_shop is in TEST_TARGETS but was not built by all:
  ...
90 suite(s) unbuilt - aborting
make: *** [check-color-constants] Error 1
rc=2
```

This blocks every branch, including work that is otherwise green.

The target that runs the suites is `check-color-constants`. In `run:` it is **prereq 4**,
while `all` is **prereq 26** — and make builds prerequisites left to right. So from a
pristine checkout it ran 90 suites that had not been built yet, found every one missing,
and aborted.

It went unnoticed because the failure only appears when the binaries are absent. Any
worktree that had run `make -C tests/unit all` once — which every developer's editor and
every prior session here had done — sees it green.

## Approach

One prerequisite: `check-color-constants: all`. A target that runs a thing must depend
on that thing existing.

**The double `TEST_TARGETS` assignment reported alongside this is real but is not the
cause.** `tests/unit/Makefile` does assign it twice (lines 511 and 520), which is worth
cleaning up. But make's last assignment wins, both lists are complete, and `all` expands
to all 90 targets either way — verified directly against make's own database. Removing
the second assignment changes nothing about the failure; removing the prerequisite fixes
it entirely.

## Tasks

- [x] Reproduce on a pristine detached worktree of `github/main`
- [x] Identify which `run:` prerequisite actually fails, not the one the symptom names
- [x] Confirm the double `TEST_TARGETS` assignment is a red herring
- [x] Add the missing prerequisite
- [x] Verify the control in both directions on a clean checkout

## Verification

Both arms run on **fresh detached worktrees of the fix commit**, so neither inherits
built binaries — which is the whole point, since a warm worktree hides the defect.

| arm | `make test` | harness errors |
|---|---|---|
| with the prerequisite | **rc=0** | **0** |
| prerequisite removed (the #2017 state) | **rc=2** | **90** |

## Notes

Worth recording because the symptom pointed somewhere else three times: at the double
`TEST_TARGETS`, then at `all:` being defined before 90 of the target rules (it is not —
all 90 `*_TARGET` assignments are above it), then at make's built-in `%: %.c` rule (that
only explains why a *bare* `make` builds one suite, which is a separate and harmless
quirk of the default goal being line 72's `$(IMX_TARGET)`).

The actual fault was only findable by asking make for its own expansion of `run:` and
counting positions. Reading the Makefile did not surface it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]