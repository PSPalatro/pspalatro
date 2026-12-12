---
type: doc
status: done
area: ui
tags: [run-setup, page, focus]
---

# CHG-2770-run-setup-page

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Run setup was reviewed from the running build: **"unable to see where my focus is"**, and the page
itself did not match the source. Its chrome was the port's generic sub-page (a black 53% wash, a
1 px **white** ring, a **charcoal** `#413B2B` fill), and its sections could hold focus without any
way to show it.

`create_UIBox_generic_options()` (`UI_definitions.lua:6029-6056`) specifies:

| layer | reference |
|---|---|
| wash | `{G.C.GREY, 0.7}` — #5F7377 at 70%, a **light** wash |
| frame | `G.C.JOKER_GREY` #BFC7D5, `r 0.3`, **emboss** |
| panel | `G.C.L_BLACK` #4F6367, `r 0.2` |
| back | **orange** pill, `minw 2.5`, B pip |

And the focus pass (`ui_draw_focus_pass`) rings `UI_IMAGE`, `UI_BUTTON` and `UI_OBJECT` only — the
deck and stake carousels were `UI_HBOX`, the seed area a `UI_LABEL`, so their focus was invisible by
construction.

## Approach

**The page is the source's stack.** The wash is #5F7377 at 70%; `draw_panel_border()` now draws a
#BFC7D5 frame (r 8, light top edge, dark bottom edge) with the #4F6367 panel inset 3 px. The panel
is the page: 456×260 at (12,6), three pixels of frame visible all round.

**The sections can show focus.** The deck carousel, the stake carousel and the seed area are
`UI_BUTTON` nodes (the seed area `no_fill`), which is what the focus pass admits — so the ring that
`ui_focus_step_by_nav()` already sets is finally drawn. Measured on a captured frame: the deck
section's ring is a 3 px white frame at x 87..372, y 59..134, exactly the section's rect plus 3.

## Tasks

- [x] `src/ui/ui_run_setup.c`: the wash, the frame + panel stack, panel geometry
- [x] `src/ui/ui_run_setup.c`: the three sections are ringable node types
- [x] `docs/changes`: this record

## Part 2 — the two carousels (D2)

The prototype's D2, built:

- **Deck card** 244×96 at (118,42): arrows either side (20×96 at 92 and 368), art 52×72, the name and
  effect in the info column at 166, and the eight-stake **progress column inside the card** at 328.
  The three full-width separators and the 15 pagination dots are gone — the column is the progress.
- **Stake row** 244×30 at (118,152): the D2 carousel, with the **previous and next stakes dimmed
  either side of the current one** (16 px current, 10 px neighbours at 35%), the stake's name and
  description to their right, and arrows at 92 and 368. The old vertical chip strip and the wide
  62 px stake panel are gone.
- **Tabs** moved to the page's top row (23,18 / 113,18 / 203,18) above the DECK label.

Measured on the captured frame: the deck card's ring at x 118 and 362, rows 42 and 138; the stake
row's fill at (300,160) = #333333 with the chips at 122..174 and the name from 180.

## Part 3 — the tab bodies

`setup.active_tab` already existed (LB/RB cycles it) and `CROSS` on PLAY already did the right
thing per tab — Continue loads the run and goes to BLINDS, Challenges opens the challenge screen.
What was missing was that every tab drew the same carousels, so neither was discoverable.

- **NEW RUN** owns the carousels (the deck card, the stake row, the sections and labels): nineteen
  named nodes, shown on tab 0 and hidden on the others.
- **CONTINUE** hides them and shows `Ante · Round · $Money` from `game_peek_save_run()`, or
  `No saved run to continue`.
- **CHALLENGES** hides them and shows `N challenges · press X to open the list`.
- The switch runs only when the tab changes, so the per-frame cost is unchanged (#1335).

`game_peek_save_run()` (save_run.c) reads the save through the same verified path as
`game_load_run()` without applying it, so a corrupt file reads as "no save" rather than half-decoded.

## Part 4 — the owner's repair pass

The owner read Part 3 on the frame and listed what was still wrong. Each item, and what it became:

| Defect | Repair |
|---|---|
| Tabs left-aligned, not in button containers | Three 86×18 pills on one row (`draw_tab_row`, 23,14; active = page blue, inactive = 40% black), labels centred inside them on the Atari TINY font. The red underline is deleted, node and drawer. |
| Carousel arrows invisible | The `'<'` glyph was one hairline of a 2× font. Arrows are now **drawn triangles** (`draw_carousel_arrow`, ±8 px, 8 px tall) in `UI_OBJECT` nodes. |
| Seed/PLAY/Back unreachable by LEFT/RIGHT | The axis is swapped: **LEFT/RIGHT walk the focus order** across sections, **UP/DOWN change the focused carousel's value** (deck, stake) or move the seed cursor. |
| Back focus invisible | Falls out of the same swap: `< Back` is now on the focus path, and the ring is drawn for it. |
| Focus ring too heavy, not rounded | The visible ring was not the focus pass at all: `ui_draw` drew a white rounded copy at −2 with a +4 size and a 3 % pulse under every focused filled button, leaving a **2 px** band. That pulse is now a 1 px ring at −1 with no pulse, and the focus pass only rings what `ui_draw` does not (no-fill buttons, images, objects) — as an outline that repaints nothing, so a focused card keeps its art and its name. |
| Sub-page very dull grey | The page is a three-level stack — page `#37474A`, deck card `#44565A`, stake well `#2F3E41` — instead of one flat `COLOR_PANEL_BG`. |
| Deck info not contained in the carousel | Info column widened to 160 px at 170,52 and the effect text dropped to 0.7, so name and effect wrap inside the card rather than over its right edge. |
| Seeded row overlapped PLAY | The caption was hidden by a #1332 workaround, so the toggle read as an unlabelled box. It is un-hidden at 37,196; checkbox at 23,196; seed value at 130,196; PLAY moved to 200,196. |
| Continue invisible with no save | The inactive tab was drawn at 27 % alpha, which on the inactive pill is the pill. It is 53 % now: still the "nothing to continue" state, still readable. |

Two layout facts the repair pass had to learn, both recorded because they cost a cycle each:

- **A tab label's `halign` is layout, not text.** With `halign = CENTER` the root laid all three
  tabs out at the page's right edge, so the pills were empty and three labels sat over the
  right-hand card. `halign = START` puts each label on its pill's `off_x`; the string still
  centres in its 86 px box because `text_halign` defaults CENTER.
- **The focus pass runs after the tree.** Any fill there covers the focused control's contents —
  the first attempt drew white at −2 and the node's colour at −1, which erased the card's art
  and name. The ring is an outline only, 1 px on each edge, and a focused card still measures
  non-flat art pixels and 641 text pixels in its info column.

## Part 5 — the two layout defects the frame showed

Both were visible only as numbers, so they are recorded as numbers:

- **The deck's description box sat over the art.** The info column was widened to 160 at x=170 in
  Part 4 to make the effect text wrap, but the card art ends at 178 — 8 px of white badge over the
  card back. The column is 144 wide at 184 now: right of the art, ending at 327 just short of the
  stake column at 328. The box also stopped carrying 20 dead pixels (h 56 → 40, which is name 14 +
  gap 4 + effect badge 18).
- **PLAY and `< Back` were on different baselines.** PLAY at y=196 and Back at y=206 put a 10 px
  step in the middle of one action row. Checkbox, caption, seed value, PLAY and Back share y=200;
  the 12 px checkbox is centred at 204 and the caption at 202. Back moved to 292 so PLAY's 80 px
  ends at 284 with an 8 px gap.

Measured on the captured frame: badge 184..327 (art ends 178), PLAY 201..218, Back 200..219.

## Part 6 — the owner's second read

Six defects, all from the running build:

| Defect | Repair |
|---|---|
| The sub-page is too large | The page was 456×260 at (12,6) with content only ever reaching x=388 — a dead right column. It is 400×240 at (40,14), centred on the frame, and the content was re-laid to fill it. |
| Tabs left-aligned, grey, unreadable | The three pills are centred as a group (108/198/288, 84 wide in a 400 page), the labels moved from the Atari TINY at 0.7 to the 6×11 body face at 0.9, and inactive tabs are cream at full strength on a near-black pill instead of `#888888`. |
| Seeded Run unreadable, no checkbox | The checkbox was still declared at x=100 while the caption had moved to 42, and it was a `#444444` square on a `#37474A` page — 18 levels of contrast. It is at 160,206 now: cream frame, dark well, blue while editing, and a drawn tick once a seed is set. Caption at 174,204 on the body face at 0.8 in cream. |
| PLAY / `< Back` look right-aligned | The pair sat at 204..370 in a 456-wide page (centre 287 against a page centre of 240). The bottom area is two centred rows now: the seeded toggle and seed value on 204..220 (158..322), PLAY and Back on 224..244 (158..321, centre 239). |
| Deck info unreadable | The effect text was `COLOR_CREAM_DIM` on a white badge — light grey on white. It is `#444444` at 0.8 now. The stake's effect text went from `COLOR_TEXT_DIM` to cream. |
| Palette should follow the deck/stake | The stake is the one axis here with a colour table (`g_stake_colors`), so the card carries a 2 px bar in the selected stake's colour. Tinting the whole fill was tried first and rejected: White stake turned `#44565A` into `#728083`. |

## Part 7 — navigation axis and the stake pips

- **The axes were the wrong way round.** Part 4 made LEFT/RIGHT walk the sections and UP/DOWN change
  the value; the owner navigates the other way: **UP/DOWN walks the sections** (deck → stake → PLAY →
  Back → seed) and **LEFT/RIGHT is the carousel axis** (deck, stake). While the seed is being edited,
  UP/DOWN still edits the character and LEFT/RIGHT moves the cursor; CROSS leaves edit mode.
- **Back could not show focus.** Its focus target was the no-fill row the helper returns; a row
  cannot draw the ring. The row's inner button carries `focus_order` 4 and `nav_index` 4 now, so
  DOWN from PLAY lands on the thing that paints, and `test_input_menu` asserts that step.
- **The stake column read as eight orphaned dots.** Framing it as a well was tried and rejected on
  the console: it still read as a tower of icons beside the deck. It is **deleted** — node, drawer,
  declaration and its regression test — and the effect badge took the width back (184..343). The
  stake row's own prev/current/next chips are the stake display.


## Part 8 — the reference palette, readable stake text, the arrow button

- **Palette.** The reference's constants (globals.lua): `RED #FE5F55` is the default button
  (`UI_definitions.lua:614`), `GOLD #EAC058` the primary action, `L_BLACK #4F6367` the inner
  surface, `BLACK #374244` the page. They are `COLOR_BUTTON_RED`, `COLOR_BUTTON_GOLD`,
  `COLOR_SUBPAGE_SURFACE` in colors.h, and run setup uses them for the page, card, active tab,
  arrows, PLAY (gold) and Back (red).
- **Stake modifiers were there but unreadable.** Name and modifier sat centred in a 30 px row, so
  they started 40 px away from the chips at ~8 px text. The row is 36 px, both lines are
  left-aligned from x=180, name 0.9, modifier 0.8.
- **Arrows are buttons.** Three designs were rendered (full-height square bar, 30 px square,
  bare gold chevron); the owner chose the full-height bar: 24 px wide, the container's full
  height, square corners, red fill, white chevron.
- **Challenges.** Same page as run setup (400×240, centred — it was full-screen minus 60),
  rows 16 px on `COLOR_SUBPAGE_SURFACE` with cream text at 0.7, and the row width is derived from
  the page rather than `SCREEN_WIDTH`, which had made two 231 px columns overflow a 400 px page.

## Assessment — the other sub-pages

The palette reached them in this pass because it lives in the shared helpers: `COLOR_MODAL_BG`
(now `#374244`) is the panel of menu modals, credits, stats, endgame, run info, pause, high scores,
challenges and collection, and the pattern-5 Back button is red everywhere from one edit.

What is still per-screen, worst first:

| Screen | Finding |
|---|---|
| `booster.c`, `pause.c` | still build rows with `COLOR_BUTTON_GREY` (#555555) — the last two screens on the old grey. |
| Page sizes | 280×220 (menu modals), 320 (credits), 360×220 (stats, ×2), and `SCREEN-60 × SCREEN-20` (endgame, run info, pause). Run setup and challenges are 400×240; the rest should follow or justify their size. |
| `stats.c`, `credits.c` | body text at 0.6–0.65 in several rows; below the 0.7 floor the bit-button font reads as texture rather than words. |
| `collection` list/detail | rows use the default button fill; moving them to `COLOR_SUBPAGE_SURFACE` is a two-line change once the size is settled. |
| Settings | has its own component kit (`test_settings_components`) rather than the shared helpers; it needs the same palette applied in its own table. |
| Buttons | 42 `ui_button()` sites across screens; red is now the default for Back, gold reserved for the confirming action. Any row that is neither should stay on `COLOR_SUBPAGE_SURFACE`, not read as a CTA. |

## Part 9 — the assessment, applied

- **booster / pause**: the last two `COLOR_BUTTON_GREY` rows moved to `COLOR_SUBPAGE_SURFACE`
  with cream text at 0.8; pause's Continue/Settings stay gold, Exit stays danger-red.
- **Page sizes**: pause, credits and high scores take the 400×240 page. Challenges was the worst
  of them — its panel was the *root*, so `ui_layout()` stretched it to the whole screen; it is a
  child of a sub-page root now and measures 40..439 × 16..258 with nothing drawn outside it.
- **Text floor**: stats' "?" and its two buttons, credits' two grey lines, and collection's twelve
  category rows all moved from 0.6–0.65 to 0.7–0.75. Credits' `#888888` lines are cream.
- **Collection**: the category red is now `COLOR_BUTTON_RED`, so the grid matches every other
  sub-page's default button.
- **Settings** is untouched in this pass. It has its own component table and no suite compiles
  `ui_settings.c` (the one that exercises it textually includes it), so a colour change there is an
  edit-gate coverage gap; it deserves its own pass rather than a one-line recolour.

## Part 10 — the rest of the list

- **Sizes.** stats (both builders), end game and run info take 400×240; end game was 320×270 and
  run info 300×240. End game's eight stat lines plus its buttons only fit at `modal->gap = 1`.
  Captured: the panels measure 40..439 and nothing the screens own is drawn outside them (the
  bright pixels around run info are the gameplay HUD behind the wash, not its content — they are
  identical at 300 and 400 px).
- **Settings.** Steppers and pill buttons are `COLOR_SUBPAGE_SURFACE` with cream text, the Back
  button is the shared red, and inactive tab labels are cream instead of `#888888`. Its underline
  is unchanged.
- **The coverage gap is closed properly, not waived.** `gen_path_map.py` now carries an explicit
  `TEXTUAL_INCLUDES` table for sources a suite `#include`s instead of compiling —
  `test_settings_components` includes `ui_settings.c` and lists it only as a prerequisite (#1490),
  so inverting `*_SRCS` called it uncovered while the suite does exercise it. `make path-map` and
  `make check-path-map` both pass with the entry.

Nothing from the Part 8 assessment is open.

## Part 11 — options and the collection category

- **Options** was a 280×220 charcoal panel with three ad-hoc row colours (`#663333`, `#4444CC`)
  at 0.65. It is the 400×240 page now, with a sub-page title and three 24 px
  `COLOR_SUBPAGE_SURFACE` rows at 0.85, plus the shared red Back.
- **Collection category** was a 450×248 `#666666` slab with a 1 px white border — the last
  sub-page on the old modal fill. It is 400×240 on `COLOR_MODAL_BG`.
- **Margins.** A VBOX stretches `expand_w` children to its full width, so the panel's own pads
  never reached these rows: they ran border to border and the titles sat on the top edge. Both
  pages keep an inner body now — options' rows measure 54..425 in the 40..440 page (14 px), the
  collection split 50..429 (10 px). The titles needed a spacer, not a margin: the body VBOX
  pushes its scissor at its own top edge and the title is its first child, so the face's
  ascenders were clipped there — they start at 41 (options) and 25 (collection) now.

**Pages are sized to their content, not to the largest page.** Options carries a title, three rows
and Back, so it is 300×180 (measured 90..389 × 46..228) instead of 400×240. **Credits** is
320×240: its text measures 123..350, so a 400 px page carried 90 px of dead width. The rest keep
400×240 because their content measures to it — high scores' two columns reach 40..439, stats is a
dense grid, and end game / run info fill the height. 400×240 is the ceiling for the dense pages
rather than a rule every page follows.

**Collection detail** is a page now: 400×240 on `COLOR_MODAL_BG`, measured 40..439 × 16..229, where
it used to be a transparent full-screen panel over a baked modal.

**Collection list** is a **240×224 page showing 3×2 = 6 cards**: 48 px art and the name at 0.85 in a
66×78 cell, measured 120..359 × 24..248 with nothing drawn outside it. `COLLECTION_ITEMS_PER_PAGE`
is 6, and the paging/traversal tests derive their row width from the constant rather than the old
5×3 literals. The header needed a 5 px spacer, not a pad: its ascenders sat one pixel above the
page edge and a pad did not move them.

**The list page fits the cards it shows.** A page with one row is 82 px shorter than the 3×2 page,
so the last page of a category does not wear a page of empty cells. That exposed a latent bug: the
grid's `focus_nodes[]` was only filled for the rows built, and the nav helper scans until the first
NULL — a one-row page left uninitialised stack pointers in the tail. The array is zeroed and the
helper is told `rows_used` rather than the maximum.

**Settings labels** follow the reference's localisation: "Play/Discard Button Position" (was
"Button Pos"), "Display Stake Stickers" (was "Display Stickers in Run"), "CRT" (was "CRT Effect")
and "Game Volume" (was "SFX Volume").

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `edit-gate --budget 300` — ok, 41 suites
- [x] Frame measured: page #374244, card #4F6367, stake row #2F3A3C, PLAY #EAC058, Back #FE5F55
- [x] Focus ring measured on the captured frame: exactly one pixel at every edge — row 41 top, row 138
      bottom, column 117 left, column 362 right — with the deck's art and 641 text pixels intact
- [x] Frame: deck card 118..362 × 54..150; stake row 118..362 × 160..196 with prev/current/next
      chips; arrows 24 px wide at the container's full height; action rows centred at 158..322 / 158..321
- [x] `test_run_setup_def`: NEW RUN shows the carousels and hides the note; CONTINUE hides all
      nineteen nodes and says "No saved run to continue"; CHALLENGES says how many there are
- [x] `test_run_setup_components`: pills, centred labels and drawn arrows; the deck plate holds the
      art and the info column, the stake plate holds its badge
- [x] `test_input_menu`: RIGHT lands on the stake, UP/DOWN changes its value
- [x] Part 5 frame: badge 184..327 with the art ending at 178; PLAY and Back both on y=200
- [ ] Owner's look — Parts 4 and 5 are on the frame awaiting the owner's read

## Context sync

- [x] No — the page's contract is unchanged; it now matches the reference's values

## Notes

- The **Challenges tab does not embed the list**: pressing X on it (with the ring on PLAY) opens the
  existing challenge screen, which is the reference's route too. A later pass could host a compact
  list inline if the tab should be self-contained.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
