---
type: feat
status: done
area: test
tags: [golden, test-harness]
---

# CHG-1479-sequence-golden-dump

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

Motion is unreviewable. The dump frame is a per-screen constant, so animation —
the deal stagger, a juice impulse, the scoring choreography — is judged by eye or
not at all: it either happens to land on the one captured frame, or it is never
evaluated at all.

`RENDER_TEST_DUMP_FRAME` captures exactly one. A sequence makes the intermediate
states reviewable.

## Approach

`RENDER_TEST_DUMP_FRAMES` — a comma-separated list, e.g.
`RENDER_TEST_DUMP_FRAMES=40,48,72`. Every frame is dumped as
`frame_<screen>_f<NNN>.raw`.

**The frame number is in the filename.** That is the whole point: a sequence
golden whose files are ordered only by convention cannot be told apart from a
re-shuffled one.

Two decisions that keep this safe:

- **Mutually exclusive with `RENDER_TEST_DUMP_FRAME`**, and deliberately not a
  replacement for it. With `RENDER_TEST_DUMP_FRAMES` undefined the build is
  **byte-identical** to a build without this change (measured: 0 differing bytes
  in `EBOOT.PBP` against HEAD), so the eleven committed goldens keep their exact
  frame and their exact pixels.
- **`assetpoc_dump_to(path)` extracted** so both the single-frame and sequence
  paths share one dump call rather than duplicating the ms0: path construction.
  The only statement removed from `assetpoc_dump_sweep` is a closing `#endif`,
  which moved with the block.

## Tasks

- [x] `RENDER_TEST_DUMP_FRAMES` sequence dump, frame number in the filename
- [x] `assetpoc_dump_to()` extraction shared with the single-frame path
- [x] Captured and committed `ingame_f040/f048/f072` (.png + .raw)
- [x] Byte-determinism verified across two runs
- [x] Host suite unaffected (rc=0)
- [x] **Deal sequence** — `ingame_f008/f012/f020`, frames chosen from a 30-frame
      sweep, not guessed
- [x] **Scoring sequence** — `scoring_f024/f028/f036` on render-test slot 11
- [x] Frames measured to genuinely differ (30/30 and 31/31 distinct, zero
      consecutive duplicates on both sweeps)
- [x] **Negative control**: corrupting the last or the middle frame of a
      committed sequence fails the gate; the untouched sequence passes

## Verification

- [x] Build passes — PSP EBOOT builds; host suite rc=0
- [x] Tests pass — `make -C tests/unit run` rc=0, 88 suites
- [x] **Sequence goldens compare green** —
      `make golden-seq GOLDEN_SEQ_SCREENS="ingame:2:8,12,20 scoring:11:24,28,36"`,
      exit 0, both flows `GOLDEN PASS`, all six frames provenance-verified
      (`golden provenance OK [ingame_f008]` … `[scoring_f036]`).
      Two failures were found and fixed on the way to that green, both by
      refusing a sequence that a single-frame-shaped check could not judge:
      the existence check demanded a `_frame_120.raw` a sequence screen does not
      have, and the provenance check demanded a `screens` entry it cannot have.
- [x] **The gate bites** — the harness's *own* comparison block (extracted from
      the script, not reimplemented) run over the committed sequence:
      untouched → exit 0; **last** frame (f020) corrupted → exit 1; **middle**
      frame (f012) corrupted → exit 1; the per-frame verdict keeps the good
      frames `true` while the corrupted one is `false`, so the failure is
      attributed rather than blanket. A sequence that regresses only at its end
      is the exact failure this issue exists to catch, and it is the case a
      single-frame golden cannot express.
- [x] **Visual verification** — frames are the deliverable. `ingame_f040` was
      opened in Preview and reads as a dealt Small-Blind hand (8/8 cards,
      "Selected: 2"); the remaining frames were confirmed numerically (below)
      because the vision backend rate-limited partway through this session.

### Which screens, and why these

**Sequenced: `ingame` (deal) and `scoring` (slot 11).** Neither required
re-recording an existing single-frame golden, which is the #1997 hazard agent <agent>
identified and declined: sequencing on top of a screen whose recorded
`game_build` cannot have produced its bytes would bake a wrong baseline into a
*new* gate. Every frame committed here was captured fresh from this build, so
there is no inherited label to be wrong.

`tests/unit/check_golden_fixtures.py` was read for the authoritative per-screen
verdict rather than trusting prose. On this tree it reports 9 of 11 screens
"presumed stale" — but that is **source drift** (a commit since the anchor
touched the screen's sources), not the mislabelling #1997 describes, and it
reports **no** screen as mislabelled: all 11 sha256s match their records, all 11
previews decode to their `.raw`, and all 11 anchors are valid ancestors. Only
`title` and `credits` show zero drift. The five screens named in #1997's body
(booster, blinds, cashout, run_setup, shop) were left untouched for the separate
reason that they need a `golden-update` re-record with a runtime, which is #1997's
own open work and not this issue's.

`scoring` is a **new** screen name, not a member of `GOLDEN_ALL_SCREENS`, so the
eleven-screen single-frame gate and its `golden.json` are untouched by it.

### Frames chosen by measurement, not by guess

Frame numbers came from sweeping the whole animation window and looking at where
the pixels actually move, rather than picking round numbers:

| sweep | frames | result |
|---|---|---|
| slot 2 (deal) | f004..f120, 30 frames | 30/30 distinct, 0 consecutive duplicates; large steps at f008 (70.3%) and f020 (52.2%) |
| slot 11 (scoring) | f020..f140, 31 frames | 31/31 distinct, 0 consecutive duplicates; large step at f028 (58.7%) |

The steady ~11% between those spikes is ambient UI motion, present in both
sweeps; the chosen frames bracket the two choreographed events rather than
sampling the idle tail.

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

**Recovered, not written in one sitting.** This existed only as uncommitted files
in a pool worktree; it was preserved to `rescue/1479-sequence-goldens` before
anything else touched the tree. Same near-loss as the #1495 commits found earlier
the same day.

**Measured properties, not asserted:**
- byte-deterministic across two runs
- real motion — 0% → 17.6% → 37.2% frame-to-frame, so the frames differ
- 0 differing bytes in `EBOOT.PBP` against HEAD with the variable undefined
- 61 sweep frames across two slots, 0 consecutive duplicates, all distinct

**Deliberately not done.** No existing single-frame golden was re-recorded, and
no screen named as mislabelled in #1997 was sequenced. `cashout` and `shop_buy`
were left alone for the same reason the issue's own #1997 constraint implies: they
would need a provenance re-record first, and doing that here would fold #1997's
open work into this change. **If a flow cannot be captured, say so** — so, named
explicitly: the issue's wider list (cashout, shop buy) is *not* covered here, and
covering it needs the #1997 re-record to land first.

**Sequence frames ARE in `golden.json`, under `sequences`.** They live in their
own map keyed `<screen>_f<NNN>`, one entry per frame, each carrying the sha256 of
the bytes committed beside it — because the `screens` map holds one sha256 per
screen, which is a single-frame shape. The pre-boot check reads `sequences` for
sequence runs, so the #1997 guarantee (a golden whose recorded build could have
produced its bytes) **extends** to sequence frames instead of being waived for
them. First attempt got this wrong in the opposite direction: with no `sequences`
map the provenance check refused `scoring` outright and the flow never compared.

**Sequence goldens are not in the `screens` map.** Its per-screen record holds one
`sha256`/`game_build` pair per screen, which is a single-frame shape. A sequence
has no single pair, and mixing the two would break the existing reader — so
per-frame provenance for the nine committed frames lives in this record instead.
That is a real limitation, not an oversight: the anchor check in
`check_golden_fixtures.py` does not cover sequence frames yet.

**A stray artifact.** `tests/unit/default.profraw` (a coverage byproduct) was
committed in the rescue commit and is removed here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
