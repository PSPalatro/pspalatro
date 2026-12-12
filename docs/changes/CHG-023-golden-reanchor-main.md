---
type: change
status: archived
area: project
tags: [chg, golden,reanchor,main]
created: |
---

# CHG-023-golden-reanchor-main

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |

## Context

`make golden-test` was red on `main` (`6bd0c898`) with a clean tree: the committed menu and
title goldens reproduce on no commit reachable from main. The menu golden's recorded build
`v0.14.2-360-g87b1e043` is not in this repository at all (`git cat-file -t g87b1e043` fails) —
it was a build of the retired `developer` line — so the record described a frame no reachable
commit ships, and an earlier "0 draw commits between that build and main" comparison was
meaningless (a bad revision name was silently swallowed).

Measured drift against main:

| screen | pixels over tolerance | ratio | mean abs channel diff |
|---|---|---|---|
| menu | 17,492 / 130,560 | 13.4% | 10.5 |
| title | 87,889 / 130,560 | 67.3% | 33.4 |

## Approach

Re-anchor only after proving the old goldens are a faithful record, so a real regression is not
papered over. Rebuild `32febd04` — a real commit in main's history — and compare:

- menu golden reproduced **byte-exactly** (`pixels_over_tolerance: 0`, sha256 `3e98fde0…`)
- title golden reproduced **byte-exactly** (`pixels_over_tolerance: 0`, sha256 `4b001906…`)

Both goldens are therefore true records; main changed the renders afterwards. The cause is
deliberate: **PSP-206** "remove card vortex / face card backdrop from splash screen"
(`06c1bf64`, `8bbc56ca`) removed the 12-card vortex (`TEX_8BIT_DECK_LOW`) and the
`TEX_UI_ASSETS` face-card backdrop from `game_draw_splash()` (121 → 81 lines). The title capture
is a splash frame (`RENDER_TEST_SCREEN=4`), which is why two thirds of it moves and its colour
variety collapses (52,018 → 10,903 distinct colours). The menu's 13.4% is confined to the
animated background disc — the lower third of the frame is pixel-identical — matching the
background changes the previous provenance already documented (`5c5143ed`, `ae02f38a`).

Then refresh with `make golden-update` and make the record self-describing: `golden.json`'s
`provenance` now states which build the frames were re-anchored to and why, instead of the
stale narrative tied to a build that no longer exists.

Operational note: the first two `golden-update` runs failed — once from two concurrent PPSSPP
instances (Vulkan device contention) and once in a stale `build/golden-home` (emulator could not
write its ini and died ~7 s after boot). `rm -rf build/golden-home` and one emulator at a time
fixed it; the failed runs never rebuilt, so the "failure" was harness-side, not render-side.

## Tasks

- [x] Confirm no existing issue covers the red gate
- [x] Prove both goldens faithful at `32febd04` (byte-exact controls)
- [x] Trace the drift to a deliberate change (PSP-206 splash) rather than silent corruption
- [x] Re-anchor with `make golden-update`, one emulator at a time
- [x] Record the reasoning in `golden.json`'s `provenance`
- [x] Land goldens + previews + CHG on main (#1353)

## Verification

- [x] `make golden-test` → RC 0, `GOLDEN PASS [menu]` + `GOLDEN PASS [title]`, ratio 0.0, distinctness OK
- [x] Determinism: the refreshed menu sha256 `bd35b485…` equals the frame captured independently earlier in the same worktree
- [x] Probes reproduce the *old* frame byte-exactly at `32febd04` (both screens) — the refresh changes only what main changed
- [x] `golden.json` still valid JSON (`python3 -m json.tool`)
- [x] Previews (`menu_frame_120.png`, `title_frame_120.png`) regenerated in-tree with the `.raw` frames
- [ ] Build passes (`make clean && make`) — n/a: no source file touched, test data only
- [ ] Tests pass (`make test`) — n/a: no unit-test input touched; the emulator gate above is the relevant one
- [x] Visual verification — before/after side-by-side + difference masks reviewed before landing (splash card imagery gone, menu background swirl only)

## Context sync

- [x] No — change is internal, no context update needed
- [x] `bash scripts/check-context.sh` — passed

## Notes

Residual: frame 120 of the title screen is mid-splash, so it is a sparse frame for a
colour-richness check (its distinctness floor still passes). Re-picking the frame index for a
denser splash frame is a separate call — worth pairing with whatever frame index the splash
settles on, so this golden does not need re-anchoring again on the next splash change.

The previous provenance narrative is preserved in git history (the `6e7d78e8` sha/raw mismatch
and the `5c5143ed`/`ae02f38a` background changes) and is summarised above.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
