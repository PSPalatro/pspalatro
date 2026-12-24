---
type: doc
status: done
area: project
tags: [tooling, golden, asset]
---

# CHG-2859-title-golden-re-record

Issue: https://github.com/scotthawes/PSP-latro/issues/2859

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

`make landing-gate` could not get a pixel verdict because the `title` golden failed
wholesale: 130,452 px over tolerance, max channel diff 237, mean abs difference
22.8, bbox (0,0,480,272). Provenance matched (`sha256 60350648...`), so the input
set and record agreed while the render did not.

The `title` anchor had been recorded at `b5dab6d7` (build 2282) when the runtime
that captured it did not contain the newly added `splash_square.t8` deployed
asset. `TEX_SPLASH_POLAR` therefore failed to load and
`draw_stage_background()` took its procedural vortex fallback. The committed
golden is that fallback frame. With the current deployed runtime,
`draw_stage_background()` draws the baked splash backdrop from `#2688` instead,
which changes the whole frame.

The inverse reproduction nails the asset provenance: pointing `GOLDEN_RUNTIME`
at the shared deployed dir (missing `splash_square.t8` and the felt `.t8` files)
made `title` match the old golden's background and made `menu` differ across the
whole frame (107,127 px). Pointing it at a runtime deployed from this tree made
`menu`'s background agree and made `title` fail wholesale — exactly the issue's
reported numbers. The renderer is correct; the title reference was stale.

The same fresh runtime now shows `menu` differing only in the bottom label band
(1,216 px on current main after the runtime TTF font change), which is the
separate open issue `#2585`; the title failure is the whole-frame baked-backdrop
mismatch fixed here.

## Approach

- Build a golden runtime from this tree: copy the licensed `Balatro.exe`, then
  run `scripts/deploy-assets.sh` so the runtime contains the current
  `splash_square.t8`, felt `.t8` files and all other deployed assets.
- Re-record only `title` with `scripts/golden-update.sh --screens "title:4"`
  against that runtime. `golden.json` gets the new sha256 and build provenance,
  and the preview PNG is regenerated from the captured frame.
- Keep the renderer unchanged: this is a stale-anchor correction, matching the
  precedent of `CHG-1885-title-golden-re-record`.
- Add a short note to `tests/integration/golden/README.md` that a recording
  runtime must have assets deployed from the current tree; a missing runtime
  texture silently takes a fallback and bakes the wrong reference frame.

## Tasks

- Re-recorded `tests/integration/golden/title_frame_120.raw` and `.png`.
- Updated `tests/integration/golden/golden.json` title `sha256` and `game_build`.
- Added runtime-asset freshness note to `tests/integration/golden/README.md`.
- Added plan `docs/plans/2859-title-golden-re-record.md` and linked it from
  `docs/README.md`.

## Verification

- [x] `make golden-update GOLDEN_RUNTIME=$PWD/build/golden-runtime GOLDEN_UPDATE_ARGS='--screens "title:4"'` — 1 recorded, 0 rejected
- [x] `make golden-test GOLDEN_SCREENS=title:4 GOLDEN_RUNTIME=$PWD/build/golden-runtime` — within tolerance
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`
- [x] `make -C tests/unit check-golden-gate-selftest`

## Context sync

- [x] Yes — updated `tests/integration/golden/README.md` with the runtime-asset
  recording requirement.

## Notes

The re-record verification reported 246 px over tolerance in the bottom version
label only (`v4543` vs `v4543-dirty`): `golden-update` writes the anchor files
and the verification rebuild then sees a dirty tree, so the display tag gains
`-dirty`. That is the documented version-label effect, well inside the 652 px
budget, and it is not a frame difference.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
