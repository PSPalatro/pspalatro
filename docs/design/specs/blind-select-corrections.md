---
type: doc
status: done
area: project
tags: [blind,select,corrections]
---

# Blind Select — Spec Corrections from Reference Image

**Current** — Corrections to blind-select.md, read from the reference image.
> Corrections identified by comparing `blind-select.md` against the Balatro reference image. Values marked with `†` differ from the existing spec and should be treated as the corrected source of truth.

> **The `Border color` row's small-blind value changed after this doc was written.**
> It read `#0055D4`; #1905 (merged `4bba4258`) changed that stroke to `#3E4346`, the
> `SHOP_CONTAINER_BORDER` token in `component-library.md:35` that big and boss already
> used. The `Title bg` row is untouched and still per-tier by design — #1949 confirmed
> against the reference that the three title backgrounds are *meant* to differ, so the
> small blind's blue pill is correct artwork, not an asymmetry to fix.

## Per-Tier Styling — Corrected

| Property | Small Blind (Active) | Big Blind (Upcoming) | Boss Blind (Upcoming) |
|----------|---------------------|---------------------|----------------------|
| **State** | `active_focused` | `upcoming_disabled` | `upcoming_disabled` |
| **Border color** | `#3E4346` (grey)† | `#3E4346` (grey) | `#53335B` (purple) |
| **Background** | `#232629` | `#1A1A1A` | `#1A1A1A` |
| **Title bg** | `#0055D4` darker royal blue† | `#423812` (dim yellow) | `#2A2D30` neutral |
| **Title text** | "Small Blind" `#FFFFFF` | "Big Blind" muted gold/brown† | Boss name `#FFFFFF` |
| **SELECT btn** | `#F08A00` bright orange† thick white border | **Present** when highlighted† (muted) | **Present** when highlighted† (muted) |
| **SELECT visibility** | Always visible (current blind) | Visible when highlighted | Visible when highlighted |
| **SKIP btn bg** | `#D2232A` red active | `#2D1D1E` dark grey container† | Not present |
| **SKIP btn text** | "Skip Blind" in white | "Skip Blind" in muted grey† | — |
| **Objectives bg** | `#111111` | `#141414` | `#141414` |
| **Target text** | 300, `#F24444` red | 450, `#782F2F` dim red | 600, `#782F2F` dim red |
| **Reward text** | Reward: `#F3C828` gold | Reward: `#7E6E2F` dim gold | Reward: `#7E6E2F` dim gold |
| **Debuff text** | — | — | "All Spade cards are debuffed" `#5D6265` |
| **Ante modifier** | — | — | See tags table below |
| **Tag description** | Tag type + reward line† | Tag type + reward line† | — |

## Button Specification — Corrected

### SELECT button

| Property | Active (Small) | Highlighted (Big/Boss) |
|----------|---------------|------------------------|
| **Background** | Bright orange `#F08A00`† | Muted variant of tier |
| **Focus border** | Thick white outer border† | Thin white if focused |
| **Visibility** | Always visible (current blind) | Visible when highlighted |
| **Text** | "SELECT" | "SELECT" |
| **Font size** | 0.85f | 0.85f |

### SKIP button (Small + Big only)

| Property | Active (Small) | Upcoming (Big) |
|----------|---------------|----------------|
| **Background** | `#D2232A` red | Dark grey container `#2D1D1E`† |
| **Text** | "Skip Blind" in white† | "Skip Blind" in muted grey `#5D6265`† |
| **Visibility** | Visible when current | Visible when current |
| **Font size** | 0.8f | 0.8f |

## Baked vs Runtime — Corrected Split

| Element | Baked in texture | Runtime C node | Notes |
|---------|-----------------|----------------|-------|
| Card body background | **Yes** | No | Per-tier color |
| Upper container outline | **Yes** | No | x=4,y=6, 92×145 |
| SELECT button background | **Partially**† | `no_fill=true` | Button bg shape is baked; runtime only draws border + text |
| Title capsule background | **Yes** | No | y=36-52 colored rect |
| Scorebox black fill | **Yes** | No | y=112-149 |
| "Score at least" | **Yes** | No | Static text in baked PNG |
| "Reward:" | **Yes** | No | Static text in baked PNG |
| Lower container outline | **Yes** | No | For skip section |
| SELECT text | No | **Yes** | Runtime UI_BUTTON with `no_fill=true` |
| Blind name | No | **Yes** | Zone 2 label |
| Chip art animation | No | **Yes** | Zone 3 runtime IMAGE |
| Score value "300" | No | **Yes** | Zone 4 chips target |
| Reward "$" value | No | **Yes** | Zone 4 reward label |
| "or" separator | No | **Yes** | Between scorebox and skip |
| SKIP button text | No | **Yes** | "Skip Blind" text on baked bg† |
| Tag icon | No | **Yes** | Zone 5 runtime IMAGE |
| Boss debuff text | No | **Yes** | Below card on boss only |

## Runtime Overlay Coords — Verified

From image comparison, these match:

```
Zone 1 (SELECT text):      x=8,  y=10,  w=84, h=20
Zone 2 (blind name):       x=8,  y=36,  w=84, h=16
Zone 3 (chip art):         x=25, y=60,  w=50, h=34
Zone 4 (Scorebox):         x=8,  y=112, w=84, h=37
  Score value:             x=75, y=118, w=16, h=12
  Reward $:                x=42, y=136, w=30, h=10
"or" label:                x=40, y=155, w=20, h=10
Zone 5 (Skip text):        x=28, y=169, w=60, h=22
Tag icon:                  x=78, y=176, w=8,  h=8
Skip reward:               x=28, y=192, w=60, h=12
```

## Code Changes Needed

1. **SKIP button text**: `"SKIP"` → `"Skip Blind"` (blinds.c:494)
2. **Big blind SKIP**: muted grey text `#5D6265` + `no_fill=true` (container bg is baked)
3. **SELECT per-tier**: Already corrected to orange; verify white focus border renders
4. **Button `no_fill`**: Verify SELECT/SKIP use `no_fill=true` in baked mode (already done)

---

*Generated 2026-07-21 from reference image comparison.*
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
