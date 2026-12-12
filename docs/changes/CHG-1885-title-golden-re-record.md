# CHG-1885-title-golden-re-record

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

The `title` golden (RENDER_TEST_SCREEN=4) is stale against `main`: 2807 px over
tolerance, in one tight band at y=206..250. Follow-on from #1869, the
`__DATE__`/`__TIME__` build-stamp mask.

## It is not flaky — it is old

The obvious worry after #1869 is that `title` is still nondeterministic. It is
not. Two headless runs of the merged-mask build:

```
run A vs run B: 0 px differ across 0 rows   -> STABLE
```

An earlier comment on #1869 read the harness's `REJECTED title` as a flake
signal. It is only the capture-vs-anchor check, and the anchor here is simply
old. The two claims cannot both hold, and the direct measurement settles it.

## What the 2807 px is

All of it in y=206..250, and all of it expected:

| | capture | golden |
|---|---|---|
| the wordmark | `LocalThunk`, fully drawn | **a flat orange rectangle** |
| version | `v3222` | `v2677` |
| timestamp | `00:00:00` (the mask holding) | a real wall-clock time |

The golden was recorded from a build where the **wordmark texture had not
finished painting** — it is a blank orange rectangle where the logo should be.
The current build draws it correctly, so the reference is wrong, not the
renderer.

The version number moves on every commit by design: `VERSION_SHORT` is the
commit count. The timestamp is fixed by #1869's mask.

## Approach

Re-record. No code change is warranted and none is in this change.

## Alternatives rejected

- **Re-record before measuring stability** — that is what produced a bad record
  earlier in the session. A re-record is only meaningful once the screen is known
  to be reproducible, which is the measurement above.
- **Treat the blank wordmark as a rendering bug and fix the loader** — the current
  build paints the wordmark correctly. The fault is the reference, not the
  renderer, and reading the golden is what established that.

## Outcome

```
screens: 1 recorded of 1 · 0 rejected (capture disagreed) · 0 could not run
GOLDEN PASS [title]: pixels_over_tolerance: 0
```

It will hold: the only moving elements left are the version number, which is
legitimate, and the timestamp, which the mask fixes.

## The general lesson

A golden can be stale for a reason that *looks* like a bug in the frame — a
texture that had not loaded when it was recorded renders as a flat rectangle,
which reads as "the logo is broken" rather than "the reference predates the
fix". The diff numbers alone did not say which of the two was wrong; reading the
golden did.

Same shape as #1864 (`blinds`, 297 px): a batch re-record that updates some
screens and not others leaves the rest in exactly this state.
