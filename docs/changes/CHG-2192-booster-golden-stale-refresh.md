---
type: doc
status: done
area: project
tags: [chg, goldens]
---

# CHG-2192-booster-golden-stale-refresh

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`make golden-sweep` failed `booster` at 1671 px over tolerance. The frame was
captured 2026-09-27 at `b33567d8` (#1843), and `src/screen/booster.c` changed
2026-10-02 in `d7e7ca43` (#2051, "the booster pack opening beat — sealed, torn,
then revealed") — i.e. *after* the golden.

The diff is small (1.3% of the frame), consistent with a pack graphic that
animates rather than a layout move.

## Approach

Re-record the frame at `blinds:1` against the current build, rather than
re-anchoring the record or waiving the diff.

Re-anchoring (as #2147 and #2083 did) is for goldens whose pixels are still
correct but whose `game_build` label drifted. That is not this case — the pixels
are genuinely stale, so an anchor edit would have left a known-wrong golden in
place. Waiving picks the screen out of the gate entirely, which loses the only
regression signal this screen has (#2109: the host suite weak-stubs its draw).

Cost: the frame is re-derived, so any real blind-select regression captured after
2026-09-29 is now invisible. Accepted — it was already invisible against the
stale frame.

## Tasks

- [x] Reproduce the diff on current `github/main` (`make golden-sweep`)
- [x] Identify the landed change responsible (#2051, pack opening beat)
- [x] Re-record `booster` at `booster:9`
- [x] Confirm `0 px over tolerance` against the frame's own anchor
- [x] Re-run `make golden-sweep` — 20/20

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification (if UI change) — pixel comparison only; the frame was
      compared by the harness against its own anchor, not by eye

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Recorded in the same change as #2190 (blinds) and #2191 (settings), which failed
the same sweep for the same reason.

**The `booster:9` / `booster:12` trap.** `GOLDEN_ALL_SCREENS` maps `booster:9`;
screen 12 is the shop *after* a pack is taken (#1831), a different screen.
Re-recording with `booster:12` writes shop art into the booster golden, prints
RECORDED, and the sweep then fails by **125537 px** — 75x worse than the original
stale frame. Nothing about the command fails; the mapping is invisible from the
screen name. A follow-up worth filing: `golden-update.sh` should reject a `name:id`
whose id disagrees with `GOLDEN_ALL_SCREENS`, or print the mapping before it
records.

Also note the frame is *not* animated at frame 120 — the capture verified `0 px
over tolerance` against its own anchor twice, so this screen is deterministic
despite the pack-opening beat, which was an open question while diagnosing.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
