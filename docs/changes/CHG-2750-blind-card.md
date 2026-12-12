---
type: doc
status: done
area: ui
tags: [blind, layout, palette]
---

# CHG-2750-blind-card

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The blind-select screen drew three identical cards from three **baked 100×220 PNGs**
(`TEX_GEN_BLIND_PANEL_SMALL/BIG/BOSS`) squashed into the 97.33×190 tile — −7% wide, −16% tall —
with the text overlay still carrying the pre-panel 105×225 slot offsets. Every panel offered a
green SELECT and a red SKIP, so nothing read as "this is the one"; the panels' own baked frames
would also have doubled any container the design drew on top of them.

The design was agreed against the reference's own card, `create_UIBox_blind_choice()` in
`functions/UI_definitions.lua`, in `tools/prototype/blind-select.html` variant **R6**.

## Approach

**The card is the reference's card, rebuilt from slots.** One `UI_ZSTACK` per panel, with
surfaces drawn under the tree:

```
panel (112/213.33/314.66 × 82, 97.33×190+12)
├── card block   4,4    w−8 × 138
│   ├── state button 9,9 w−18 × 13   SELECT / UPCOMING / DEFEATED, G.C.ORANGE
│   ├── name banner  9,26 w−18 × 14  darken(blind, .3), outlined in the blind
│   ├── chip art     44, centred 26×26
│   ├── effect text  6,73 / 6,83     boss debuff lines
│   └── score box    8,93 w−16 × 43  G.C.BLACK: Score at least / ● target / Reward: $N+
└── actions strip 4,146 w−8 × 34     tag token + Skip Blind, or the boss's ante lines
```

**The panel runs past the screen's bottom.** Its fill is 12 px taller than the tile with radius
on the top corners only, so the bottom edge and its outline fall off the screen and the row reads
as continuous with the frame. `TEX_GEN_BLIND_PANEL_*` is retired (enum, both load paths, art).

**The palette is the reference's, computed — not chosen.** Small is `mix(G.C.BLUE, G.C.BLACK, .6)`
`#1679B4`, Big `mix(G.C.ORANGE, G.C.BLACK, .6)` `#AE7C1B`, the boss its own `boss_colour`, the
banner `darken(that, .3)`, the score box `G.C.BLACK`, the target `G.C.RED`, the reward `G.C.MONEY`,
the skip row `UI.BACKGROUND_INACTIVE`/`TEXT_INACTIVE`, "Up the Ante" `G.C.FILTER`. The port's teal
and forest green were neither. Per-boss colours are **data**: `g_boss_colours[]` in
`src/util_boss.c`, read off the reference's `P_BLINDS`; the port's five custom showdown bosses
take Crimson Heart's red rather than an invented hue each.

**The state button is the state, and the only control.** It is orange on a selectable blind and
the inactive grey pair when settled, and its label carries SELECT / UPCOMING / DEFEATED — the
opposite idea to the old green/red action colours. The card lifts and zooms 5% while it holds
focus, through the same transform the surfaces and the children share, so a fill and its text
cannot part. Settled cards are dimmed 45%, upcoming 60%, by scaling the surface colours rather
than blending them, so a block never reads as the same grey as the panel behind it.

**Boss as current**: the skull replaces the chip art, the strip carries the reference's three
lines (Up the Ante / Raise all Blinds / Refresh Blinds), and the Director's Cut reroll pill takes
that strip. The pill had **never drawn**: its area starts hidden, `ui_layout()` returns early on
an invisible node, so the button inside kept a 0×0 rect, and its ids lived in `userdata` rather
than `ui_set_id` so the per-frame lookup found nothing. Both are fixed — the area is laid out
with its rect before being hidden again, and both ids are declared.

## Tasks

- [x] `src/colors.h`: `COLOR_BLIND_BLOCK`, `COLOR_BLIND_STRIP` (the card at 22% / 34% black)
- [x] `src/types.h`: `COLOR_GAME_FILTER` (`G.C.FILTER`)
- [x] `src/util_boss.c` + `src/game_util_api.h`: `g_boss_colours[]`, `game_util_get_boss_colour()`
- [x] `src/screen/blinds.c`: `build_blind_card` rebuilt, surfaces drawn in `game_draw_blind_select`,
      state words and colours in `ui_update_blind_select`
- [x] `src/ui/ui_ids.h`: 1140 (score label) and 1220 (score glyph) added; 1010 / 1090 / 1100 / 1120
      retired
- [x] `src/graphics_api.h`, `src/draw_core.c`: the three baked panel textures removed
- [x] `tests/unit/test_blinds_builder.c`, `test_blinds_draw.c`: the new id contract, the boss
      branch, the ZSTACK shape, the surfaces' draw counts
- [x] `docs/design/specs/blind-select.md` §1/§2 rewritten (they described the pre-panel geometry)
- [x] Emulator frame measured (see Verification)

## Review pass 1 (the running build, v4200)

Five findings, all in this record's own surfaces:

1. **The chip art was a thumbnail.** 26×26 → **36×36**; it is the card's hero art and now reads
   as such (37×35 px measured on the focused card, was 27×27).
2. **The score box carried the wrong glyph.** It used the blind's own chip frame; the reference
   puts the **stake sprite** there (`get_stake_sprite(G.GAME.stake, 0.5)`). The port already
   draws that art from `chips.png` in run setup, so `TEX_CHIPS` + `g_stake_chip_tex_index[]` +
   `g_stake_colors[]` are reused at 12×12 rather than a second stake mapping being invented.
3. **The type was not readable.** 0.70–0.90 scales render 4–5 px glyphs. Every row now takes the
   **largest scale its own string allows** in its slot (`blind_fit_scale`, 6 px per glyph), with a
   0.6 floor: maximums are 1.0 (state, name, skip), 0.9 (desc, score label, reward), 1.5 (target),
   0.85 (boss lines). The target is now ~12 px tall, the name ~11 (was 8–9).
4. **No visible containers.** The card block and strip are now a *lit* and a *dark* step off the
   panel's own colour, each with a 1 px edge; the score box keeps `G.C.BLACK` with a `#5F7377`
   edge. Measured on Big at full brightness: panel `(122,110,69)`, block `(142,132,97)`,
   strip `(105,95,59)`, score `(55,66,68)`.
5. **No colour, panels too dark.** The panel is no longer one grey: it is
   `mix(blind_colour, G.C.L_BLACK, .45)`, so Small reads blue-grey, Big ochre, each boss its own
   hue, and the non-current dimming was raised from 60/45 to **75/58** — the old values turned an
   already dark panel nearly black.

## Clean pass (same review, "the renders aren't particularly clean")

The flat palette was only half of it; three things were making the screen look soft or uneven,
and all three are now pinned:

1. **Every sprite was resampled.** `ui_draw_leaf` sampled `UI_IMAGE` with LINEAR, so the chip art
   (a 17 px frame at 34) and the stake sprite (a 29 px cell at 12) were smooth blobs. `UINode`
   gained `nearest`, set by the blind card's chip, stake and tag icon. The chip is now exactly
   **2×** its frame (34), so NEAREST is crisp rather than half-pixel chunky. Measured: the chip
   carries 15 distinct colours — the sprite's own — not a gradient.
2. **The type was fitted per string.** Each row took its own scale, so the same row was a
   different size on each of the three cards. The name row now takes **one scale across the
   three**, a boss's two effect lines take **one together**, and every other row is a fixed size
   (state 0.95, score label/reward 0.8, target 1.4, skip 0.9, boss lines 0.8).
3. **Too many outlines, on fractional pixels.** The block and strip carry a colour step only —
   two outlines per card (panel, score box) instead of four — and every surface rect is snapped
   to whole pixels, so a 1 px inset can no longer rasterise 0 px on one side and 2 px on the
   other.

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] Host suites pass (`test_blinds_builder` 180 checks, `test_blinds_draw`; `make edit-gate`)
- [x] **Interaction**: `make qa-case CASES=tests/integration/cases/blinds_select_to_ingame.case`
      PASS — WARP BLINDS, an injected CROSS starts the blind (`[QA_STAGE] stage=2 (INGAME)
      prev_stage=1`). The row is still drivable after the rewrite.
- [x] **Cursor frame** (`highlighted_item` on the boss card while the Big blind is current):
      the boss panel top at y=78 vs 82 (5% lift), 756 white ring pixels around its state button
      vs 96 (text only) on the unfocused card, and its fill/label still UPCOMING — the ring
      follows the cursor, the label still says which blind will start.
- [x] `RENDER_TEST_SCREEN=1` frame, measured numerically: panels at 112/213.33/314.66, the focused
      card 5% larger (top 77 vs 82), panel colour reaching y=271 with no bottom edge, block/strip/
      score box on their rects, banner `#AE7C1B` fill + outline, orange state on Big, grey on a
      settled Small, tag token + `#666666` skip on the selectable card
- [x] Boss-as-current frame: banner `darken(#B95C96, .3)` = `129,64,105`, skull in place of the
      chip, green reroll pill in the strip (the ante lines hidden)
- [ ] Emulator/hardware look — pending (owner)
- [x] Review pass 1: rebuilt, measured, and relaunched for the owner (chip 37×35, stake sprite,
      fitted type, edged containers, tinted panels at 122,110,69 / 142,132,97 / 105,95,59)
- [x] Clean pass: chip 38×36 with 15 sprite colours (NEAREST), one name scale across the row,
      two outlines per card, whole-pixel surface rects; relaunched for the owner
- [ ] Golden re-record — deferred with the other screen work until the look is accepted; the
      landing gate's pixel stage is red for menu/title (build stamp), blinds (this change) and
      ingame (already stale from #2744)

## Context sync

- [x] Specs updated — `docs/design/specs/blind-select.md`

## Notes

- `SKIPPED` is not shown: the run records that a blind was passed, not whether it was defeated or
  skipped, and `RunState` is persisted (SAVE_VERSION). Filed as #2751 rather than guessed here.
- Goldens are skipped by the standing decision on this project; the owner's look is the gate.
- The prototype and its palette legend stay at `tools/prototype/blind-select.html` (R6).
- `boss_colour` is read for the banner only. The reference also washes the boss panel with
  `mix(BLACK, boss_colour, .8)`; the agreed design keeps all three panels on `#435356`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
