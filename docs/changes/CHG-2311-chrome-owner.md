---
type: doc
status: done
area: project
tags: [render, ui, sidebar, ownership]
---

# CHG-2311-chrome-owner

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

#2311 ("Consolidate overlapping render paths and texture ownership") names three
symptoms — IMAGE nodes vs hint vs direct draws, two shop root trees, an unreliable
`n->texture` — and an acceptance that no pixel be drawn by two owners.

A read-only assessment (posted on #2311) found the three *named* symptoms resolved
or stale, but two live instances of the general class in the chrome band:

1. **D1 — the shop sign was drawn twice per frame.** `draw_sidebar_overlays()`
   called `draw_sidebar_sign()`, and `draw_screen_chrome()` called it again. The
   sign's animation clock is a per-call static, so the marquee was blitted twice
   *and* advanced at 2x the authored rate.
2. **D2 — the vignette is drawn by two owners.** Procedural rings in the animated
   background plus the full-screen `TEX_BG_VIGNETTE` overlay.

This change lands the mechanical slice: fix D1, add a guard that makes the
one-owner invariant testable, and codify render ownership so the rule is written
down. D2 is a visual decision and is left to the maintainer.

## Approach

**D1 — one sign owner.** `draw_screen_chrome()` (`src/draw_gameplay.c`) is the
chrome path and the sole owner; the second call in `draw_sidebar_overlays()`
(`src/ui/sidebar.c`) is deleted. With one call per frame the per-call animation
static ticks once per frame, restoring the authored marquee speed. `draw_sidebar_sign`
still runs on the fallback sidebar path because chrome always calls it.

**One-owner guard.** `draw_sidebar_sign()` stamps the frame it drew in;
`sidebar_sign_draws_this_frame()` exposes the count for the current
`g_global_frame_ticks`, and a second draw in one frame logs a warning once. The
host test `test_sidebar_sign_has_one_owner_per_frame` holds the invariant and was
verified to bite (SIGABRT) when the duplicate call is restored.

**Slice 3 — codify ownership.** `docs/render-ownership.md` records the band order
and the texture load/reload owner tables, plus the one-owner-per-band /
one-owner-per-texture rules. `docs/skill_gaps.md` rows 42-45 now point at it and
are marked resolved, and the two stale comments the assessment named
(`src/screen/ingame.c` S3, `src/draw_stage_bg.c` S4) are corrected.

**D2 — deliberately not changed.** Both vignette passes are live; choosing which
to keep changes the look on animated and non-animated screens differently, which is
a maintainer's visual call, not a mechanical one. The question is recorded in
`docs/render-ownership.md` under Open decisions.

**Not in this slice.** The owner-tag instrumentation behind acceptance #4 (a
rect/owner check at the `graphics_draw_*` layer) is a design of its own; the dead
`g_shop_screen_root` placeholder (assessment Slice 4) is housekeeping left out to
keep the diff minimal.

## Tasks

- [x] Remove the duplicate `draw_sidebar_sign()` call from `draw_sidebar_overlays()`
- [x] Add the one-owner frame guard and `sidebar_sign_draws_this_frame()` to `src/ui/sidebar.c` / `sidebar.h`
- [x] Add `test_sidebar_sign_has_one_owner_per_frame` (verified to fail when the duplicate is restored)
- [x] Add `docs/render-ownership.md` and index it in `docs/README.md`
- [x] Repoint `docs/skill_gaps.md` rows 42-45; correct the S3/S4 comments
- [ ] Re-anchor the shop golden on a runtime (`make golden-update GOLDEN_UPDATE_ARGS='--screens shop:3'`) — blocked here, no runtime

## Verification

- [x] Build passes (host suite compiles)
- [x] `make -C tests/unit run` — green (host unit suite)
- [x] `make check-docs` — green
- [x] `git clang-format` — clean
- [x] `bash scripts/check-chg-record.sh` — green
- [ ] Visual verification — **deferred, runtime required.** D1 changes the shop
      frame, so `tests/integration/golden/shop_frame_120.{raw,png}` and its
      `golden.json` entry must be re-captured/re-anchored on a runtime. The golden
      hash was **not** hand-edited; the shop golden will read stale until a runtime
      re-records it.

## Context sync

- [x] Yes — updated:
  - [x] `docs/README.md` (new `render-ownership.md` indexed under Architecture and the game loop)
  - [x] `docs/skill_gaps.md` (render-path rows repointed at the new doc and marked resolved)
  - [x] `docs/ARCHITECTURE.md` — not changed: no layer structure moved

## Notes

**Golden caveat (must be honoured).** The shop golden is captured from a
deterministic frame counter and the sign's frame depends on how many ticks elapsed;
the fix moves the marquee from 2 ticks/frame to 1, so the shop frame at 120 changes.
Re-record with `make golden-update GOLDEN_UPDATE_ARGS='--screens shop:3'` on a
runtime, then re-run the sweep. Until then the shop golden is stale by design — it
was not faked to match.

**Guard placement.** The frame stamp sits after the sign's early-return guards, so
only a real blit counts; a call with no host or no texture does not mask a
duplicate.

## See Also

- [[docs/render-ownership|Render Ownership]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
