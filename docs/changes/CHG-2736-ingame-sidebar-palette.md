---
type: doc
status: done
area: project
tags: [chg, sidebar, palette, assets]
---

# CHG-2736-ingame-sidebar-palette

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The in-game sidebar was baked from **two palettes at once**. `sidebar_bg.png` had been moved to
`sidebar.md` §6.3's sampled teal (`SIDEBAR_FILL #2C3536`, bands `#1A2123`) by #2528, but every
element that sits on it still came from the component library's greys:

| asset | before | after |
|---|---|---|
| `tile_*`, `btn_run_info`, `btn_options` | `(35,38,41)` `DARK_PANEL` | `(43,54,53)` `SIDEBAR_FIELD` |
| `score_value_box_62x17` | `(42,46,51)` `MID_PANEL` | `(43,54,53)` |
| `sidebar_score_panel_127x20` | `(42,46,51)` | `(46,51,56)` `SIDEBAR_PILL` |
| `sidebar_chips_mult_127x35` | `(31,35,38)` — the **shop's** `#1F2326` | `(26,33,35)` `SIDEBAR_BAND` |
| borders / right edge | `LIGHT_PANEL #3A3E43` grey | `SIDEBAR_FRAME #3A4E51` |

**Why it mattered on hardware, not in a PNG viewer.** These are `4444` textures. `DARK_PANEL
#232629` quantises to `(34,34,34)`, which is exactly what the band behind it (`#1A2123`)
quantises to — so on the PSP the value fields had *no* contrast against the band they sit in,
and the panel lost the second visible level §6.3 says it should have. `SIDEBAR_FIELD` lands one
level above the band (`51` against `34`).

The asset gates could not see it: `check-textures`, `check-asset-geometry` and the carray
byte-identity check all passed, because every PNG matched its generator. The generator carried
the disagreement — exactly the trap `sidebar.md` §4 records ("only the baked art was regenerated
against it").

## Approach

- Add `SIDEBAR_FIELD`, `SIDEBAR_PILL`, `SIDEBAR_FRAME` to `tools/generate_ui_assets.py`, beside
  the existing `SIDEBAR_FILL`/`SIDEBAR_BAND` (all §6.3 values).
- Point the six sidebar element generators at them instead of `DARK_TEAL`/`MID_TEAL`/
  `LIGHT_TEAL`/`SHOP_CONTAINER_BG`.
- `make regen-ui-assets`. No layout, rect, UV or draw-call change.

## Tasks

- [x] Add the three §6.3 fills and switch the six element generators
- [x] Regenerate the 20 UI PNGs and the 28 carrays; `check-textures` byte-identical
- [x] Update `sidebar.md` §4 (the table and the §6.3 note) and `component-library.md`
      (the palette line and the sidebar-panel entry were stale in two more places: `#232629`
      bg, `#111111` border, "126×272" authored width)
- [x] Emulator check: the sidebar diff is confined to the element regions
- [x] Second pass after the hardware look: the tile accent (the chips blue baked onto every
      value field) and the last two grey rims (chips pill border, pillar `X`) moved to the frame
      colour; regenerated and checked again
- [ ] Hardware look
- [ ] Goldens — **not re-recorded**, by the standing decision; the in-run screens move again

## Verification

`make regen-ui-assets` → dominant per file (`make check-textures`: all 20 match):

```text
sidebar_bg.png                  (26,33,35)   band fill, unchanged
sidebar_chips_mult_127x35.png   (26,33,35)   was the shop's (31,35,38)
sidebar_score_panel_127x20.png  (46,51,56)
score_value_box_62x17.png       (43,54,53)
tile_* / btn_*                  (43,54,53)   was (35,38,41)
```

Emulator, in-game dump, sidebar x0-96 vs the committed golden: mean |Δ| 3.61, 14.8 % of pixels
over 8. The changed pixels sit on the element rects — zone 4's two nav buttons (x8–40, y176–240),
the zone-3 bar (y112–130) and the zone-1/2 header fields — not on the bands or the panel fill.
That is the repair, not a layout shift.

**Goldens are not re-recorded.** The standing decision stands; every in-run screen moves again,
and that debt is already recorded in #2585 / `CHG-2585-golden-refresh`.

### Second pass (hardware look)

The first pass left three things that still read as "not repaired" on the device:

| leftover | was | now |
|---|---|---|
| top accent on every value tile | `ACCENT_TEAL` — the chips blue at alpha 200, baked as decoration | `SIDEBAR_FRAME`, a subtle teal highlight |
| chips pill border | `LIGHT_TEAL #3A3E43` grey | `SIDEBAR_FRAME` |
| pillar `X` strokes | `LIGHT_TEAL #3A3E43` grey | `SIDEBAR_FRAME` |

Regenerated; `check-textures` byte-identical again. The mult pill keeps its `#643c3c` border
(the spec names it), and the blue/red pill fills are accents, not surfaces.

## Context sync

- [x] Yes — updated the two design documents the palette lives in:
  - [x] `docs/design/specs/sidebar.md` §4 (hexes, sources, and the #2736 note)
  - [x] `docs/design/component-library.md` (palette usage line, sidebar-panel section)

## Notes

- The zone-3 bar was the worst offender: it was baked from the **shop's** container colour
  (`SHOP_CONTAINER_BG #1F2326`), so the sidebar borrowed chrome from a screen it is not.
- The top accent on the value tiles was `ACCENT_TEAL` — the chips pill colour at alpha 200 —
  baked onto every tile as decoration. The second pass made it the frame colour: a pill's accent
  belongs to the pill, and a blue stripe across a teal value field reads as art, not chrome.
- Architectural follow-up, not in this ticket: the sidebar is still a baked 100×272 texture plus
  absolute-position text nodes (`sidebar.md` Appendix A). Rebuilding it from §6.2's bands with the
  component library's containers and elements is the menu-style solution; tracked as #2737.

## See Also

- [[docs/design/specs/sidebar|Sidebar spec]]
- [[docs/design/component-library|Component library]]
- [[HOME|Back to Home]]
