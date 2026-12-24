---
type: doc
status: done
area: project
tags: [ui, testing]
---

# CHG-2809-overlay-centring

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

`ui_build_profile_overlay()` and `ui_build_language_overlay()` build a
natural-height panel (`ui_create_subpage_panel(280, 0)`). A ZSTACK hands a
`min_h=0` child the full screen height *before* the child's VBOX pass has
measured its content, so `valign = UI_ALIGN_CENTER` had no slack to subtract:
both panels landed flush with the top (profile y 0..218, language y 0..185).

Neither screen could be probed. Both builders, and the collection overlay
builders before them, sat inside `#ifndef HOST_TEST` in `src/ui/ui_builders.c`.
No host suite could build them, so the frame was the only feedback — the loop
that cost hours on the jokers strip (#2809).

## Approach

- Move the `#ifndef HOST_TEST` boundary so the profile and language builders
  (plus the language table, string pool and overlay show/hide helpers they
  need) compile in host suites. The debug/shop helpers that call the graphics
  stack stay guarded.
- Add `ui_layout_center_modal()` in `src/ui/ui_common.c`: lay out once to
  resolve the panel's content height, set `off_y` from the remaining slack,
  lay out again. This uses the existing `off_y` convention rather than
  changing ZSTACK/VBOX semantics, which every screen depends on.
- Make the `ui_strpool_fmt` stub in `tests/unit/test_stubs.c` weak so suites
  that now link the real implementation prefer it, and add
  `test_overlay_centering` to `TEST_TARGETS` (regenerate `targets.mk`).

## Tasks

- [x] Lift the `#ifndef HOST_TEST` boundary past the profile and language builders.
- [x] Add `ui_layout_center_modal()` and call it from both builders.
- [x] Add `tests/unit/test_overlay_centering.c` asserting both panels are
      vertically centred and not flush with the top.
- [x] Mutation-check the suite: remove the `off_y` assignment → fails at
      `top > 1.0f`; restore it → passes.
- [x] Re-record the `profile` and `language` goldens (verified against their
      own anchors, 0 px over tolerance).

## Verification

- [x] Build passes (`make edit-gate` → `make -j8 dev`, 9 suites, 27 s of 60 s).
- [ ] Full `make test`: the changed suites pass; `check-clean-tree-build` and
      `check-golden-fixtures` had failed on clean `origin/main` before this
      branch (reproduced via stash), and `check-golden-fixtures`' remaining
      `menu` label is fixed in the follow-up commit on this branch.
- [x] Visual verification: `make golden-update GOLDEN_UPDATE_ARGS='--screens
      "profile:24 language:26"'` recorded both frames and the second capture
      agreed (0 px over tolerance).
- [ ] `make landing-gate` skipped on request; the diff-scoped compare was
      stopped mid-run at `shop`.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Profile now sits at y 26.5..245.5 and language at 43..229 on the 272 px
  screen, matching the centred geometry in the issue.
- `check-clean-tree-build` fails identically on clean `origin/main`
  (10 suites do not declare `build/generated/tex_geometry.h`); not caused by
  this branch and left untouched.
- The menu golden's `game_build` label was stale (`479eb94c` while the bytes
  were written at `948ab8ba`). Fixed separately on this branch; the pixels
  already matched.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
