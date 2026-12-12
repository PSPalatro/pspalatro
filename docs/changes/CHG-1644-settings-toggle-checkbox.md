---
type: change
status: archived
area: project
tags: [chg, settings,toggle,checkbox]
created: |
---

# CHG-1644-settings-toggle-checkbox

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1644 is one of the "elements don't match the component-library spec" reports from #1635, measured
in `docs/audit/WIDGETS-1635.md` as C4: the settings toggle is a full-size coloured button, not the
component library's checkbox. Two `#44aa44` boxes at x 330-379, y 127-161 of
`tests/integration/golden/settings_frame_120.raw`; `make_toggle()` in `src/ui/ui_settings.c` builds a
`UI_BUTTON` tinted `COLOR_TOGGLE_BG` labelled "Yes"/"No", and eight rows use it.

The issue deliberately did not pick a side: build the toggle from the library's checkbox pattern, or
amend component-library §5 if the coloured button is the intended port shape. So the first thing this
branch had to settle was *which document is wrong*.

The library is the spec, and three independent records agree with it: `docs/design/component-library.md`
§5 (`label [ ]`, box 12×12, white check when checked), `docs/design/specs/settings-modal.md` §4
(checkbox on `COLOR_ACCENT_BLUE`, off `COLOR_DARK_GREY_2`, and the row table's "Label + checkbox"), and
the *shipped* seeded-run checkbox — `draw_seeded_checkbox()` in `src/ui/ui_run_setup.c` is a `UI_OBJECT`
fill in exactly that colour pair, and `docs/design/specs/run-config.md` §4 records it. The port already
has this component; the settings screen was the one screen that did not use it. That makes the coloured
button the deviation, not a deliberate departure the library should absorb.

## Approach

Build the toggle from §5's pattern, and amend §5 where it was underspecified rather than silent about a
departure.

- `make_checkbox()` replaces `make_toggle()`: a `UI_OBJECT` with `min_w = min_h = CHECKBOX_BOX` (12), a
  `UI_REF_BOOL` ref, `ui_toggle_default_handler`, and `focusable`. The label stays the row's
  (`add_setting_row()` already emits `label | control`), which is what makes the component read
  `label [ ]` — the control contributes no text, so `ui_resolve_text()`'s "Yes"/"No" for a bool ref is
  no longer drawn anywhere.
- `draw_checkbox()` fills the box with settings-modal §4's pair and, when checked, draws §5's white
  check mark *inside* it. The mark is two white bars of unequal length meeting at an elbow — short arm
  down-right, long arm up-right — drawn with `graphics_draw_rotated_solid_quad`, the idiom
  `card_render.c` uses for the debuff X. An X is two *equal* bars, so the shape is asserted, not
  assumed.
- `box->valign = UI_ALIGN_CENTER`: the row is 18px and the box is 12px, so the square sits centred
  rather than stretched or flush with the row's top.
- The input path is untouched: `CROSS` reaches `on_activate`, and D-pad LEFT/RIGHT in
  `src/input/input_menu.c` flips a `UI_REF_BOOL` ref directly — neither reads the node's type. The
  audio row's live-apply handler (`on_audio_toggle`) is still assigned over the default.
- §5 is amended to name the on/off colours, the two draw functions and the mark's shape, so the
  component is fully specified in one place; the colour pair is not duplicated from settings-modal §4
  by accident but cited from it.
- `COLOR_TOGGLE_BG` (`src/colors.h`) and `ui_toggle()` (`src/ui/ui.c`) are left in place with no
  remaining caller: both are public surfaces, neither can render now, and removing them is a separate
  call. The audit's C4 note says so rather than leaving a reader to wonder.

## Tasks

- [x] Establish which document is wrong (§5 + settings-modal §4 + the shipped seeded-run checkbox vs. one screen's builder)
- [x] Replace `make_toggle()` with `make_checkbox()` and move all eight call sites
- [x] Draw the §5 checkbox: 12×12 box, §4's on/off pair, white check mark inside the box
- [x] Assert the component by capture (size, type, colours, mark shape and placement, off state, focus, activation)
- [x] Prove each assertion bites — eight mutants, each caught by a named assertion
- [x] Amend `docs/design/component-library.md` §5 and append the dated resolution to `docs/audit/WIDGETS-1635.md` C4
- [x] Re-record the `settings` golden (the frame this change moves)

## Verification

- [x] Build passes (`make check-dev-build` — CI's per-file profile build, which catches a unity-build-only dependency)
- [x] Tests pass (`make test`, all suites + gates)
- [x] Unit witness: `tests/unit/test_settings_components.c` — `test_checkbox_is_the_library_component`, `test_toggle_rows_use_checkboxes`
- [x] Teeth: eight mutants of the new code, each caught (off-colour collapse, missing long arm, 50px box, X instead of check, mark outside the box, mark drawn when off, activation unwired, box not focusable)
- [x] Visual verification: `make golden-test GOLDEN_SCREENS=settings:6` against the re-recorded anchor (PPSSPP, frame 120)

## Context sync

- [x] No — change is internal, no context update needed. `docs/design/component-library.md` (the spec
      this change conforms the port to) and `docs/audit/WIDGETS-1635.md` (the record it resolves) are
      both updated in this branch; no file ownership, path or architecture claim moves.

## Notes

- The old component's `COLOR_TOGGLE_BG` was the green in the audit's measurement; #1653 had already
  repointed the *call sites* at `COLOR_ACCENT_BLUE`, which left the constant unused rather than wrong.
  This change removes the button instead of recolouring it, so the audit's "green" reading is
  historical.
- The check mark is drawn with rotated quads rather than a baked glyph or a `TEX_GEN_*` sprite: the
  atlas has no check mark, and adding a baked asset to draw two 6px bars would be a new texture in
  VRAM for a shape that is two `graphics_draw_rotated_solid_quad` calls. The PSP draws axis-aligned
  rects, so a rotated quad is the only way to get the diagonal.
- `graphics_draw_rotated_solid_quad` snapshots and restores the bound texture around its own
  `sceGumDrawArray`, so a rotated arm inside a `UI_OBJECT` draw func does not disturb the quad batch
  the surrounding tree is building.
- A `UI_OBJECT` that draws text (`draw_shake_slider`) is unaffected: the checkbox has no text, and
  `ui_text_fit_report()` (#1636) skips nodes with no resolvable string.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
