# CHG-1892-credits-golden-re-record

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

Follow-on from #1869. The `credits` golden (RENDER_TEST_SCREEN=10) had been red
at 1154 px. Its cause was identified then: the diff is one tight band at
y=228..255 carrying the compile-time build stamp.

```
capture : v00:00:00   <- a build compiled at midnight
golden  : v04:04:11   <- the recording build
```

`src/ui/ui_menu.c:215` drew `__DATE__ " " __TIME__`, which expands at compile
time, so a golden capturing that strip can never pass twice. #1869 masked it
under `FRAMEBUFFER_DUMP` (PR #1879, `0c1497f0`) but deliberately re-recorded
nothing, because `title`'s stability had not yet been measured.

`title` was then measured (0 px across two runs) and re-recorded in #1885
(PR #1888, `f98fa6cc`). `credits` is the remaining half of the same pair.

## Approach

Re-record. No code change: the mask is already on `main` and does its job.

## What this confirms about #1869

The mask made both screens winnable. `title` passed at 0 px; `credits` passes at
**29 px**, inside the 0.5 % ratio tolerance. The 29 px is the version number
(`VERSION_SHORT` is the commit count, so it legitimately moves between the
recording build and any later one) — the same movement #1864's `blinds` golden
also has at 297 px.

So the two screens that were **unwinnable by re-recording** are now
**winnable**, and the residual differences are the legitimate kind.

## Verification

```
screens: 1 recorded of 1 · 0 rejected (capture disagreed) · 0 could not run
GOLDEN PASS [credits]: pixels_over_tolerance: 29, ratio within tolerance
```

Provenance moves with the build, as it should:
`credits` now records `v0.14.2-1384-gf98fa6cc`.

## Alternatives rejected

- **Re-record before measuring** — the mistake that produced a bad record
  earlier. A re-record is only meaningful once the screen is known to be
  reproducible.
- **Also touch `title` in the same change** — already done and landed in #1885.
  Keeping them separate means each change's evidence is attributable.

## Still red

- **`settings`** (30319 px) — a different problem: pixels are *different colours*,
  not dimmer, so the frame is caught at a different point in a fade. Needs the
  fade settled before the dump, which is a real change to the capture path.
- **`runinfo`** (25388 px) — unexamined.
- **`blinds`** (297 px, #1864) — the same legitimate version-number movement,
  filed separately.
