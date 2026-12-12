---
type: doc
status: done
area: project
tags: [chg, tests]
---

# CHG-2199-run-arc-case

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

Every committed QA case stopped at INGAME. The shop, next round, boss blind and
cash-out panel are screens a run spends most of its wall-clock time in, and none
had an input path — their goldens are all captured with \`debug_warp_to()\`, which
emits no \`[QA_STAGE]\`, so a warp echo cannot satisfy any stage assertion.

## Approach

Two cases, split at the one seam that cannot be crossed by this driver:

**\`run_arc.case\` — entry half.** \`WARP BLINDS -> CROSS -> INGAME\` (a real
transition), then select three cards and play with **SQUARE**, which is the actual
play button (\`input_game.c:296\`). Previously nothing pinned SQUARE — the
\`ingame_play_hand\` case reaches \`[QA_HAND]\` through a path that never named it.

**\`run_arc_shop_exit.case\` — exit half.** \`WARP SHOP -> TRIANGLE -> BLINDS ->
CROSS -> INGAME\`, all real transitions. TRIANGLE from INGAME *discards* rather
than changing stage; it is the shop's Next Round button only while the SHOP handler
owns input.

**The seam, measured rather than assumed.** Clearing a blind needs ~15 hands: the
small blind wants 300 chips and the hand this driver assembles scores 20. The
shop is therefore entered by WARP, and the case header says so instead of hiding
the shortcut. \`run_arc.case\` stops at the hand and records the score instead of
pretending the blind fell.

**The settle budget is a finding.** \`game_save_run()\` runs on shop exit
(\`input_shop.c:14\`) and the guest ignores input while it does. At \`IDLE 400\` the
opening CROSS was swallowed and the case stopped one screen short of its own
assertion — which reads as "the shop is broken" rather than "I waited too
little". At \`IDLE 1200\` it reached INGAME once in three runs; at \`IDLE 2400\` plus
a second CROSS it did on both of two consecutive runs. The committed sequence is
the third, and the cheaper two are recorded in the case header so the next person
does not rediscover them.

## Tasks

- [x] Measure the settle budget for the shop-exit transition
- [x] Confirm SQUARE (not TRIANGLE) plays the hand
- [x] Land both cases and run the full suite

## Verification

- [x] Build passes (\`make clean && make\`)
- [x] Tests pass (\`make test\`)
- [x] Visual verification — n/a, stage-transition assertions

\`make qa-case\` is now **9/9** (was 7/7).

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
