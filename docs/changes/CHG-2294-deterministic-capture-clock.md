---
type: doc
status: done
area: project
tags: [chg, determinism, golden, 2294]
---

# CHG-2294-deterministic-capture-clock

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Golden captures were wall-clock contaminated: `g_real_time_sec` sampled the RTC
in all builds, driving the card tilt orbit, so every capture's phase depended
on emulator speed (bisect's ~244 px, documented 4004 px flakes, load-bearing
retry-once). This drives the clock from the frame counter on capture builds;
shipping behavior untouched.

## Approach

One conditional in `game_draw()`: under `FRAMEBUFFER_DUMP`,
`g_real_time_sec = g_global_frame_ticks / 60.0f` (the counter incremented two
lines above); otherwise the RTC sampling stands. `HOST_TEST` exclusion
preserved. All 25 goldens re-recorded once against the fixed phase (the tilt
at dump time legitimately differs from every wall-clock capture ever taken).

## Tasks

- Switch capture builds to the frame counter (draw_core.c, one conditional)
- Prove byte-identical consecutive captures on tilt-heavy screens first
- Re-record all 25 goldens via golden-update (anchor verification per screen)
- Full sweep green; make test; pre-merge gate

## Verification

- [x] menu/ingame/shop/booster_hand: two consecutive captures byte-identical
- [x] Full re-record verified per screen by golden-update (rc=0)
- [x] Full sweep 25/25, 0 flakes — every screen at 0 px over tolerance
- [ ] `make test`; pre-merge gate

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
