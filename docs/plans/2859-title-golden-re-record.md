---
type: doc
status: done
area: project
tags: [tooling, golden, asset]
---

# Plan: #2859 — re-record the stale title golden

**Current** — implemented for #2859; once landed it is the record of the decision.
**Issue:** [#2859](https://github.com/scotthawes/PSP-latro/issues/2859)

## Problem

The `title` golden fails wholesale on current main (130,452 px over tolerance,
bbox 0,0,480,272, mean abs diff 22.8) even though its provenance sha256 matches.

Root cause: the anchor was recorded at `b5dab6d7` against a runtime missing the
newly deployed `splash_square.t8`, so `TEX_SPLASH_POLAR` loaded as `-1` and
`draw_stage_background()` recorded the procedural fallback. With current
deployed assets the game draws the baked splash backdrop from `#2688`; the
fallback anchor is stale, not a rendering regression.

## Fix

1. Create a golden runtime from this tree (`Balatro.exe` +
   `scripts/deploy-assets.sh` into `build/golden-runtime`), which includes
   `splash_square.t8` and all felt `.t8` assets.
2. Re-record `title:4` with `make golden-update GOLDEN_UPDATE_ARGS='--screens
   "title:4"' GOLDEN_RUNTIME=...`, verified by a second capture.
3. Document in `tests/integration/golden/README.md` that the recording runtime
   must be deployed from the current tree so missing runtime textures cannot
   silently bake a fallback frame.

## Verification

- `make golden-update ... --screens "title:4"` — 1 recorded, 0 rejected
- `make golden-test GOLDEN_SCREENS=title:4 GOLDEN_RUNTIME=...` — within tolerance
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`,
  `check-golden-gate-selftest`

## Record

- Change record: `docs/changes/CHG-2859-title-golden-re-record.md`.
