---
type: doc
status: done
area: project
tags: [change, hygiene, 2446, 2433, 2445]
---

# CHG-2446-suite-erosion-guard

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`check_test_targets.sh` reads `tests/unit/Makefile` in isolation: every
`$(..._TARGET)` referenced by the suite list must be defined above `all:`. That
catches a suite declared out of order (#1310). It cannot catch a suite that is
simply **absent**, because a file with no reference to the suite is
self-consistent — the guard passes.

That absence is what squash-merging a long-lived branch produces. The branch
carries the `tests/unit/Makefile` it had at cut time; every suite merged since is
orphaned — its `*_TARGET` and `*_SRCS` block vanish, and nothing complains. The
suite stops running and the merge goes green.

The archived branch `archive/fix/2157-suite-erosion-guard` (commit `fac57fd5`)
recorded seven instances in a single session, each of which would have merged:

| PR | what was silently dropped |
|---|---|
| #2099 | `AUD_SRCS` lost `../../src/audio.c` — reverted #2072's real-source link |
| #2099 | `JNEG_TARGET` deleted outright — removed #2090's invariant |
| #2116 | `AUD_SRCS` + `AUD_TARGET` deleted — orphaned `test_audio.c` |
| #2097 | a `docs/changes/INDEX.md` row — orphaned a change record |
| #2144 | `BLD_TARGET` absent — orphaned `test_blinds_draw.c` |
| #2134 | same, plus stale reachability rows |
| #2088 | absorbed 36 files of unrelated merged work |

The commit cited `#2157` in error — that issue is "dispatch.py --execute prints
'done' when it dispatched nothing", is closed, and is covered on `main` by
`CHG-2157-dispatch-execute-honest.md`. The guard therefore had no issue of its
own, and its two files (`check_suite_erosion.sh`, the change record) were on no
branch but the archived one.

## Approach

Re-cut onto `main` rather than cherry-picked. The archived branch's base predates
#2418, which parallelised the check phase: `main`'s `run:` now depends on
`check-phase`, which drives `run_check_phase.sh` over the `CHECK_TARGETS` list.
A blind cherry-pick would have re-introduced the old serial `.PHONY` / `run:`
wiring and collided with the current structure.

The guard's logic is unchanged from `fac57fd5`. What changed is its home and its
wiring:

- Filed **#2446** as the guard's real issue (the archived commit's `#2157`
  reference is to an unrelated, closed subject).
- Added `tests/unit/check_suite_erosion.sh`, which compares this branch's
  `tests/unit/Makefile` against `PSP_LATRO_REF` (default `github/main`). For every
  `*_TARGET` defined on the reference, the branch must still define it. Loss
  fails; gain is progress and passes. It reads two files, runs no `make`, needs
  no emulator, and takes under a second.
- Added a `check-suite-erosion` recipe and wired it into both `.PHONY` and
  `CHECK_TARGETS`, so `make -C tests/unit run` executes it in the phase pool —
  following `main`'s structure instead of the branch's old `run:` line.

An intentional suite removal is declared in the change record and re-run with
`PSP_LATRO_ALLOW_SUITE_REMOVAL=1`.

## Tasks

- [x] File #2446 (the guard's real issue; the archived commit cited #2157 in error)
- [x] Port `tests/unit/check_suite_erosion.sh` onto `main` (logic unchanged)
- [x] Wire `check-suite-erosion` into `.PHONY` and `CHECK_TARGETS`
- [x] Prove the guard bites with a control arm (delete a `*_TARGET`, restore)
- [x] Run the full suite (`make -C tests/unit run`)
- [x] Add this change record and its `docs/changes/INDEX.md` row

## Verification

Every claim below is a run of the shipped guard, not a reading of it.

**Pass** — this branch against `github/main`:

```
$ make -C tests/unit check-suite-erosion
OK: no suite lost; 112 suites defined.
exit 0
```

**Control — the guard bites.** With `AUD_TARGET = test_audio` deleted from
`tests/unit/Makefile`:

```
$ make -C tests/unit check-suite-erosion
FAIL: 1 suite target(s) present on github/main are GONE here:
      AUD_TARGET

  Each of these has a *_SRCS block and a rule on github/main that this branch dropped.
  Merging orphans the source file: nothing builds it, and nothing complains,
  because check_test_targets.sh only reads THIS file and finds it self-consistent.

  Either rebase onto github/main and keep them, or state the removal in the change
  record and re-run with PSP_LATRO_ALLOW_SUITE_REMOVAL=1.
make: *** [check-suite-erosion] Error 1
exit 2
```

The script's own exit code is 1 (`make` reports 2 for a failed recipe). The
`AUD_TARGET` line was then restored and the guard re-run:

```
$ make -C tests/unit check-suite-erosion
OK: no suite lost; 112 suites defined.
exit 0
```

**The full suite still passes** with the guard wired in:

```
$ make -C tests/unit run
All suites passed
exit 0
```

## What I did not establish

- Whether CI runs this. It is a PR-time check, and `github/main` still compiles
  and runs no test on push (#2087); until that lands, the guard fires when a
  person or the pre-merge flow runs it.
- That the seven historical instances above would each be caught today. They are
  cited from the archived branch's record; only the single control arm
  (`AUD_TARGET`) was re-driven here.
- That it detects content *changes* within a suite's sources. It sees presence,
  not strength: a branch can keep `AUD_SRCS` and still weaken what it links.

## Context sync

- [x] No — the guard and its wiring are self-describing in the script header, the
      Makefile comment, and this record. No key path, architecture or workflow doc
      changed.

## Notes

- The archived branch's `CHG-2157-suite-erosion-guard.md` and its INDEX row stay
  archived. The record is keyed to #2446; #2157's own record on `main`
  (`CHG-2157-dispatch-execute-honest.md`) is a different subject and is not
  touched.
- `check_test_targets.sh` remains the ordering guard it was; this one is the
  complementary *presence* guard. Both are wired into the phase pool.
- One step of the branch-backlog clearing (map #2433, ticket #2445): this was the
  one archived branch whose work nothing else reproduces.

## See Also

- [[tests/unit/check_test_targets.sh|the ordering guard this complements]]
- [[docs/project/WORKFLOWS|Git workflow — the stale-branch pattern]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
