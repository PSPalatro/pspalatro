# CHG-1915-runinfo-golden-re-record

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

The `runinfo` golden (`RENDER_TEST_SCREEN=8`) failed at **25,388 px** over
tolerance. Same class of drift as #1864 (`blinds`): a screen that embeds shared
chrome nobody re-recorded after the chrome moved.

## Determinism established first

Two independent captures, compared directly — not inferred from a single run:

| Comparison | pixels |
|---|---|
| capture A vs capture B | **0** |
| capture A vs committed golden | 25,402 |
| capture B vs committed golden | 25,402 |

Bit-identical. So this is a stale golden, not flakiness. (This is the check that
mattered most: a single failing run says nothing about which side is wrong.)

## Cause

`runinfo_frame_120.raw` was last recorded at `974912ae` (ts `1789834342`,
#1650). Three sidebar changes landed after it:

| commit | ts | change |
|---|---|---|
| `fe688569` | 1790103485 | #1794 — sidebar true resize (44px pills, 36px buttons, full-size labels) |
| `a15e78c4` | 1790379933 | #1769 — one-card-at-a-time scoring, clean play zone, sidebar hand name |
| `64cb6f54` | 1790475101 | #1844 — the sidebar hand line shows the hand, not a selection placeholder |

`runinfo` is a **layer over the shop** — its own `subject` field in `golden.json`
says so: "the panel the SHOP's SELECT handler opens ... with the shop's own
sources listed alongside it because the layer's backdrop is drawn over that
scene". The sidebar is therefore in frame, and all three commits move pixels the
golden still shows in their old positions.

## The diff shape confirms it

Not a text band, and not the run-info panel itself:

```
columns differing on >200/272 rows: 4, 5, 6, ... (86 total)
y=100 x=4  golden=(70,110,94)  capture=(60,90,81)
y=200 x=4  golden=(69,110,92)  capture=(53,53,53)
```

The whole left edge differs on every row, and the capture is *darker* there —
consistent with widget backgrounds and margins moving, not with a faded frame.
Ruled out a fade or a black frame outright:

| | mean luma | non-black % |
|---|---|---|
| golden | 77.3 | 100.0 |
| capture | 69.7 | 100.0 |

Both frames are fully rendered, and the committed frame is a complete "Poker
Hands" panel. The run-info layer's own content did not change.

## Alternatives rejected

- **Blame the build stamp.** #1869's `__DATE__`/`__TIME__` mask already handles
  that, and this diff is a left-edge column spanning 86 columns and all 272
  rows — a stamp cannot produce that shape.
- **Treat it as a new defect in the run-info layer.** Nothing in the layer moved;
  the layer's own trigger and its state-based open condition
  (`src/main.c:1020-1033`, waiting on `sub_stage == SHOP_MAIN` and
  `!transition_active`) are unchanged. The screen waits on state rather than a
  frame number, so it is not timing-sensitive either.

## Verification

- Re-record: `1 recorded of 1 · 0 rejected · 0 could not run`, EXIT=0.
- Re-test: **GOLDEN PASS [runinfo], `pixels_over_tolerance: 0`**, EXIT=0.
- Three golden files only — `runinfo_frame_120.raw`, `.png`, and the `golden.json`
  hash/provenance. No code changed, because no code was wrong.

## Still open

`settings` (30,319 px) likely shares this cause, since it also embeds the
sidebar. It should be measured the same way — two captures, compared directly —
before anything is recorded, rather than assumed to be a mid-fade capture.
