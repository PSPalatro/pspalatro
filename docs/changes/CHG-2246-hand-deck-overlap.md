---
type: doc
status: done
area: project
tags: [ui, layout, golden]
---

# CHG-2246-hand-deck-overlap

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`HAND_SPLINE_W` was a bare 280 spanning canvas 39..319, 34px into the deck zone at `DECK_PILE_X`=285. The card spread is computed from that width, so from 5 cards up the last hand card drew over the deck pile (measured: N=5 right edge 411.3 vs deck 407; N=8 426.9).

## Approach

Derive the width from the deck zone — `HAND_SPLINE_W (DECK_PILE_X - HAND_SPLINE_X)` = 246 — so the spline ends where the deck begins and cannot drift back. Max card right edge at N=8 is now 396.7, 10.3px clear of the deck (covers hover/juice scale). Host test asserts the zone invariant plus card edges for N=1..8 in the existing ingame suite (revert fails the invariant, verified). Scoped golden re-record for the 7 hand-drawing screens only.

## Tasks

- [x] Derive `HAND_SPLINE_W` in `src/draw_api.h`
- [x] Host assertions in `test_ingame_screen.c` (bite proven: revert exits 1)
- [x] Re-record the 7 affected goldens; verify byte-identical second run + untouched others
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — ingame suite green incl. new assertions; revert fails; full `tests/unit run` green (see below)
- [x] Visual verification — 7 hand-drawing goldens re-recorded scoped (`ingame:2 cashout:7 mid-scoring:11 pause:13 booster_hand:14 won_end:15 lost_end:16`); second run byte-identical; non-hand goldens untouched

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
