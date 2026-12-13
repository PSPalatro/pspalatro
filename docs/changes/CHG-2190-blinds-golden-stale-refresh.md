---
type: doc
status: done
area: project
tags: [chg, goldens]
---

# CHG-2190-blinds-golden-stale-refresh

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`make golden-sweep` failed `blinds` at 13922 px over tolerance, reproducibly on
both attempts (0 flaking). The frame was captured 2026-09-28 in `0a276c37` — the
same commit that last touched `src/screen/blinds.c`, so the blind-select draw code
itself has not moved.

What moved is what the screen draws around it: `src/ui/sidebar.c` has nine commits
since 2026-09-20, and #1931 (animate the sidebar top band between its three
occupants) landed **2026-09-29**, one day after this golden.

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
- [x] Identify the landed change responsible (#1931, sidebar top band)
- [x] Re-record `blinds` at `blinds:1`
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

Recorded in the same change as #2191 (settings) and #2192 (booster), which failed
the same sweep for the same reason. Three screens, one cause class: a feature
landed on a screen nobody re-captured.

Worth naming because it recurs: nothing forces a re-capture when a feature lands.
The blind-select host suite weak-stubs the draw and stays green (#2109), so there
is no signal between sweeps. The general fix is not in this change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
