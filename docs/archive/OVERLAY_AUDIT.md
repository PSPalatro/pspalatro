---
type: doc
status: deprecated
area: ui
tags: [overlay, audit, historical]
---

# Overlay Audit — Backdrop State, Layer Assignment & Entry Animation

**Historical** — Overlay backdrop, layer assignment and entry-animation audit. Dated record (2026-09-06); it reads as what was found then, not as guidance now.
**Date:** 2026-07-16
**Issue:** #165 — Asset generation pipeline & standardized UI component patterns
**Status:** Complete (animation deferred to follow-up)

---

## Summary

All 11 overlays have been audited for:
- Backdrop presence (semi-transparent dark layer behind content)
- Layer assignment consistency (using `OVERLAY_LAYER_*` constants)
- Entry animation (fade-in via `anim_alpha`)

## Audit Table

| # | Overlay | File | Backdrop? | Layer | Modal Layer | Entry animation | Notes |
|---|---------|------|-----------|-------|-------------|-----------------|-------|
| 1 | **Booster Open** | `src/screen/booster.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | Fixed by #165 — was bare VBOX with no backdrop |
| 2 | **Run Info** | `src/screen/runinfo.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | Fixed by #165 — was bare VBOX with no backdrop |
| 3 | **Deck Info** | `src/draw_deck_info.c` | ✅ | N/A (direct draw) | N/A | ❌ None (instant) | Fixed by #165 — backdrop quad added before content |
| 4 | **Pause** | `src/screen/pause.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | Updated by #165 — was `0xAA000000` at layer 10 |
| 5 | **End Game** | `src/screen/endgame.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | Updated by #165 — was layer 5 |
| 6 | **Settings** | `src/ui/ui_settings.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | ScreenDef. Fixed by #165 — was layer 5 |
| 7 | **High Scores** | `src/ui/ui_high_scores.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | ScreenDef. Fixed by #165 — was `0xCC111111` at layer 5 |
| 8 | **Challenges** | `src/ui/ui_challenges.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | ScreenDef. Fixed by #165 — was `0xCC111111` at layer 5 |
| 9 | **Cash Out** | `src/ui/ui_cashout.c` | ✅ | `OVERLAY_LAYER_BACKDROP` (10) | `OVERLAY_LAYER_MODAL` (11) | ❌ None (instant) | ScreenDef. Fixed by #165 — was fully opaque `0xFF0E1C22` |
| 10 | **Collection** | `src/ui/ui.c` | ✅ | `OVERLAY_LAYER_BACKDROP` via builder | N/A | ❌ None (instant) | Already had backdrop (#165 uses same pattern) |
| 11 | **Profile** | `src/ui/ui.c` | ✅ | `OVERLAY_LAYER_BACKDROP` via builder | `OVERLAY_LAYER_MODAL` | ❌ None (instant) | Already had backdrop (#165 uses same pattern) |

## Backdrop Colour

All overlays now use `OVERLAY_BACKDROP_COLOR` (`0x88000000` — dark, ~53% opacity).

Before #165, the colours were:
- Pause: `0xAA000000` (~67% opacity)
- Endgame: `0x88000000` (~53%)
- Profile/Collection: `0x88080410` (~53%, tinted)
- Collection detail: `0xCC111111` (~80%)
- High Scores/Challenges: `0xCC111111` (~80%)
- Settings: `0x88000000` (~53%)
- Cash Out: **`0xFF0E1C22`** (fully opaque — no transparency!)
- Booster/RunInfo/DeckInfo: **no backdrop**

All now standardised to `0x88000000`.

## Entry Animation

**All overlays currently appear instantly (no fade-in).**

**UPDATE 2026-09-06 (#1255): the paragraph below is stale — `ui_anim_update(1.0f/60.0f)` is now called from 15+ draw sites (`draw_ui.c:13,19`, `screen/menu.c:309`, `screen/shop.c:820,933`, `screen/pause.c:120`, `screen/blinds.c:869`, `screen/ingame.c:818`, `screen/endgame.c:287`, `screen/credits.c:78`, `screen/runinfo.c:217`, `ui_settings.c:707`, `ui_high_scores.c:196`, `stats.c:687`), so entry animations advance. Original text kept for history:**

The animation system supports `anim_alpha` for fade-in (see `ui.c:hide_overlay_draw` and `ui_show_overlay` layout call), but it requires `ui_anim_update()` to be called from the main menu draw loop. Current `game_draw_menu()` does not call `ui_anim_update()`, so spring animations on overlay alpha never advance.

Fix tracked in follow-up issue: **Enable overlay entry animation via ui_anim_update()** (see #165 completion notes).

## Layer Architecture

```
Layer 1-4:     Game content (playfield, hand, jokers, consumables, bottom rail)
Layer 5-9:     Reserved for future game-layer content
Layer 10:      OVERLAY_LAYER_BACKDROP — semi-transparent dark quad
Layer 11:      OVERLAY_LAYER_MODAL — modal panel body
Layer 12:      OVERLAY_LAYER_CONTENT — interactive elements inside modal
Layer 20+:     Debug overlay, always on top
```

## Builder Pattern

All new overlays should follow this pattern (from `ui_overlay_builder()`):

```c
struct UINode *ui_overlay_builder(void)
{
    // 1. ZSTACK root at full screen
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    root->expand_w = true;
    root->expand_h = true;

    // 2. Backdrop — semi-transparent dark quad
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    bd->expand_w = true;
    bd->expand_h = true;
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    ui_add_child(root, bd);

    return root;
}
```

Callers add content nodes at `OVERLAY_LAYER_MODAL` (11) and `OVERLAY_LAYER_CONTENT` (12), then call `ui_layout()` and `ui_sort_layer_walk()` on the root.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
