---
type: doc
status: done
area: project
tags: [options,popup]
---

# Screen: Options Popup

**Current** — Screen: Options Popup.
**Purpose:** Sub-menu — choose between Settings, Stats, Credits, or Back.
**Source:** `screen_state.current_menu = "Options Sub-Menu Modal"`
**Build approach:** `ui_create_subpage_panel()` + manual children

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu visible behind)                       │
│                                                          │
│                    ┌──────────────────────┐              │
│                    │  ┌──────────────┐   │              │
│                    │  │ ► Settings   │   │  ← focused   │
│                    │  │              │   │              │
│                    │  │   Stats      │   │              │
│                    │  │              │   │              │
│                    │  │   Credits    │   │              │
│                    │  │              │   │              │
│                    │  │   ← Back     │   │  ← orange    │
│                    │  └──────────────┘   │              │
│                    └──────────────────────┘              │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 110 | 46 | 260 | 180 | Centered, dark charcoal |
| Settings btn | 130 | 60 | 220 | 32 | userdata=200, focused |
| Stats btn | 130 | 96 | 220 | 32 | userdata=350 |
| Credits btn | 130 | 132 | 220 | 32 | userdata=250 |
| Back btn | 130 | 172 | 220 | 28 | userdata=0, orange |

---

## 2. Build

### Root
- `ui_create_subpage_panel()` — see `../../component-library.md` section 4 "Standard modal"

### Children (added to modal)
- See `../../component-library.md` section 1 "Standard action button"
- Colors: SETTINGS red (#663333), STATS red (#CC4444), CREDITS red (#CC4444), Back orange (#FF8844)

---

## 3. Input

- See `../../input-matrix.md` — no screen-specific exceptions

---

## 4. Visual styling

- See `../../component-library.md` section 2 "Standard modal panel" / section 4 "Standard backdrop"

---

## 5. Transitions

- Options popup show/hide: instant — overlay show/hide is immediate by design (animation-timing.md section 2)
- Options → Settings/Stats/Credits: **no pane slide** — the switch is the `sub_stage` write (`src/input/input_menu.c:754`), same stage as the popup, so `game_go_to_stage()`'s stage branch is not taken and nothing translates (animation-timing.md section 1)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
