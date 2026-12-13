---
type: doc
status: done
area: project
tags: [assets, guard, prototype]
---

# CHG-2609-game-asset-guard

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

**Prototype, not the exclusion.** The tree carries 42 tracked image paths — 5.35 MiB — whose bytes are
Balatro's: 16 atlas tiles, 19 resampled textures, four press-kit EBOOT images, and three gameplay
screenshots (`research/exclusions.md` §1.1, measured on `origin/main`). A further 68 framebuffer dumps
(18.41 MiB) sit in a group this guard does **not** judge: the decision on #2609 deferred them to
#2617, and a check must not arrive at that answer first. Nothing here deletes an asset, rewrites
history or untracks a file.

What was missing was a *guard that can refuse*, and the analysis measured why the obvious one cannot:
`.gitignore` is inert for a path already in the index (`assets/PIC1.PNG` is named at
`.gitignore:161` and tracked, and `git check-ignore` reports nothing), and `git add -f` beats it and
nothing else. Worse, the repo's failure mode is an **inert guard** — a rule that looks like a guard
and refuses nothing.

Two more measured facts shaped this change:

- `verdict_gate_outcome` maps `findings → warn`, so a `gate_step` copied from `check-chg-record`'s
  shape would print a warning on a leaked atlas and let the gate exit 0 (§3.4).
- `assets/originals/editions.png` and the five other top-level `originals` files are **ours**
  (`tools/generate_ui_assets.py`). A rule one level broader than the two directory globs would
  refuse the ui-asset pipeline — the single most likely way this list goes wrong (§5).

## Approach

A **path deny list**, in the existing gate shape, refusing a *class* rather than a filename snapshot:

| Rule | Class | Why a directory (or exact name) |
|---|---|---|
| `/assets/originals/atlases/` | DERIVED | 16/16 derived; `split_atlases.py` output |
| `/assets/originals/textures/` | DERIVED | 19/19 derived; includes 9 resamples a hash corpus cannot know in advance |
| `/assets/{PIC1,ICON0}[_converted].png` | DERIVED | press kit; compared case-insensitively (the copies a lowercase filesystem produces) |
| `/docs/images/*.png` | DERIVED | gameplay screenshots |
| `/tests/integration/save_states/states/` | DERIVED | PPSSPP save states — added at the move, from #2633 |

**Deferred, not removed:** the fifth group (`/tests/integration/golden/*.png|*.raw`, 68 frames,
18.41 MiB) is a commented-out arm in `classify()` naming #2617, and a commented-out pair in
`.gitignore` with the same note. #2609's resolution put it there: whether a public tree carries
captured frames of the port rendering the art is #2617's decision, and the guard refusing them today
would take that decision early. The deferral is **asserted** — selftest case 5b stages a golden
`.png` and `.raw` and requires exit 0 and no refusal line — so re-enabling the arm fails a test until
someone updates the assertion deliberately.

Deliberately **not** refused: `assets/originals/*.png` (ours), all of `assets/generated/` (the SVG
pipeline), `tests/integration/golden/**` while #2617 is open, the font atlases (§6.5, licence review
open), and `assets/originals/guidb/*.json` (§6.2, decision open — the list carries what the decision
names and no more).

No hash lane. #2609 decided path-only, accepting the analysis's own strongest counter-argument: a
committed corpus is a second source of truth that can drift, and drift under-refuses quietly.

Four pieces, and the wiring is the part with a hazard in it:

1. `scripts/check-no-game-assets.sh` — `0` ok / `1` findings / `2` could-not-audit. It fails closed
   on three states: not a repository, an unreadable index, and a **broken rule table** (a canary
   asserts both directions at startup — a derived path must classify, and `editions.png` must not —
   so a table that stopped matching is rc 2, never a pass). `--staged` judges `git diff --cached`
   with `--diff-filter=ACMR`: R is included because `git mv scratch/art.png
   assets/originals/atlases/x.png` is a rename, and the fast lane's existing `ACM` filter would miss
   it.
2. `.gitignore` — the same four groups, and the two dead unanchored lines (`ICON0.PNG`, `PIC1.PNG`)
   anchored at `/assets/`. They were refusing nothing: they cannot apply to the copies already in the
   index. The comment says so rather than leaving the next reader to rediscover it. The goldens pair
   is commented out with the #2617 note, so the ignore list and the check agree — neither decides a
   question that ticket owns.
3. `scripts/pre-commit-checks.sh` — a **hard, unconditional** step (not path-gated on `ASSET_STAGED`,
   which matches `^assets/` and would miss `docs/images/` — and would have missed the goldens too,
   which is part of why #2609's resolution kept it unconditional). Hard for the #2624 reason:
   the producer of the adjacent "ours" files is `tools/generate_ui_assets.py`, and the fix for a
   producer that trips a guard is to make the producer's output provably pass, not to soften the
   rule — so the false-positive direction is asserted at startup and in the selftest.
4. `scripts/pre-merge-check.sh` step 0i — `findings` is a **FAIL**, copying the golden step's
   explicit `case` rather than `gate_step`, because the shared mapping turns findings into a warning.

## Tasks

- [x] `scripts/check-no-game-assets.sh`: path deny list, three exit codes, fail-closed canary
- [x] `scripts/lib/verdict.sh` rows for 0/1/2
- [x] `.gitignore`: the four groups, anchored; the two dead lines repaired
- [x] goldens group deferred to #2617: commented-out arm in the check, commented-out pair in `.gitignore`
- [x] `make check-no-game-assets`
- [x] pre-commit fast lane: hard and unconditional, `--staged`
- [x] merge gate step 0i: findings blocks
- [x] selftest: refuses a derived path (also after `-f` and `mv`), passes `editions.png`, defers the goldens
- [x] run against the real tree: 42 paths, 5.35 MiB, exit 1

## Verification

- [x] `bash scripts/check-no-game-assets.sh` → exit 1, `42 of 1690 tracked path(s) refused, 5.35 MiB`
- [x] the four groups unchanged: atlases 16, textures 19, press kit 4, screenshots 3
- [x] `bash tests/unit/check_no_game_assets_selftest.sh` → exit 0, 30 assertions
- [x] Teeth: widening the rule to `assets/originals/*` makes the selftest fail (rc 2 via the canary)
- [x] `make check-no-game-assets` → exit 1 on this tree, as it must until the exclusion lands
- [x] `bash scripts/pre-commit-checks.sh` → the new step passes on a commit that stages none of the 42
- [ ] Build passes (`make clean && make`) — not run: no source touched
- [ ] Tests pass (`make test`) — not run: no source touched

## Context sync

- [x] No — change is internal, no context update needed

## Notes

What this guard does **not** do, stated so it is not read as more: game art at an unanticipated path,
in a new directory, whose bytes match nothing, is not caught; `--no-verify`, `PSP_LATRO_SKIP_FAST=1`
and `PSP_LATRO_FORCE_COMMIT=1` are unobservable from inside a hook; and history is not read — the
exclusion is a separate, prior step. Path matching is not a human review, and the prototype's job was
to show what the refusal looks like, not to settle the policy.

#2609's resolution settled the two questions the first version left open: **path-only, no hash lane**,
and **wired at the move** rather than merged now. It also deferred the goldens to #2617, which this
revision implements by removing the group from the default table rather than leaving it refusing by
accident. One consequence worth naming: the count is 42 / 5.35 MiB, not 110 / 23.76 MiB, and the
difference is a decision, not a regression.

## Landing note (2026-12-02, #2606)

This record was written for the prototype, when the guard could not land without a planned
red. It lands with the exclusion on `move/public-tree` (#2606), on the same commit that
untracks the 43 paths it refuses — so the first tree the guard ever judges is clean. Two
changes since the prototype text above:

- **A fifth live rule**, `/tests/integration/save_states/states/`: #2633 classified the
  `.ppst` as derived (40.5 MB of inflated guest RAM, atlas carrays and game audio resident),
  and the directory is wholly captures. Selftest case 5c pins it in both directions.
- **`make check-no-game-assets` now exits 0 on `main`** — the prototype's verification line
  ("exit 1, 42 paths, as it must until the exclusion lands") describes the pre-exclusion tree
  it was measured on.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
