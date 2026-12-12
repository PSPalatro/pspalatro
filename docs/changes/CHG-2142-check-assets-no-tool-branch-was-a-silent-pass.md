---
type: fix
status: done
area: tooling
tags: [gate, fail-open, texture-size, no-tool]
---

# CHG-2142-check-assets-no-tool-branch-was-a-silent-pass

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`scripts/check-assets.sh` enforces a PSP GE hardware limit: a texture may not exceed
512x512. It measures a PNG by asking `sips`, falling back to ImageMagick's `identify`, and
on a host with **neither** it set `w=0; h=0`.

## The defect

The 512x512 test is `[[ "$w" -gt "$MAX_TEX" || "$h" -gt "$MAX_TEX" ]]`, guarded by
`if [[ "$w" -gt 0 && "$h" -gt 0 ]]`. With `w=0; h=0` the guard is **false**, so the rule was
skipped — and because no violation was recorded, the run printed `0 violation(s)` and
**exited 0**. It did not fail open with a warning; it reported the file as fine.

Reproduced with a 900x900 PNG, the two arms differing only in `PATH`:

| host | verdict |
|---|---|
| `sips` present | rc=1, `texture_size — 900x900 exceeds 512x512 max` |
| neither `sips` nor `identify` | **rc=0, "0 violation(s)"** ← the wrong answer was the passing one |

The file-size rules still ran, so the run looked healthy — which is why it survived. This is
the same shape as #2136's cppcheck step: a check that quietly stops checking and the gate
stays green.

## Approach

Two changes, because a check that cannot measure should still say so rather than shrug.

**1. Measure without a dependency.** A PNG's IHDR chunk is always first: the 8-byte
signature, a 4-byte length, the 4-byte type `IHDR`, then width and height as big-endian
`uint32` at bytes **16..19** and **20..23**. That is all the 512x512 rule needs, and it works
on a bare runner with no `sips` and no ImageMagick — the environment #2087 is about.

**2. If it still cannot measure, that is its own verdict.** Files whose dimensions are
unreadable are collected and reported under a `dimensions_unreadable` rule, which sets
`EXIT=1`. *Unchecked is not passed.* The 512x512 limit is a hardware constraint, so a file
nobody could measure is **unknown**, not within limits — and unknown must not read as
clearance.

### The byte-order trap, and why the obvious one-liner was wrong

My first version used `od -An -tu4 -j16 -N8 --endian=big`. On macOS that fails outright:

```
$ od --endian=big ...
od: illegal option --
usage: od [-aBbcDdeFfHhIiLlOosvXx] [-A base] [-j skip] [-N length] [-t type]
```

BSD `od` has no `--endian` and is little-endian, so a plain `-tu4` read returns **2214789120**
for a 900-wide image. Reading 4 hex bytes and swapping by hand — `od -tx1` plus `$((16#…))` —
is the one spelling that is correct on both BSD and GNU `od`. The comment in the script says
so, because the wrong version looks fine on Linux and fails on a maintainer's Mac.

## What I got wrong while testing this

**My first test fixture was invalid and the test still "passed" for the wrong reason.** I
built the fixture PNGs with `printf` from raw bytes. `sips` silently returned nothing for
those bytes — so the *with-sips* arm had no dimensions either, and the two arms agreed. My
own test was reproducing the very defect it was meant to catch. The suite now builds fixtures
with `python3` (already a gate dependency — `check-doc-index.py` is python), asserting a
real zlib IDAT and correct CRCs, and fails loudly if `python3` is absent. **A fixture the
tool cannot read cannot prove the tool agrees.**

**My first "does it bite?" check was meaningless.** I reproduced the defect by splicing the
file and left a dangling `fi`, so the script died with a syntax error and exited 2 — and my
non-zero assertions passed on garbage. Re-done with a faithful single-block replacement that
still parses, the suite then fails exactly where it should:

```
FAIL oversized texture PASSED with no image tool — the #2142 regression is live
FAIL no-tool rc=0 but sips rc=1 — verdicts diverge
FAIL a file whose size could not be read PASSED — unchecked must not read as checked
check-assets-dimensions: 2 passed, 3 failed
```

This is the #2108 lesson again: I twice read an exit code that belonged to something else
(a `tail`, then a syntax error) as the verdict of the thing under test.

## Verification

`tests/unit/check_assets_dimensions.sh` — 5 assertions, all four that matter proven to bite.

| case | no image tool | with `sips` |
|---|---|---|
| 900x900 (violation) | rc=1, `900x900 exceeds 512x512` | rc=1, identical |
| 256x256 (legal) | rc=0 | rc=0 |
| corrupt `.png` | rc=1, `dimensions_unreadable` | — |
| repo `assets/`, **111 real files** | **rc=0, 0 violations** | **rc=0, 0 violations** |

The 111-file row matters most: the fallback agrees with `sips` on every shipped texture, so it
is not inventing violations to look busy. `shellcheck -S warning` clean on both files.
`make -C tests/unit check-test-targets` — `OK — 102 suites, every one wired`.

JSON mode checked too: `status:FAIL`, `exit_code:1`, and the violation carries the measured
dimensions.

## Tasks

- [x] Reproduce both arms (same bytes, opposite verdicts)
- [x] Fall back to reading PNG IHDR — no external dependency
- [x] Read dimensions big-endian in a way that works on BSD *and* GNU `od`
- [x] Make "could not measure" a loud non-zero verdict, never a pass
- [x] Build valid test fixtures (the `printf` ones made `sips` return nothing)
- [x] Prove the suite fails against a faithful reproduction of the original defect
- [x] Register in `.PHONY` and the `run:` list; `check-test-targets` OK
- [x] Confirm no regression on the 111 shipped assets

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The test is registered in `.PHONY` and the explicit `run:` list rather than as a `*_TARGET`,
because that generator only understands C suites (`*_SRCS` + build rule). Shell suites
already use the explicit-list convention (`check-doc-index-selftest`, `check-hook-fast-lane`).
`make targets` still reports 102 suites — unchanged, as expected for a shell suite.

The durable lesson is the same one #2108 and #2136 each recorded separately: **a gate branch
that cannot do its job must fail loudly, not return a benign default.** `w=0; h=0` was the
benign default, and it was the *success* value for a rule whose job is to reject large
textures. Every such default should be read as "the check did not run", and the run must say
so.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]