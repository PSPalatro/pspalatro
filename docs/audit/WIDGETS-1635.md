---
type: doc
status: done
area: project
tags: [widgets,1635]
---

# Widget render inventory — #1635 (corrupted widget rendering: wrong colours, grid artefacts, design deviation)

**Reference** — dated audit report. Every finding below is either a *measurement* (a pixel or a byte
read out of a committed frame or a baked asset, with the command that reads it) or a *citation* (a
file and symbol). Nothing here is an impression from a screenshot alone.

**Issue:** #1635 — corrupt widget rendering (wrong colours, grid artefacts, design deviation).
**Date:** 2026-09-19.
**Anchor:** `github/main` @ `18881e67` (branch `wt/1635-widget-render-inventory`).
**Runtime:** PPSSPP v1.20.4 via `make golden-test`; frames read from
`tests/integration/golden/<screen>_frame_120.raw` (480×272 RGBA, the game's own framebuffer dump).

## 0. Verdict

Two of the three user-reported symptoms are real, reproduced, and root-caused to code:

| Report | Verdict | Root cause |
|---|---|---|
| "Some buttons show grid patterns instead of solid fills" | **REAL** — 4×4 Bayer grid on every baked flat fill | ordered dithering is applied to *flat* colours, not just gradients (`tools/convert_assets.py`, `src/quant.c`) |
| "Some widgets render in wrong colours (e.g. red when should be white)" | **REAL** — the sidebar chip is a blank tinted square where the spec has a white chip glyph; a colour constant documented as brown/orange evaluates to blue | `src/ui/sidebar.c` (`ui_image(-1, …)`), `src/colors.h` |
| "Some elements don't match the component-library spec" | **REAL (minor)** — the toggle is a full-size coloured button, not the spec's 12×12 checkbox | `src/ui/ui_settings.c` (`make_toggle()`) |

Widgets that are **not** corrupted (measured, so the list is a result and not an absence of looking):
the four main-menu buttons, the settings slider (floating-point-free: red fill + `#333333` empty track,
exactly the spec's two colours), the settings tab underline, the procedural 9-slice panel fills
(perfectly flat, zero 4×4 structure), and the credits/settings modal chrome.

## 1. How the frames were read

The golden dumps are the port's own pixels, so a corruption can be measured rather than described.
Three probes were used, all on committed artefacts:

| Probe | What it answers |
|---|---|
| 8×8 block scan for a *pure* 4×4 pattern (class means carry all the variance, residual < 5 %) | where on a screen a dither grid is visible, and how strong |
| 16×12 pixel dump of a region | the literal pixels, so a claim is quotable |
| unswizzle of a baked carray (`build/generated/tex_*.c`) | whether the pattern is in the *asset* or added by the GPU |

The dump that settles C1 (below) is the 8×8 tile at (220,136) of the shop frame, which is the shop's
own background felt:

```
11333300 11222200 22333300 11222200 11333300 11222200 22333300 11222200
11222200 22333300 11332200 22333300 11222200 22333300 11332200 22333300
…  (the four rows repeat exactly, so the pattern is 4×4 on screen)
```

R = `0x11, 0x22, 0x33` = 17, 34, 51 — the *only* three values it takes are three adjacent 4-bit
levels (17, 34, 51 = level × 17), arranged in a Bayer lattice. The source art there is one flat
colour.

## 2. Inventory — every widget variant, its builder, its draw path, its verdict

Severity key: **blocking** (a hard spec property is violated) · **minor** (visible deviation, usable) ·
**cosmetic**.

| # | Widget variant | Built by | Drawn by | Reference | Verdict |
|---|---|---|---|---|---|
| 1 | Standard action button (PLAY / OPTIONS / EXIT / COLLECTION) | `ui_menu.c` | `ui_draw_leaf()` `UI_BUTTON` path | component-library §1 | OK (measured: solid fill, white focus border, emboss reads correctly) |
| 2 | Sidebar button tile (Run Info / Options) | `ui_builders.c` sidebar tree | baked overlay quad, `draw_sidebar_widget_overlays()` | `docs/design/specs/sidebar.md` §2 zone 4 | **C1** grid |
| 3 | Back button (subpage chrome) | `ui_menu.c`, `ui_run_setup.c` | `UI_BUTTON` path (9-slice) | component-library §1 "Back button" | OK geometrically; **C3** when built with `COLOR_STEPPER_BG` |
| 4 | Blind SELECT / SKIP | `blinds.c`, `ui_builders.c` | `UI_BUTTON` path | component-library §1 | OK |
| 5 | Label — horizontal, shadowed | `ui_label()` | `ui_draw_leaf()` `UI_LABEL` path | component-library §3 | OK |
| 6 | Label — `vert` (stacked glyphs) | `ui_label_vert()` | same | component-library §3 | OK (no vertical label is on a covered screen) |
| 7 | Label with `text_effects` (float / rotate / pulse) | sidebar `ud 3/4/6/5` | `graphics_draw_text_center_effects()` | `docs/design/animation-timing.md` §5.8 | OK |
| 8 | Slider (settings screenshake) | `draw_shake_slider()` | `UI_OBJECT` | component-library §5 | OK — measured fill `#ff4444` (`COLOR_BLIND_RED`), empty `#333333` (`COLOR_PANEL_BG`), exactly the spec's two rows |
| 9 | Slider (UI_SLIDER type, audio volume) | `UI_SLIDER` nodes | `ui_draw_leaf()` `UI_SLIDER` path | component-library §5 | OK |
| 10 | Carousel / stepper (Game Speed, Button Pos, debug warp) | `draw_carousel()`, `draw_speed_carousel()`, `draw_button_pos_carousel()`, `draw_language_picker()` | `UI_OBJECT` | component-library §5 + settings-modal §4 | **C3** (background renders blue, constant documented brown/orange) |
| 11 | Toggle (Yes/No) | `make_toggle()` | `UI_BUTTON` path tinted `COLOR_TOGGLE_BG` | component-library §5 (`label [ ]`, 12×12 box) | **C4** deviation |
| 12 | Tab bar + active-tab underline | `draw_settings_tab_underline()`, `draw_tab_underline()` | `UI_OBJECT` | component-library §7 | OK |
| 13 | Pagination dots (run setup) | `draw_pagination_dots()` | `UI_OBJECT` | component-library §7 | OK |
| 14 | Checkbox (seeded run) | `draw_seeded_checkbox()` | `UI_OBJECT` | component-library §5 | OK |
| 15 | Panel / modal / row container (9-slice) | `ui_vbox()` etc. | `ui_draw()` container path, `TEX_ROUNDED_RECT_WHITE` | component-library §2 | OK — measured **perfectly flat** (4×4 class spread 0.1/255) |
| 16 | Panel border (run setup, settings) | `draw_panel_border()`, `draw_settings_panel_border()` | `UI_OBJECT` | component-library §2 | OK |
| 17 | Stake chip / stake column | `draw_stake_chip()`, `draw_stake_column()` | `UI_OBJECT` | `docs/design/specs/stakes.md` | OK |
| 18 | Separator line | `draw_separator_line()` | `UI_OBJECT` | component-library §3 | OK |
| 19 | Card (`UI_CARD`) | `ui_card.c`, `card_render.c` | `ui_draw_leaf()` `UI_CARD` path | `docs/design/specs/card-modifiers.md` | OK (drawn from the card atlas, 1:1) |
| 20 | Image (`UI_IMAGE`) | `ui_image()` | `ui_draw_leaf()` `UI_IMAGE` path | — | **C2** when constructed with `texture = -1` |
| 21 | Sidebar widget overlay (score badge, chips/mult pills, tiles, wallet) | `ui_builders.c` sidebar tree | baked `TEX_GEN_SIDEBAR` quad + per-widget atlas quads | sidebar spec §2 | **C1** grid on the baked background; geometry OK |
| 22 | Blind panel (small / big / boss) | `blinds.c` | baked `blind_panel_*.png` | `docs/design/specs/blind-select.md` | **C1** grid on the flat panel fill |
| 23 | Shop slot / shop item tile | `shop.c`, `ui_builders.c` | baked atlas quads | `docs/design/specs/shop.md` | **C1** grid on the shop felt (largest affected surface) |
| 24 | Collection cell overlays (edition icon, undiscovered `?`, win sticker) | `draw_coll_edition_icon()`, `draw_coll_undiscovered_q_cell()`, `draw_coll_joker_win_sticker()` | `UI_OBJECT` | `docs/design/specs/collection.md` | OK |
| 25 | Progress bar (stats / collection capsule) | `ui_high_scores.c`, `ui_builders.c` | `UI_OBJECT` | component-library §6 | OK |
| 26 | Hint / deck-info panel | `draw_hints.c`, `draw_deck_info.c` | 9-slice `TEX_ROUNDED_RECT_WHITE` | — | OK — flat, no grid |

> **Correction 2026-10-13 (#2290):** row 19 above names `src/ui/ui_card.c` and a `ui_draw_leaf()` `UI_CARD` path — both are gone (`ui_card.c` deleted in #2284, the `ui_card()` constructor in #2288, the `UI_CARD` node type itself in #2290: nothing ever constructed it). The row's verdict still holds for what it measured — cards render from the atlas 1:1 — but the draw path is `draw_card()` → `game_draw_card()` via `UI_IMAGE`, never `UI_CARD`. This table is a frozen audit; the row is corrected here, not rewritten.

## 3. Corruptions

### C1 — a 4×4 Bayer grid is baked into every flat fill (blocking; the reported "grid patterns")

**Symptom.** Dark flat areas are not solid: they carry a 4-pixel checkerboard. On the shop screen this
covers the whole felt behind the items (measured: 108 of 2040 8×8 blocks, a contiguous rectangle
x 144-360, y 136-248, mean RGB (24, 45, 43)); on the sidebar it appears as vertical strips through the
baked background (measured 4×4 lattice at x 12-27, y 104-115 of `blinds_frame_120.raw`).

**Reproduction.** `python3` over the committed frame — the 8×8 tile above is at (220,136) of
`tests/integration/golden/shop_frame_120.raw`. Visually: PPSSPP, shop screen, look at the felt.

**Evidence that it is the asset and not the GPU.** The sidebar background is a baked carray, and
unswizzling `build/generated/tex_sidebar_bg.c` shows the same lattice *in the stored texture*: in a
flat region the 4-bit channels take exactly two adjacent levels in a 4×4 pattern
(`f011 f111 f011 f121 …`), with **zero** variance inside each of the 16 phase classes. The pattern is
in the pixels that ship in the EBOOT.

**Root cause.** `tools/convert_assets.py` quantises *every* baked texture with
`rgba_to_abgr4444_dithered` (`tools/convert_assets.py`, the call in `convert_png()`), and the runtime
loader does the same (`graphics_load_texture_from_image()` in `src/graphics.c`). Both mirror
`convert_8888_to_4444_dithered()` in `src/quant.c`, whose non-dither fast path only fires when every
channel is *already* 4444-representable — a multiple of 17. None of the UI palette is: `#17191b`,
`#121415`, `#2c3235`, `#323a3d` (sidebar spec §2) all land between levels. So for a flat fill the
Bayer matrix does exactly what it is designed to do — it alternates between the two neighbouring
levels — and the result is a grid where the reference has a solid colour.

This contradicts the quantiser's own stated contract: `src/quant.h` says the dithered entry point is
for "textures with gradients (joker art, edition overlays, card faces)" and `tools/texture_quant.py`
claims "flat colour art (stickers, icons) is byte-identical with and without the dither pass". That is
true only of art whose channels are multiples of 17; for the palette above it is false.

**Why the goldens did not catch it.** The pattern is deterministic, so every golden records a
*stable* grid and never reports drift. A committed frame that contains the artefact cannot flag the
artefact.

### C2 — the sidebar blind-chip sprite is an untextured square (minor; the reported "wrong colour")

**Symptom.** On the score row the label "Round score" is followed by a 10×10 solid block — no glyph,
hard square corners, sitting between the label and the score value.

**Measured.** `blinds_frame_120.raw` y 84-93, x 62-71, uniform `#8a8a8a`; the same block is `#c8a163`
on a Big Blind frame, i.e. it tracks the blind — it is the `ud == 2` node.

**Root cause.** The node is created with no texture:
`struct UINode *stake = ui_image(-1, 0, 0, 16, 16, 20, 20);` in the sidebar builder. `ui_draw_leaf()`
falls back for `UI_IMAGE` with `texture < 0` to `graphics_draw_rounded_solid_quad()`, which draws a
plain square (its "rounded" branches are squares by construction), so the node renders as a flat
rectangle in whatever tint `ui_update_sidebar_data()` writes — `COLOR_TEXT_DIM` (grey) for the Small
Blind, `COLOR_SIDEBAR_CHIP_GOLD` for the Big, `COLOR_SIDEBAR_CHIP_RED` for the Boss.

**Spec.** `docs/design/specs/sidebar.md` §2 zone 2: an **8×8 white chip glyph** at x=90-98, y=84-92,
inside the right-hand telemetry box next to the value at x=100-118. The port draws a 10×10 tinted
square at x=62 — the spec's white glyph, and the spec's position, are both absent. The atlas that
holds the real chip does exist and is loaded (`TEX_BLIND_CHIPS`, drawn for the blind badge by
`draw_gameplay.c`), so this is a wiring gap rather than missing art.

**Resolved (GH #1642, `docs/changes/CHG-1642-sidebar-stake-chip.md`).** The reference was consulted and
neither the geometry nor the tint above survives it: the row is `contents.dollars_chips`
(`UI_definitions.lua:1357-1370`), whose sprite is `get_stake_sprite(G.GAME.stake or 1, 0.5)` — cell
`stake` of the **chips** atlas (`misc_functions.lua:1819-1822`), i.e. `TEX_CHIPS`, *not* the
`TEX_BLIND_CHIPS` this section recommends, and drawn with no tint (its cells are pre-coloured, and the
spec's white glyph is simply White Stake's cell). The node now draws 8x8 at x=90, y=84, untinted.

**Follow-up (GH #1666, `docs/changes/CHG-1666-sidebar-blind-badge-dead-path.md`).** The
`TEX_BLIND_CHIPS` line above pointed at `draw_blind_chip_badge()` (`src/draw_gameplay.c`), which looked
up id 525 — and no builder created that node after the flat-ZSTACK sidebar rewrite, so the badge was
never drawn: the draw path is removed rather than left looking wired. The reference's badge is the
blind's own `G.GAME.blind.children.animatedSprite` (1.5x1.5 units) inside `create_UIBox_HUD_blind()`'s
black objectives box — a box bonded to the sidebar's empty `row_blind` row that this port does not
draw, and the sidebar has no blind chip node.

**Resolved (GH #1670, `docs/changes/CHG-1670-sidebar-hud-blind-box.md`).** The box *is* drawn now, so
this section's `TEX_BLIND_CHIPS` line lands after all — as the badge, not as the score row's glyph: the
in-game header carries the blind's own sprite (BlindChips.png cell `run.blind`) in the box, and the
`#1548` kick that had no node to ride moved onto it. The stake glyph (`TEX_CHIPS`, #1642 above) and the
badge are the two sprites the reference keeps separate, and they are two nodes here as well: ud 2 and
ud 24.

### C3 — `COLOR_STEPPER_BG` is documented brown/orange and evaluates to blue (minor)

**Measured.** The Game Speed / Button Pos value boxes render `#4488aa` (blue): 920 pixels in one box
at x 300-379, y 92-106 of `settings_frame_120.raw`.

**Root cause.** `src/colors.h` defines `COLOR_STEPPER_BG 0xFFAA8844u` with the comment
"Brown/orange — stepper buttons". Under this project's convention the packed word is **AABBGGRR**
(`graphics_make_color()` in `src/graphics.c` documents it, `src/colors.h` restates it), so
`0xFFAA8844` is RGB(0x44, 0x88, 0xAA) = blue. The value was written in RGB order. Read as RGB the
constant is exactly the documented brown/orange, which is the tell: the *comment* describes the
intent and the *value* does not implement it.

This is the same family of defect COMPONENTS-643 recorded as blocking ("ABGR/RGB colour-constant
family"), still present for this constant. It is an inventory finding, not a guess at which of the two
halves is wrong: either the value or the name must move, and that is a design call.

### C4 — the toggle is a full-size coloured button, not the library's checkbox (cosmetic/minor)

`make_toggle()` builds a `UI_BUTTON` with `COLOR_TOGGLE_BG` and the label "Yes"/"No" (measured: two
`#44aa44` boxes x 330-379, y 127-161 of `settings_frame_120.raw`). `docs/design/component-library.md`
§5 specifies a checkbox: `label [ ]`, box 12×12, white check when checked, and settings-modal §4 gives
the checkbox's on/off colours. The port's version is legible and deliberate-looking, but it is a
different component from the one the library defines.

**Follow-up, 2026-09-19 (#1644) — resolved: the port was the deviation, not the library.** The
coloured button is retired; the toggle is now built from §5's pattern. This note is appended rather
than folded into the finding above, because the finding is the record of what the branch measured.

- `make_toggle()` (`src/ui/ui_settings.c`) is replaced by `make_checkbox()` — a `UI_OBJECT` with
  `min_w = min_h = CHECKBOX_BOX` (12), a `UI_REF_BOOL` ref and `ui_toggle_default_handler`, so the
  input path (`CROSS`, and D-pad LEFT/RIGHT in `input_menu.c`) is unchanged. All eight call sites use
  it, and the label stays the row's, which is what makes the component read `label [ ]`.
- `draw_checkbox()` fills the box with settings-modal §4's pair — on `COLOR_ACCENT_BLUE`, off
  `COLOR_DARK_GREY_2` — and draws §5's white check mark inside it as two rotated quads of unequal
  length meeting at an elbow (short arm down-right, long arm up-right), the idiom `card_render.c`
  already uses for the debuff X. An X is two *equal* bars, which is why the test asserts the lengths
  differ.
- The three colours this replaces: the box's fill now comes from settings-modal §4's pair rather than
  `COLOR_TOGGLE_BG` (`src/colors.h`), which is left in place with no remaining caller but its own
  definition — as is `ui_toggle()` (`src/ui/ui.c`), the generic bool-button builder this screen never
  used. Deleting either is a separate call, and neither can render now.
- The pair matches the seeded-run checkbox (`draw_seeded_checkbox()`, `src/ui/ui_run_setup.c`), which
  §5 and `docs/design/specs/run-config.md` §4 both record, so the two checkbox implementations agree.
- `docs/design/component-library.md` §5 is amended in the same change: the component now names its
  on/off colours, its two draw functions and the mark's shape. §4 item 4 below is therefore spent.
- Witness: `tests/unit/test_settings_components.c` captures the draw calls and asserts the component
  (box size and type, on/off colour, two white arms of unequal length meeting at an elbow inside the
  box, no mark when off, focusable, activation flips the ref). Eight mutants of the new code were each
  caught by a named assertion.

The frame this changes is `settings` (`tests/integration/golden/settings_frame_120.raw`), whose
`sha256` is re-recorded with the change; `settings` declares `src/ui/ui_settings.c` as a source, so the
gate reports the re-record rather than drifting.

## 4. Recommended fixes (tracked, not landed here)

1. **C1** — stop dithering flat colour. The dither's purpose (kill banding on gradients) survives a
   *local* test: apply the Bayer offset only where the pixel's plain 4-bit level differs from a
   neighbour's, and take the exact level where it does not. That is the rule `src/quant.h` already
   states in prose. It is a policy change across `src/quant.c`, `tools/texture_quant.py`, both bakers
   and `tests/unit/test_quant_parity.c`, and it re-renders every screen — so it needs a golden
   re-record (`make golden-update`) on a machine with a runtime. **Do not land it as a one-file
   patch**: the parity test pins the three paths together on purpose (GH #1326).
2. **C2** — give the chip node `TEX_BLIND_CHIPS` (the atlas frame size is already known at runtime as
   `g_blind_chip_frame_size`) and move it to the spec's telemetry box; or delete the node and draw the
   glyph in the sidebar overlay pass. Confirm against the reference which of geometry and tint is
   wanted before changing either. **Done in GH #1642 — but the atlas is `TEX_CHIPS`, not
   `TEX_BLIND_CHIPS` (see C2's "Resolved" note).** The `TEX_BLIND_CHIPS` half landed in GH #1670: that
   atlas is the in-game header's badge (the blind's own sprite), which is a different node from the
   score row's stake glyph.
3. **C3** — decide the intent (brown/orange or blue) and make the constant match, then check the other
   constants with prose names for the same transposition.
4. **C4** — build the toggle from the library's checkbox pattern, or amend component-library §5 if the
   button is the intended port shape. **Done (#1644):** the port was the deviation — the toggle is now
   §5's checkbox and §5 was amended to name its colours, draw functions and mark shape. See the dated
   note under C4.

## 5. Not findings

- **The goldens are not mis-anchored by this.** All nine frames reproduce and the drift report is
  unchanged; C1 is present *in* the goldens and consistent between runs.
- **`docs/changes/CHG-1615-lease-false-failure.md` is unindexed on `main`** (pre-existing, unrelated
  to this audit): `python3 scripts/check-doc-index.py` fails on it with or without this document.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
