---
type: doc
status: in-progress
area: project
tags: [guard,provenance,release]
---

# CHG-2906-guard-hash-check

Issue: https://github.com/scotthawes/PSP-latro/issues/2906
Audit: found while preparing the public snapshot (#2613)

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

`check-no-game-assets.sh` reported "1920 tracked paths, none game-derived" over a tree
in which `tools/prototype/assets/Jokers_0_0.png` was **byte-identical** to the
gitignored extraction. The path table had no rule for that directory, so the guard
certified art as clean — and every "the tree contains no game assets" claim, including
the public snapshot's, rests on that guard.

`#2609` had decided against a hash lane because a committed corpus can drift from the
tree and under-refuse silently. That objection is sound and is not what this adds: the
lane here reads the **local extraction** at run time, so there is no corpus to drift.

## Approach

Two lanes, covering different things:

- **Path lane** (unchanged): refuses a CLASS by rule, including a re-resample under a
  new name.
- **Live hash lane** (new): hashes every tracked image that is still on disk and
  compares it against the local extraction — `assets/originals/atlases/`,
  `assets/originals/textures/` and the unpacked
  `Balatro V0.11/game_unpacked/resources/textures/1x/`. The third source is why the
  lane is built with quoted paths: that directory name contains a space.

The verdict distinguishes the three states honestly: `checked N tracked image(s)
against M extraction file(s)`, `not checked (no local extraction — expected on a clean
clone)`, and `could-not-check (no SHA-256 tool)`. A finding names both sides — the
tracked copy and the extraction file it matches.

The 19 tracked copies themselves are gone (`git rm --cached`), the directory is
gitignored, and `make prototype-assets` refills it locally from the extraction, so the
wireframes keep working without a third copy of the art living in git. That is #2858's
option 2, done here because the two faults share one cause.

## Tasks

- `scripts/check-no-game-assets.sh`: the lane, its three status strings, a separate
  refusal block, and an amendment to the "why path and not hash" section recording what
  changed and why.
- `tests/unit/check_no_game_assets_selftest.sh`: case 10 (a byte copy at an unruled
  path is refused, our own bytes at the same path are not, the finding names both
  sides) and case 10b (no extraction → the pass says it did not look). Case 6's fixture
  needed distinct bytes, because two fixture files with identical content are identical
  files.
- `.gitignore`: `/tools/prototype/assets/`.
- `Makefile`: `prototype-assets` target — copies from the extraction, names what it
  could not find, and says the directory is local.
- `git rm --cached tools/prototype/assets/*.png` (19 files, 1.0 MiB).

## Verification

- [x] Red before: on the branch's first run the lane refused 17 of the 19 tracked
      copies, naming the extraction file each matched.
- [x] Green after: `game-asset guard: 1905 tracked path(s) classified, none
      game-derived` / `hash lane: checked 97 tracked image(s) against 72 extraction
      file(s)`.
- [x] The wide source works: a probe copy of the unpacked `Enhancers.png` staged at
      `tools/prototype/assets/Enhancers_probe.png` is refused by byte identity against
      `Balatro V0.11/game_unpacked/…/Enhancers.png`; the probe was then removed.
- [x] `tests/unit/check_no_game_assets_selftest.sh` passes all cases.
- [x] Build passes (`make edit-gate` — build ok)
- [ ] Visual verification — N/A; no rendered surface changed

## Context sync

- [x] No — change is internal, no context update needed

## Notes

This closes #2858 as well: the duplicated prototype atlases are no longer tracked, and
the directory cannot come back through `git add` because it is ignored — and cannot come
back through `git add -f` because the lane refuses the bytes.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
