---
type: doc
status: done
area: project
tags: [_template]
---

# Screen: [Name]

**Current** — The template a new screen spec starts from.
**Purpose:** What this screen does for the player.
**Source:** Original Balatro JSON — `screen_state.current_menu`
**Build approach:** `ScreenDef` / `manual_tree` / `hybrid`
**Generation approach:** 
- **Background:** `baked` / `runtime` / `hybrid`
- **Panels/containers:** `baked` / `runtime` / `hybrid`
- **Text labels:** `runtime` (always)
- **Buttons:** `runtime` (dynamic focus) — or `hybrid` if static bg + dynamic overlay
- **Overlays:** `runtime` / `baked`
- **CRT overlay:** `baked` (always, from `crt_overlay.png`)

See `../../component-library.md` for generation definitions.

---

## 1. Layout

```
ASCII layout — 480x272 canvas, approximate positions.
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|

---

## 2. Build

### Root node
- **Type:** `ui_vbox` / `ui_zstack` (choose based on layout)
- **Properties:** `expand_w=true`, `expand_h=true`

### Elements (ordered by layer/z-index)

#### [Element ID]
- **Type:** `IMAGE` / `BUTTON` / `LABEL` / `VBOX` / `HBOX`
- **Texture:** `TEX_*` (if IMAGE)
- **Position:** `{x, y, w, h}` or `{halign, valign, min_w, min_h}`
- **Color:** `COLOR_*` constant
- **Text:** `"..."` + `text_size`
- **Focus:** `border=1`, `focus_scale=1.05`
- **Nav links:** `nav_left`, `nav_right`, `nav_up`, `nav_down`

---

## 3. Input

| Button | Action |
|--------|--------|

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | — |
| **Panel/overlay** | — |
| **CRT overlay** | Yes/No |
| **Vignette** | Yes/No |

### Colors

| Role | Constant | Hex |
|------|----------|-----|

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|

---

## 7. Runtime overlay coordinates

Text/buttons on top of baked textures must use ABSOLUTE positioning (x, y, w, h) — NOT VBOX/HBOX layout — to guarantee alignment with the baked zone coordinates. Each dynamic element must specify its exact pixel position.

```yaml
# Format for each runtime overlay node:
- element: "SELECT button"
  type: BUTTON
  zone: 1
  pos: [x, y, w, h]     # Must match SVG zone coordinates exactly
  text: "SELECT"
  text_size: 0.85f
  color: COLOR_WHITE
```

## 8. Agent notes

- Which files to modify
- What helpers to use (`ui_create_subpage_*`, `anim_to`, etc.)
- Edge cases to handle
- All runtime overlays use absolute positioning (never VBOX stacking) when a baked texture is the background
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
