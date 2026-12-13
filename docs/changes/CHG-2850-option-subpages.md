---
type: doc
status: in-progress
area: project
tags: [options,settings,stats,type,containers]
---

# CHG-2850-option-subpages

Issue: https://github.com/scotthawes/PSP-latro/issues/2850
Prototype (primary source): `tools/prototype/options-text-d1.html`

## The rule

**Nothing is drawn straight onto the panel.** Every text run sits on a container — a
title band, a row box, a red value chip, a note strip, a chart card. Type is 11 px
(6×11 at 1.0) for everything read and 22 px for a page title; the 0.65–0.85 sizes the
specs still cite are gone.

## Landed in this change

- **Settings rows are containers.** `add_setting_row` builds a 23 px `ui_hbox` with
  tile fill, a rail hairline and 3 px corners; the label is 11 px and centred in its
  half of the row. Twenty-four px was one pixel over the content box, so 23 is the
  tallest that fits seven rows plus the tab strip and Back.
- **One control shape for every setting.** `draw_value_cluster` draws a dark 16 px
  arrow tile, a red value chip and the mirrored arrow. The carousel, speed carousel,
  button-position carousel, screenshake slider, checkbox and int stepper all call it,
  so a toggle (`On`/`Off`) and a slider (`0`–`100`) are the same object with a
  different range. The dots, the 7-segment bar and the 12 px tick box are gone.
- **Back is gold.** `ui_create_subpage_back_button` and the settings Back use
  `COLOR_GAME_GOLD` with `COLOR_TEXT_ON_GOLD`, so "leave" is one colour across the
  subpage set and red means an action on the page.
- **Tabs are buttons.** The settings tab strip is the red container for the active tab
  and the tile grey for the rest; the text colour no longer carries the state.

Tests: `test_settings_components` updated to the new geometry and to the cluster
(three draws: two tiles and one chip, the chip between the arrows).

## Titles are gone from the menu subpages (2026-12-11)

Options, Profile, Language and Credits lost their title bands. Each page's content
names it: four buttons say "Options", three slots say "Profile", one language says
"Language", and `PSPalatro` at heading size opens the credits. Options also narrowed
to 260 x 150 — the panel is the width of its longest label, not of the set.

`settings_tab_text_color` now returns white for both states: the tab's fill (red vs
tile grey) carries which one is current, so the inactive tab is never dimmed into
illegibility. `test_settings_components` and `test_subpage_chrome` were updated for
the white tab text, the red/tile fills and the gold Back.

## The stats tabs (2026-12-11)

`stats.c` now shows the prototype's four tabs — **Records**, **Completion**, **Cards**,
**Hands** — in the settings strip's containers. L/R cycle them; the tab strip is the
same red/tile button row with `L`/`R` chips and a red underline, at 11 px so four
labels fit the 398 px content box.

- **Records** is a 3 x 2 grid of 42 px tiles (9 px label, 22 px value; a single
  draw object rather than a zstack, so the two text runs sit at fixed offsets), with
  the best hand's detail card under it.
- **Completion** is the prototype's six rings in a 2 x 3 grid beside a detail
  pane: cards, jokers, vouchers, challenges, stickers, deck stake wins. Each ring
  is 144 dots on a circle (4 x 4 px, floored to whole pixels) so it reads as a
  continuous stroke; the pane carries the count, the bar and what is left. The
  sticker grid is a button away, as before.
- **Cards** is five type slots with their collection totals and a red count chip.
  The save keeps per-item play counts but no per-playing-card count, so the tab
  shows collection totals and the detail says so; the 52-card P/W/L grid stays
  reachable as a sub-view.
- **Hands** is six cards, one bar each, from the run's hand histogram. That histogram
  is not in the profile, so the note says "this run" rather than implying a career
  total.

Tab order follows the prototype (Records, Completion, Cards, Hands); the plan's
`1 = Cards` was a content mapping, not the strip order. The panel is 420 x 250,
and every row divides that 398 px content box into whole pixels (tabs 4 x 86,
records 3 x 126, rings 3 x 66 + a 180 px pane, cards 5 x 74, hands 6 x 63), so
adjacent containers cannot overlap by a subpixel. All read text is the 6 x 11
face at 1.0.

The panel's `pad` is not applied to container children — layout only insets leaf
nodes — and its VBOX recomputes its height from the children, so rows were
sitting 11 px left of centre and the panel shrank per tab. Fixed-width rows now
centre inside the 420 px panel, and an 8 px top pad plus a stretch child at the
bottom pins the strip to the top and holds the panel at 250 px on every tab.
Custom-drawn boxes use the same pre-baked 9-slice rounded rectangle as the
built-in containers; the CPU-rounded quad they used before is what read as
pixelated steps.

## Settings and the other subpages centre too (2026-12-12)

The same layout rule — a container ignores its own `pad`, and a narrower child
defaults to the left edge — had left the five subpages off-centre:

- **Settings**'s inner VBOX was 300 px wide inside a 320 px panel and sat on the
  left edge; it is centred on both axes. Rows are now minimum-width containers
  (label column 132 px + the control + 8 px ends) centred in the body rather than
  stretched to it. The label box is the full 23 px row, so the 6x11 text sits on
  the row's vertical centre. Every cell of the value cluster — both arrows and
  the value chip — is the red action button, and the text is drawn on the
  button's centre (the old `ty` treated the top-left as the centre, which read as
  top alignment). The active tab is marked by a white focus ring around its
  button instead of the red underline; tabs are fixed 61 px at 11 px.
- **Profile** and **Language** were 280 px panels with `min_h = 0`; the ZSTACK
  gave them the full screen height and the VBOX then shrank them to content, so
  they hung from the top. Each is now a 190/180 px page with an inner body
  (10 px side margins) that fills the height, rows at 260 px and Back at the
  bottom.
- **Credits** gets the same top pad and a bottom stretch child, holding its
  320 x 240 page instead of shrinking to the text.
- **Options** already used margins and a filling body; unchanged.

The stats page followed in the same pass (see above). Its panel uses the
prototype's blue-charcoal `#2B3B41`, and the detail cards and ring/bar tracks use
the rail `#313A3D` rather than the lighter grey field, so the page reads dark
with colour in the values and rings rather than grey.

## Still to do

- Goldens re-recorded for stats, settings, profile, options, language and credits.
