---
type: doc
status: done
area: project
tags: [change, ui, challenges, 643, 2454]
---

# CHG-2454-challenges-rows

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`docs/audit/COMPONENTS-643.md` finding **C8** (2026-08-06) recorded that the
Challenges screen's rows were text labels, not standard action buttons:
`challenge_populate_list()` built each row as `ui_label(...)` with `min_h = 8`,
so a row's hit area was ~2.5× below the component library's standard action
button (min **100×20**, `docs/design/component-library.md` §1) and it carried no
button affordance at all — no fill, no focused border, no focus halo.

**Re-verified against current `github/main` before changing anything**, because
the audit warns its citations are as-of its date. The row build still read
`ui_label(g_challenges[i].name, 0, 0)` with `item->min_h = 8` and
`text_size = 0.65f`, so **C8 reproduced**. The audit's companion finding **M22**
("dual builders") did **not** reproduce: #1334 made the screen router the single
owner of the tree (`ui_build_challenges` builds, `ui_challenges_draw` only
draws), so the only leftover duplicate was `ui_update_challenges()` — an
overlay-guarded updater with no caller anywhere in `src/` (the screen is a
`sub_stage` panel, never an overlay, so its `g_overlay_root` guard could never
pass).

A second, related defect sat behind C8: the draw path set each row's
`text_color` from `g_focused_node`, but nothing ever moved `g_focused_node` for
this screen — the d-pad handler moves the legacy
`g_game_state.ui_anim.highlighted_item` — so the highlight was pinned to row 0
while selection walked the list. Once the rows became buttons the halo would
have been the only highlight and stayed wrong, so the fix has to move the focus
too.

## Approach

- **Rows are standard action buttons.** Each row is `ui_button(name,
  COLOR_BUTTON_GREY, COLOR_WHITE, 0.75f, i)` with `min_w` set to the column
  width, `min_h = 20` (the spec minimum), `border = 1` and the spec's `0.75f`
  text — the geometry `docs/design/component-library.md` §1 calls for. The
  focused row gets the standard white border + halo from
  `ui_draw_leaf`/`ui_draw_focus_pass`, so the highlight no longer depends on a
  hand-rolled text colour.
- **Two columns, column-major.** 20 rows at the spec's 20px height is 400px
  against ~226px of modal content (title + back button + panel padding), so one
  column cannot hold them at the spec size. The list is two columns of ten,
  placed with the container's absolute-offset convention (#1332) and laid out
  **column-major**: the d-pad's linear index (0→19) then walks a column
  top-to-bottom and continues at the top of the next, which is what the existing
  input handler already produces. No scroll state, no new input handling.
- **One updater, wired to the router.** `ui_update_challenges()` now reads the
  router-owned root (`ui_screen_root(UI_SCREEN_CHALLENGES)`) and moves the tree's
  focus to the row declaring `focus_order = index + 1` (#1419). It is called from
  `ui_screen.c`'s `reconcile_screen()` in the update phase (#2309), so the draw
  path only reads the tree. This is the single owner the M22 duplicate should
  have been; the old overlay-guarded body is gone.
- The "why two functions" question the issue asks is answered in the file: one
  **builder** (`ui_build_challenges`, idempotent, router-owned) and one **draw**
  entry (`ui_challenges_draw`, draw-only since #1334) — not two builders.

## Tasks

- [x] Re-verify C8/M22 against current `github/main` (C8 reproduces; M22 does not)
- [x] Rows → standard action buttons (min 100×20, spec text/border)
- [x] Two-column, column-major layout so all 20 rows fit at the spec height
- [x] Move the tree's focus to the legacy index in `ui_update_challenges()`
- [x] Wire `ui_update_challenges()` into `reconcile_screen()` (+ router-test stub)
- [x] Update `tests/unit/test_challenges_screen.c` for the new row/updater contracts
- [x] Declare `src/ui/ui_challenges.c` as a golden source for `challenges`
- [x] Strike C8/M22 in the audit with the resolution
- [x] Re-record the `challenges` golden if the frame moved

## Verification

- [x] `make -C tests/unit run` — exit 0
- [x] `tests/unit/test_challenges_screen` — 176 checks, exit 0 (rows complete,
      tags unique, every focus stop usable and on-screen, select/back callbacks,
      rebuild idempotent, updater moves focus to the index)
- [x] `tests/unit/test_ui_screen_router` — exit 0 (the router still reconciles
      only the screens it owns)
- [x] `make pre-merge-check` — exit 0
- [x] Golden: the frame moved (rows became buttons), so `challenges` was
      re-recorded with `make golden-update GOLDEN_UPDATE_ARGS='--screens
      "challenges:23"'` and **verified against its own anchor — 0 px over
      tolerance**; new `sha256` `05169bb4b20dc412…`. The first capture exposed a
      layout bug (row 0 is the only child with `off_x == off_y == 0`, so it took
      the vbox flow branch and was centred); after the fix the frame was
      re-recorded and re-verified, then re-recorded once more on the source
      commit so the record names a build whose tree contains the change.
- [ ] PPSSPP visual review of the two-column layout (not run here; the golden
      frame is the pixel witness)

## What I did not establish

- Whether the **committed** `challenges` golden already matched current `main`
  before this change. The fixture check flagged it *presumed stale* (recorded at
  `8821d8e3`, 416 commits behind `main`, with `ui_challenges.c` changed since),
  so the pixel delta the recorder sees includes drift that predates this branch
  as well as this branch's change. The re-record is therefore the correct
  baseline either way, but the delta is not attributable to #2454 alone.
- Whether two columns is the intended UX. No challenges screen spec fixes a
  column count — `docs/design/specs/challenges.md` only requires that all 20
  challenges display in the menu — so the layout choice is this record's, made to
  keep all 20 visible at the spec's hit-area size.
- The exact wording on the focused row's halo is not specified beyond "1px white
  round rect"; the button component supplies it.

## Context sync

- [x] No — the change is internal to one screen plus the router's reconcile
      switch; no key path, layer, or architecture doc changed.

## Notes

- The row background uses `COLOR_BUTTON_GREY`, the palette's "default button
  background" (`src/colors.h`), because the component library's *standard* action
  button is the uncoloured one — the primary/secondary/danger variants add
  colour, and a challenge row is none of those.
- The two-column layout is column-major on purpose. A row-major grid would make
  the existing linear d-pad index zig-zag between columns; column-major makes the
  linear walk match what the player sees.
- The audit is a point-in-time record and its citations stay as-of 2026-08-06;
  C8 and M22 are struck through with their resolution in the same style C13 used
  for the PEEK chip (#2431), not rewritten.

## See Also

- [[docs/audit/COMPONENTS-643|Component Library Audit — #643]]
- [[docs/design/component-library|Component Library]]
- [[docs/design/specs/challenges|Challenges Specification]]
- [[docs/changes/CHG-2431-ingame-deck-rail|CHG-2431]] — the sibling component fix that
  struck C13 in the same audit
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
