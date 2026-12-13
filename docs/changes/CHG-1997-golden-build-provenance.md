---
type: doc
status: done
area: test
tags: [golden, provenance, gate]
---

# CHG-1997-golden-build-provenance

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | <agent> |
## Context

`tests/integration/golden/golden.json` records a per-screen `game_build`. For
`booster` it read `v0.14.2-1303-gf8f93c59`, while `booster_frame_120.png` was last
written by `b33567d8` — the recorded build 42 commits behind the file it
describes (154 as of the issue's measurement). Every check in
`check_golden_fixtures.py` passed: the anchor is a real ancestor of main (check 5),
the recorded `sha256` matches the committed bytes (check 3), and the preview
decodes to them (check 7). Nothing asked whether the two halves of the record
agree about *when* the frame was rendered.

That matters because check 6 prints one verdict — "presumed stale" — for two
opposite situations:

- **drifted**: the anchor is old, code that draws the screen moved, nobody
  re-recorded. The fix is to re-record.
- **mis-recorded**: the frame *was* re-recorded, so the pixels are current, and
  the `game_build` label was left naming the older build. The pixels are fine and
  the label is wrong. Re-recording would overwrite a correct baseline and destroy
  the evidence that it was correct.

Acting on the second as if it were the first is the specific loss #1997 names, and
it is why `c2` declined to build #1479's sequence gate on booster.

## Approach

Add **check 8** to `tests/unit/check_golden_fixtures.py`: for each screen, could
the recorded build have produced the bytes committed beside it?

The test is whether a commit touching that screen's declared `sources` landed
between the recorded build and the commit that last wrote the `.raw`. If one did,
the recorded build's tree does not contain that code, so it cannot be the build
that rendered the frame — whatever its `sha256` matches. If none did, the old
anchor is the normal correct state of a golden whose screen has not moved, and the
screen passes.

This is deliberately **not** "is the anchor old". Age is check 6's number and it
reports it on purpose (#1600): a hard gate on it would be red for every UI PR with
no way for CI to clear it. Age and provability are different questions, and only
the second is decidable without a runtime.

Three decisions, each measured rather than assumed:

**The `.raw`, not the `.png`.** The `.raw` is the frame and the artifact the
capture harness writes `game_build` beside (`ppsspp_headless_smoke.sh`, the
`--update-golden` block). Measured on this tree, the two files are last touched by
the *same* commit for all eleven screens, so judging both would decide the same
eleven questions twice. If that ever stops holding, the divergence surfaces in
check 7 as a pixel difference, which is the better place for it.

**The `g` prefix is consumed, not compared.** `v0.14.2-1303-gf8f93c59` is a
`git describe` string; the anchor is `f8f93c59`. `recorded_anchor_sha()` returns
group 2 of the existing `ANCHOR_DESCRIBE` / `ANCHOR_COUNT_SHA` patterns. A parse
that kept the `g` would not fail on one screen — it would fail *every* screen at
check 5 with "anchor does not exist in this repository", reading like rot rather
than a bug. The selftest asserts the provenance verdict is reached from a
describe-form record, which is what proves the prefix was dropped.

**Grandfathered visibly, not landed as re-recorded values.** Part 2 of #1997 —
re-recording the five affected screens — needs a deployed runtime, which this
environment does not have and no CI lane has. Landing re-recorded values would mean
asserting a build produced pixels nobody re-rendered. So the five screens are
waived in `golden.json`'s new `provenance_waivers` object, each entry naming the
commit that moved its code and why it is deferred. The waiver lives in the record
rather than in the checker so the list of known-mislabelled screens is reviewable
beside the labels it qualifies, and a re-record retires its own entry by rewriting
`game_build`. An entry naming a screen the record does not have fails: a stale
waiver would outlive a rename and silently stop qualifying anything.

A waived screen still prints `WAIVE`, its reason, and a closing note that it is "a
known mislabelling, not a passing golden". The waiver defers the failure; it does
not launder it.

## Tasks

- [x] Measure all eleven screens: which commit last wrote each `.raw`/`.png`, and
      what its recorded `game_build` names
- [x] Establish the discriminating invariant (source-touching commits in the window)
      rather than a raw distance comparison
- [x] `recorded_anchor_sha()` — consume the `git describe` `g` prefix
- [x] `bytes_landing_commit()` — path derived from `--golden-dir`, not hardcoded
- [x] Check 8 in `check_golden_fixtures.py`, after check 6 (it consumes `sources`)
- [x] `provenance_waivers` in `golden.json`, five entries, each with its evidence
- [x] Selftest arms on a throwaway repo with real commits: the failing case, the
      passing control on identical history, the parse, the waiver, the stale waiver
- [x] Module docstring: what check 8 asks, and why it is not check 6's question
- [ ] **Part 2 of #1997 (deferred, needs a runtime):** re-record `booster`,
      `blinds`, `cashout`, `shop`, `run_setup` and empty `provenance_waivers`

## Verification

- [x] `python3 tests/unit/check_golden_fixtures.py` → rc 0. Six screens `ok` with
      the "nothing that draws this screen changed in between" verdict (credits,
      ingame, menu, runinfo, settings, title — menu is 8 commits behind its bytes'
      commit and still honest, which is the false positive the design avoids), five
      `WAIVE` with their evidence.
- [x] The gate bites, proved not asserted: with `provenance_waivers` emptied, the
      same run exits 1 naming five screens.
- [x] `bash tests/unit/check_golden_fixtures_selftest.sh` → **67 checks, 67 passed**
      (56 before this change, measured on `HEAD` in a clean export, not estimated). New
      arms: a record whose build predates a
      screen-drawing commit fails and says re-recording would overwrite a correct
      baseline; the same frame on the same history, anchored at the commit that
      wrote it, passes; the `git describe` form reaches the provenance verdict
      rather than a nonexistent-anchor failure; a waived screen passes but reports
      `WAIVE` and calls itself not a passing golden; a waiver naming an unknown
      screen fails.
- [x] The control arm caught a real bug while the arms were being written: the first
      draft hardcoded `tests/integration/golden/…`, so the synthetic arms silently
      measured the real tree's history. `bytes_landing_commit()` now derives the path
      from `--golden-dir` and returns None for a fixture outside the repository —
      "nothing was established", never "nothing is wrong".
- [x] `make pre-merge-check` green

## Context sync

- [x] Yes — updated:
  - [x] `docs/changes/INDEX.md` — CHG-1997 indexed

## Notes

**A third failure class, not in the issue.** `run_setup` is not the booster shape.
Its `game_build` names `1153c1d2`, which is **not an ancestor** of `4e9d8010`, the
commit that wrote its bytes: a later merge clobbered that screen's record half —
the class #1719 fixed for `ingame`. Check 8 reports it separately and says so
("the clobbered-record shape"), because its fix is to restore the record half, not
to re-record. Measuring rather than assuming the issue's shape is what surfaced it.

**What the four in-window screens have in common.** In `blinds`, `cashout`, `shop`
and `booster`, the landing commit itself moved the source *and* re-recorded the
frame. The capture harness writes `sha256` and `game_build` together, so in these
four the `sha256` was refreshed while `game_build` was not — the harness's
ordering, not carelessness. Any fix should look there first.

**A stated blind spot.** `sources` is curated per screen and deliberately omits
shared draw infrastructure (`src/graphics.c`, `src/ui/ui.c`, `src/draw_core.c`),
so check 8 inherits that gap: a window whose only change is to shared draw code is
not detected. This is #1600's stated blind spot and is not widened here. The
predicate is deliberately conservative in that direction — it under-reports rather
than failing a screen whose label may be fine.

## See Also

- #1997 — the issue; part 2 is the deferred re-record
- #1912 — the *anchor reachability* problem, which this is not (all anchors resolve)
- #1719 — the clobbered-record shape, found here in `run_setup`
- #1728 — check 7, the preview half
- #1600 — check 6, the drift report this makes readable
- [[docs/changes/INDEX|Change Records]]
- [[HOME|Back to Home]]