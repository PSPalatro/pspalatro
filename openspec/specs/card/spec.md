# Card Rendering

## Two Backends

### Atlas (primary — PSP gameplay)
- Entry: `draw_card()` → `card_get_draw_rect()` → `game_draw_card()` → `card_draw_overlays()`
- Texture: 8BitDeck split at 498px into 2 textures (low=ranks 0-6, high=ranks 7-12)
- Cell: 71×93px source, rendered at 34×46px (48% downscale)
- UV: `u = 1 + rank * 71`, `v = 1 + suit * 93`
- 4 layers: enhancement base → face art → edition overlay → white flash
- Post-render overlays: selected gold border, debuffed red tint

### Procedural (fallback — host tests + tree UI)
- Entry: `ui_draw_card()` / `ui_card()` UINode
- No texture dependency — draws with solid quads and text
- 8 layers: bg → edition border → rank text → suit letter → seal dot → enhancement badge → selected → debuff

## DrawObject

Every renderable entity has a DrawObject:
- `x, y` — screen position
- `initial_x/y, final_x/y` — animation start/end
- `alpha, angle, scale` — opacity, rotation, size
- `white_factor` — debuff/reveal flash
- `draw_spring` — SpringState for hover/select pop animation

## Card Sizes

- `CARD_WIDTH=34, CARD_HEIGHT=46` — rendered screen size
- `TEXTURE_CARD_WIDTH=71, TEXTURE_CARD_HEIGHT=93` — source texture cell size

---
Last generated: 2026-07-18
