---
type: change
status: archived
area: ui
tags: [chg, run,setup,full,screen]
created: |
---

# CHG-1434-run-setup-full-screen

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`GAME_SUBSTAGE_MENU_RUN_SETUP` is drawn from `game_draw_menu()` (`src/screen/menu.c`) *after*
`ui_draw(g_menu_root)`, i.e. on top of the menu's chrome — logo, button pill, footer. That is correct for
the modal substages (options, collection, profile, language), whose own backdrop dims the menu behind them.
Run setup is not one of those: its panel is 318 px wide on a 480 px screen, so the menu's `PLAY`
(x 18–124) and `COLLECTION` (x 354–460) stayed visible at the bottom edge while the middle two buttons sat
behind the panel — a frame that reads as a sizing mistake rather than a modal. The golden added for this
screen in #1430 captured that frame as-is and filed this issue; the golden is what makes the fix verifiable.

Two defects sit behind it, both fixed here:

1. **The menu chrome was drawn under the screen.** Nothing in `game_draw_menu()` keyed the chrome draw on
   the substage — only the splash is excluded, through its own early return.
2. **The screen's backdrop painted nothing.** `rs_backdrop` (the first `ScreenDef` entry) was declared
   `UI_LABEL` with a full-screen rect, `OVERLAY_BACKDROP_COLOR` and `no_fill = false`.
   `ui_draw_leaf()`'s label branch (`src/ui/ui.c:579`) renders text alone — a label never fills its rect —
   so the node painted nothing, *while* `ui_tree_has_backdrop()` counted it as the tree's backdrop and
   made `ui_create_subpage_draw()` skip the shared full-screen dim. Measured on the committed frames:
   every pixel outside the panel is byte-identical between `menu_frame_120.png` and
   `run_setup_frame_120.png`, so the menu really was drawn completely undimmed — not showing through a veil.

A third defect surfaced once the chrome was suppressed: `ui_run_setup_draw()` went through
`ui_create_subpage_draw()`, the modal-over-menu helper, which paints the **menu's** focus border
(`ui_draw_focus_border()` is `ui_draw_focus_pass(g_menu_root)`) for whatever root it is handed. With the
chrome hidden, that would have left the menu's `PLAY` focus box floating alone over the panel.

## Approach

- `src/screen/menu.c` — `menu_substage_replaces_menu()` (declared in `src/externs.h`) names the substages
  that *replace* the menu (`RUN_SETUP`, `RUN_SETUP_START`); the chrome draw and the overlay draw are keyed
  on it. Derived from the substage every frame, so nothing is latched and there is no stale tree to reset
  when the screen closes.
- `src/ui/ui_run_setup.c` — the backdrop is declared `UI_HBOX`, the container type `ui_overlay_builder()`
  already uses for the same job, so its declared dim actually paints.
- `src/ui/ui_run_setup.c` — `ui_run_setup_draw()` draws its own tree (`ui_draw` + `ui_draw_focus_pass`)
  because this is a full-screen screen, not a modal over the menu. That also drops the helper's
  screen-name special case (`ss != SETTINGS && ss != RUN_SETUP` skips its panel chrome).
- Deliberately **not** touched: the same shape in the other substages (settings, collection, high scores,
  stats, credits, challenges). Run setup is the one whose panel cannot cover the chrome, and the only one
  with a golden to hold the result; each of those should be checked against this rule when it gets one.
- Also deliberately not touched: `rs_deck_area` (`src/ui/ui_run_setup.c`), the deck carousel's declared
  "visible background" (`no_fill = false`, `COLOR_PANEL_BG`) — the same `UI_LABEL`-cannot-fill mistake, but
  it is a *different* visual defect that #1434 does not describe and no golden pins. Recorded here so the
  next reader finds it; not silently repainted by this change.

## Tasks

- [x] `menu_substage_replaces_menu()` + keyed chrome draw in `src/screen/menu.c`
- [x] Backdrop declared fill-capable (`UI_HBOX`) in `src/ui/ui_run_setup.c`
- [x] `ui_run_setup_draw()` draws its own tree + focus pass
- [x] Unit test: the backdrop is a node type the renderer fills, full-screen, visible, alpha > 0
- [x] Unit test: the substage truth table (`menu_substage_replaces_menu`)
- [x] Re-capture the `run_setup` golden and re-run the whole set

## Verification

- [x] Build passes (`make clean && make`) — the pre-merge gate builds the EBOOT from this tree, and the
      captures below build it seven more times (`RENDER_TEST=1 FRAMEBUFFER_DUMP=1`)
- [x] Tests pass (`make test`) — `MAKETEST_RC=0`, `Total: 76 PASS, 0 FAIL`, all suites passed
- [x] Teeth: the new backdrop assertion fails on the pre-fix source — `Assertion failed:
      (type_paints_container_fill(d->type))`, abort rc 134 — and passes after the fix
- [x] Golden re-captured: `make golden-update GOLDEN_SCREENS=run_setup:5` → sha256 `5d59a216…` →
      `9cbae28a…`, `game_build` `v0.14.2-737-g172df045`; inspected as an image: tabs
      (New Run / Continue / Challenges), deck card, `White Chip` stake, PLAY + Back, on the dimmed
      background — no menu chrome anywhere and nothing clipped at the edges
- [x] Whole set: `make golden-test` → `GOLDEN_TEST_RC=0`, all six provenance checks OK, `6 screens, 6
      distinct frames`. `menu`/`title`/`blinds`/`ingame`/`shop` are byte-identical to their committed
      goldens, so the change is confined to `run_setup`
- [x] Measured on the frames (480×272 RGBA, the same deterministic frame 120):
  - every pixel outside the panel is byte-identical between `menu_frame_120.raw` and the **old** `run_setup`
    frame — the menu was drawn completely undimmed, not behind a veil
  - after the fix the background is dimmed by exactly the declared backdrop alpha: old→new ratio 0.46–0.49
    at four far-background points, i.e. ×(1 − 0x88/255) = 0.467
  - the menu's `PLAY` (22,88,155) and `COLLECTION` (245,245,245) pixels are gone, replaced by dimmed
    background (86,33,30) and (45,29,30)
  - the panel interior is untouched (43,59,65 at 240,150 in both frames)
  - 11 of 24,960 px in the bottom strip (y 210–262) are still within 8/255 of the menu frame (0.04%,
    incidental) — against a button row that was drawn from it before

## Context sync

- [x] No — change is internal, no context update needed
- (`docs/project/CONTEXT.md` lists `src/main.c` as protected; it is untouched. No build/test/deploy command
  changed, so `docs/project/WORKFLOWS.md` is unchanged. `tests/integration/golden/README.md` describes the
  gate's mechanism, not this frame, so it needs no edit.)

## Notes

- The capture rewrote `tests/integration/golden/golden.json` in its own `indent=2` serialisation (the
  formatter produces indent-4 with wrapped long values, which is what the file is committed in). One
  `clang-format -i` afterwards reduces the 78-line diff to the two changed `run_setup` values — the
  same trap CHG-1430 recorded and #1440 tracks.
- `--require-runtime` needs an archive in the runtime dir: the per-lane deploy dir
  (`PSPalatro-PSP-latro-1-1434-run-setup-panel`) gets the flat assets but not `Balatro.exe`, so the
  licensed archive was copied in from `ms0:/PSP/`. A missing archive is a hard exit 2, which is the
  behaviour we want.
- The golden is what made this fix testable: without it, "the panel is drawn over the menu" would have had
  to be eyeballed in PPSSPP. The frame also stays a faithful record — it was captured as-is in #1430 and
  re-captured here only because the rendering changed.
- Not changed on purpose, and worth a follow-up if someone wants the pixels: `rs_deck_area` (same
  `UI_LABEL`-cannot-fill mistake, its declared `COLOR_PANEL_BG` background has never painted) and the
  other menu substages that draw over the chrome (settings is the closest: its 440×250 panel leaves
  ~2 px slivers of the button row at the frame edges). Neither is covered by #1434's acceptance or by a
  golden; each needs its own frame to be verifiable.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
