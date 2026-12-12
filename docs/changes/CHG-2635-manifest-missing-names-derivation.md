---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2635-manifest-missing-names-derivation

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

`scripts/check-asset-pipeline.py` reported an absent manifest `src` as a bare
`manifest source <path> does not exist`. On the exported public tree that is 19 of 37 entries —
all game-derived art that #2616's `make assets-from-game` writes — and 19 near-identical lines
said nothing about the step that fixes them. `make check-textures` already names the target; the
check that fires *first* was the one without the remedy.

## Approach

- The finding stays a finding: a missing derived file still exits 1. Only the message changed.
- The set of game-derived paths is read from `assets/originals/expected.sha256` — the pin #2616
  already treats as the statement of what the derivation writes — not from an `assets/originals/`
  prefix, which also holds art `make generate-assets` produces (`editions.png`, the shop
  backgrounds).
- A single derived miss is named in full and points at `make assets-from-game`; with no archive in
  place it appends the same `make assets-from-game LOVE_ARCHIVE=/path/to/game.love` line
  `scripts/check-derived-assets.sh` and `tools/derive_assets.py` print, so there is not a second
  wording. The archive is `$LOVE_ARCHIVE`, else `Balatro V0.11/game.love` (mirrors
  `tools/derive_assets.py` and the Makefile).
- A wholesale absence collapses to one finding with the count (`19 of 37 entries are missing and
  are all game-derived`) instead of 19 lines. A missing source that is *not* derived keeps the
  plain message: `make assets-from-game` cannot produce it, so naming it would misdirect.

## Tasks

- Rewrite the missing-`src` finding to name the derivation step and, with no archive, `LOVE_ARCHIVE=`.
- Keep the finding non-zero, and collapse multi-file absences with their count.
- Add `tests/unit/check_asset_pipeline_manifest_hint.py` (+ `tests/unit/checks/asset-pipeline.mk`):
  move one derived file aside in a fixture root, assert the remedy and exit 1, restore and hash-check.
- Verify against a throwaway worktree with a real derived file moved aside.

## Verification

- [x] One derived file moved aside (real worktree): old message `manifest source
      assets/originals/textures/ShopSignAnimation.png does not exist`, exit 1; new message names
      `make assets-from-game` and `LOVE_ARCHIVE=/path/to/game.love`, exit 1
- [x] 18 more derived files moved aside (export shape): one collapsed finding, `19 of 37 entries
      are missing`, exit 1
- [x] Files restored and all 20 `expected.sha256` hashes verified; `make check-asset-pipeline` back to exit 0
- [x] `make -C tests/unit check-asset-pipeline-hint` passes
- [ ] Landing gate not run: no `src/` change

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
