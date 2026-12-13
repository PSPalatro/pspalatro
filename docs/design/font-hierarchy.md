---
type: doc
status: done
area: project
tags: [font,hierarchy]
---

# Font Hierarchy — PSP-latro

**Current** — Type scale and which font each label uses.
**Source:** Balatro JSON font_size values mapped to game fonts

---

## 1. Available fonts

| Role | Filename | Base size | Uses | When to use |
|------|----------|-----------|------|-------------|
| `FONT_ROLE_SMALL` | `font_6x11.fnt` | 6×11px | Sub-labels, tooltips, secondary info | font_size ≤7 |
| `FONT_ROLE_BODY` | `font_6x11.fnt` | 6×11px | Most UI text, buttons, labels | font_size 8-14 |
| `FONT_ROLE_LARGE` | `font_22px.fnt` | 22px | Score numbers, modal titles, hand names | text_size 1.0f+ |
| `FONT_ROLE_TITLE` | `font_33px.fnt` | 33px | "BALATRO" logo, "GAME OVER" | text_size 1.2f+ |

**Note:** SMALL and BODY currently share the same font file (`font_6x11.fnt`). The difference is semantic — both render the same glyphs.

---

## 2. Font size mapping

The JSON specifies `font_size` values (6-22). These are mapped to the game's `text_size` parameter:

| JSON font_size | Role | text_size parameter | Usage examples |
|:--------------:|------|:------------------:|----------------|
| 6 | `BODY` | `0.5f` | "Score at least", "Hands" label, ante labels, boss modifier text |
| 7 | `BODY` | `0.6f` | "Round score" label, price tags, reward text, "Run Info" |
| 8 | `BODY` | `0.65f` | Blind panel titles, "Skip Blind" text, "Options" button, separator "or" |
| 9 | `BODY` | `0.75f` | Button labels (Select, Reroll, Next Round line), SHOP subtitle |
| 11 | `BODY` | `0.85f` | Round score value, target score number, blind name |
| 12 | `BODY` | `0.9f` | Round score value (bold variant) |
| 13 | `BODY` | `1.0f` | Chips value, Mult value (in pill display) |
| 14 | `BODY` | `1.1f` | Money amount ($4, $10) |
| 22 | `LARGE` | `1.0f` | SHOP marquee text (largest non-title element) |

---

## 3. Text size by UI element class

| Element | text_size | Font role |
|---------|:---------:|-----------|
| **Main title** (BALATRO, GAME OVER) | 1.2f | `TITLE` (33px) |
| **Score values** (round score, chips, mult) | 0.85-1.0f | `BODY` |
| **Money values** ($4, $10, $5 reroll) | 1.1f | `BODY` |
| **Button labels** (PLAY, Select, Reroll) | 0.75f | `BODY` |
| **Sub-labels** (Round score, Hands, Score at least) | 0.5-0.6f | `BODY` |
| **Price tags** ($5, $3, $4, $10 on items) | 0.6f | `BODY` |
| **Blind titles** (Small Blind, The Goad) | 0.7f | `BODY` |
| **Status text** (Upcoming, Reward: $$$+) | 0.55-0.65f | `BODY` |
| **Debuff / modifier text** | 0.5f | `BODY` |
| **Progress percentages** (40%, 10/20) | 0.7f | `BODY` |
| **Tab labels** (Game, Video, Graphics, Audio) | 0.7f | `BODY` |
| **Version / footer text** | 0.5f | `BODY` |

---

## 4. Text colors by function

| Function | Color constant | Hex | Brightness |
|----------|---------------|-----|:----------:|
| Primary text | `COLOR_WHITE` | `#FFFFFF` | Max |
| Gold/accent | `COLOR_GAME_GOLD` | `#F3C828` | High |
| Money value | `COLOR_MONEY_YELLOW` | `#F3C828` | High |
| Chips value | `COLOR_CHIPS_BLUE` | `#8BE9FD` | High |
| Mult value | `COLOR_MULT_PINK` | `#FF79C6` | High |
| Target score | `COLOR_TARGET_RED` | `#F24444` | High |
| Dim label | `COLOR_TEXT_DIM` | `#A0A0A0` | Medium |
| Disabled text | `COLOR_DISABLED` | `#5D6265` | Low |
| Title text | `COLOR_WHITE` | `#FFFFFF` | Max |

---

## 5. Agent notes

- Use `g_font_slots[FONT_ROLE_BODY]` for all text_size values 0.5-1.1f
- Use `g_font_slots[FONT_ROLE_TITLE]` for 1.2f+ title text
- Use `g_font_slots[FONT_ROLE_LARGE]` for SHOP marquee (1.0f) and score numbers
- The `text_size` parameter is a scale multiplier on the base font
- Text rendering functions: `graphics_draw_text()`, `graphics_draw_text_center()`, `graphics_draw_text_center_with_shadow()`
- All text colors must use named `COLOR_*` constants (style guide rule #1)

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
