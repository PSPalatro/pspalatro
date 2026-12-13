# CHG-1775-sidebar-widget-margins

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Sidebar widgets touched or crossed the sidebar borders on every screen: the mult pill ended exactly at the 122 edge, the score value box ran 2px past it, and the Run Info/Options labels burst their 28px button boxes ("Options" wrapped mid-word). A host rect-containment probe reports zero violations — all rects are *declared* inside; the breaches are drawn content (text, art, overhang) exceeding rects, so only rendered pixels show this class.

## Change — v2 resize (replaces the v1 shift below)

The v1 shift read as edge-touching and the 0.85 labels as mush — correct
call, redone as a true resize:

- Pills are 44-wide nodes now (was 50): chips 8-52, pillar 54-64, mult
  66-110 — 8px margins both sides. The 52px art stretches to the node rect
  (draw_sidebar_widget_overlays draws at node size), a 15% squish invisible
  on a rounded pill. Overlays 505/506 + off_x follow; values re-centred
  (chips x=20, mult x=78, X x=56).
- Buttons re-generated at 36px (was 28): `btn_*_36x43.png` via
  tools/generate_ui_assets.py, manifest + sidebar table + draw_gameplay keys
  renamed; old 28px PNGs removed. Labels back to 1.0 in 32-wide boxes
  (x=6, centred on the 36-wide buttons).
- Score glyph 88-96, value 96-120 (2px inside the old breach).

## Change — v1 shift (superseded, kept for the record)

- Pill row shifted left 4: chips 8-58 → 4-54, mult 68-118 → 64-114 (pillar stays 54-64) — symmetric 4px margins. Overlays 505/506 + off_x follow; chips/mult values and X re-centred.
- Score glyph 90-98 → 84-92, score value 100-124 → 92-116 — clears the edge.
- Run/Info/Opt/ions labels 1.0 → 0.85 (TINY) — fit the 28px button art.

Shared across blinds/ingame/shop/cashout (same ud branches; shop takes the in_run=false numbers).

## Verification

- `test_sidebar`: PASS; host probe: 0 escapes.
- Goldens re-recorded: ingame, blinds, shop, cashout (all show the sidebar).
- `golden-test` on all four: match true, PASS within tolerance.
- tip frames reviewed at 3x: pills clear both edges with margin, Run/Info/Opt/ions fit their boxes, score value inside.
