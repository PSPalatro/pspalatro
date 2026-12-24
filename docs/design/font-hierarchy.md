---
type: doc
status: done
area: project
tags: [font,hierarchy]
---

# Font Hierarchy — PSPalatro

**Current** — Runtime TTF type scale and which font face each label uses.
**Source:** `m6x11plus.ttf` inside `game.love`, rasterised at boot with stb_truetype (#2951).

---

## 1. Source font and faces

The game loads one TTF from the archive: `resources/fonts/m6x11plus.ttf`
(64-unit-grid pixel font, 16px design grid). At boot `game_init_draw_load_fonts()`
rasterises five native-pixel 1-bit atlases into ABGR4444 textures and draws them
1:1 with `GU_NEAREST`:

| Face | Rasterisation | Coverage | Used for |
|------|---------------|----------|----------|
| 8px | cutoff 96 | ASCII 32–126 | `TINY` |
| 11px | cutoff 144 | full mapped cmap (222 glyphs, Latin-1 / Extended-A) | `SMALL`, `BODY`, `MED` |
| 16px | native (no threshold) | ASCII 32–126 | `LARGE` at small sizes (selected by quantisation) |
| 21px | cutoff 144 | full mapped cmap (222 glyphs) | `LARGE` |
| 32px | native (no threshold) | ASCII 32–126 | `TITLE` |

The 16px and 32px faces are pixel-perfect (the 64-unit grid maps exactly to
pixels); the other sizes are thresholded because the font has no intermediate
grid.

## 2. Roles and quantisation

`graphics_draw_text(font, text, x, y, size, color)` still accepts the historical
`text_size` multipliers, but it no longer scales bitmaps. It multiplies the
role's base size by `size`, picks the nearest loaded native face, and draws that
face at 1:1. `graphics_get_text_advance()` and `graphics_get_text_height()` use
the same picked face, so layout measurement matches what is drawn.

| Role | Base px | Typical `text_size` → picked face |
|------|--------:|-----------------------------------|
| `FONT_ROLE_TINY` | 8 | any ≤ 1.0 → 8px |
| `FONT_ROLE_SMALL` / `BODY` / `MED` | 11 | 0.5–0.85 → 8px; 0.9–1.2 → 11px; 2.0 → 21px |
| `FONT_ROLE_LARGE` | 21 | 0.5–0.6 → 11px; 0.65–0.85 → 16px; 0.9–1.2 → 21px; 1.4 → 32px |
| `FONT_ROLE_TITLE` | 32 | 1.0 → 32px |

No fractional glyph scaling exists. New UI text should use a role and a size that
lands on the intended face (8 / 11 / 16 / 21 / 32 px); do not add new arbitrary
fractional sizes.

## 3. Text colours

| Function | Color constant | Hex |
|----------|---------------|-----|
| Primary text | `COLOR_WHITE` | `#FFFFFF` |
| Gold/accent | `COLOR_GAME_GOLD` | `#F3C828` |
| Money value | `COLOR_MONEY_YELLOW` | `#F3C828` |
| Chips value | `COLOR_CHIPS_BLUE` | `#8BE9FD` |
| Mult value | `COLOR_MULT_PINK` | `#FF79C6` |
| Target score | `COLOR_TARGET_RED` | `#F24444` |
| Dim label | `COLOR_TEXT_DIM` | `#A0A0A0` |
| Disabled text | `COLOR_DISABLED` | `#5D6265` |

## 4. Missing glyphs and centring

- The TTF has no glyphs for em dash, ellipsis, arrows, `›`, or smart quotes.
  The renderer maps them to ASCII (`—`→`-`, `…`→`...`, `←`→`<`, `→`/`›`→`>`,
  quotes→`'`/`"`); any other missing codepoint renders `?`. Never rely on the
  old BMFont blank-gap behaviour.
- All centre variants (`center`, `center_with_shadow`, formatted centre
  variants) use the same picked-face vertical midpoint (`graphics_text_center_top`),
  so shadowed/formatted labels no longer drift relative to plain centred labels.
- There is no BMFont fallback: `game.love` is required to boot, and the TTF is
  loaded from that archive. A missing archive fails at `archive_open` before
  fonts are requested.

## 5. Agent notes

- Use `g_font_slots[FONT_ROLE_*]` as before; roles map to the faces above.
- `text_size` is a request, not a bitmap scale; pick values that quantise to the
  face you want (see §2).
- Text rendering functions: `graphics_draw_text()`, `graphics_draw_text_center()`,
  `graphics_draw_text_center_with_shadow()`, `graphics_draw_text_effects()`.
- Research and measurements: [`docs/research/small-text-rendering.md`](../research/small-text-rendering.md).

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
