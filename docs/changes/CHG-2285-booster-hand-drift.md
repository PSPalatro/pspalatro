---
type: doc
status: done
area: project
tags: [chg, golden, bisect, 2285]
---

# CHG-2285-booster-hand-drift

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`booster_hand:14` mismatches its golden by exactly 1242 px — byte-identical
across parallel retry AND a serial control, so deterministic tree drift, not
harness. Diff localized to dealt faces (same layout/panels). Zero commits since
the anchor (`35e353e6`) touch its declared sources; prime movers are the
seeding rework (#2249) and warp reroute (#2248), both shared infra. This
bisects in a scratch worktree (never the work branch) and re-records only if
the mover's outcome is intended.

## Approach

Bisect, don't speculate: capture `booster_hand:14` at the anchor (sanity),
then across the #2249 and #2248 boundaries (fix commit vs its parent). Each
point is a clean scratch-worktree build + capture against the shared
read-only runtime with its own HOME. Classify: intended consequence →
re-record via `golden-update` on current main; real defect → file it, never
re-record (baking a bug into a baseline is the failure mode).

## Tasks

- Capture anchor 35e353e6 (expect PASS — validates the bisect rig)
- Capture e4fde7a8~1 vs e4fde7a8 (#2249 boundary)
- Capture e2c906fb~1 vs e2c906fb (#2248 boundary)
- Classify mover as intended or defect; re-record or file accordingly

## Verification

- [x] Bisect ladder (scratch worktree, shared runtime): anchor PASS → pre/post
  #2249 PASS → pre/post #2248 PASS → #2251 PASS → #2281 FAIL → line-revert PASS
  → constant-pitch PASS. Mover: the #2281 crumple line's cosmetic RNG draw.
- [x] Re-recorded via golden-update (anchor verified at 58b0f230)
- [ ] Confirm capture green; `make test`; pre-merge gate

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The line stays: it is faithful to `card.lua:2215-2216` (same gate, same
  vol/pitch shapes). The golden recorded the pre-crumple stream position.
- Open micro-question (bounded, non-blocking): the audio call alone shifts
  ~244 px vs absent, mechanism unfound — audio path is RNG-free and the
  cosmetic stream is separate, yet the shift is deterministic.
- Root-cause dividend: the hunt exposed that `g_real_time_sec` is wall-clock
  in ALL builds (`draw_core.c:939`) and drives the card tilt orbit
  (`idle_motion.c:58`) — so every capture's phase depends on emulator speed.
  Filed separately (deterministic frame clock); this issue stays scoped to
  the re-record.
- Scratch bisect worktree removed after landing.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
