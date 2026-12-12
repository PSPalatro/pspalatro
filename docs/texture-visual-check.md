---
type: doc
status: done
area: graphics
tags: [texture, graphics]
---

# Texture Mapping — Visual Verification Checklist

**Current** — The checklist for visually verifying a texture change.
Run PPSSPP and navigate to each screen below. Verify the textures render with the correct visual content.

---

## 1. Run Setup — Deck Back Preview

**Navigate:** Main Menu → PLAY → Run Setup screen

The large card preview in the deck carousel should show the correct deck back:

| Deck | Expected Visual | Tex Coord | Row Col | Verdict |
|------|----------------|-----------|---------|---------|
| Red Deck | Red card back | (1,1) | Row 1, Col 0 | ✅ |
| Blue Deck | Blue card back | (1,191) | Row 3, Col 0 | ✅ |
| Yellow Deck | Yellow/gold back | (72,191) | Row 3, Col 1 | ✅ |
| Green Deck | Green card back | (143,191) | Row 3, Col 2 | ✅ |
| Black Deck | Black/dark back | (214,191) | Row 3, Col 3 | ✅ |
| Magic Deck | Purple card back | (285,191) | Row 3, Col 4 | ✅ |
| Nebula Deck | Space/nebula back | (356,191) | Row 3, Col 5 | ✅ |
| Ghost Deck | Ethereal/translucent | (427,191) | Row 3, Col 6 | ✅ |
| Abandoned Deck | Desaturated/grey | (1,286) | Row 4, Col 0 | ✅ |
| Checkered Deck | Checkered pattern | (72,286) | Row 4, Col 1 | ✅ |
| Zodiac Deck | Star/zodiac pattern | (143,286) | Row 4, Col 2 | ✅ |
| Painted Deck | Colourful/paint back | (214,286) | Row 4, Col 3 | ✅ |
| Anaglyph Deck | Red/blue 3D | (285,286) | Row 4, Col 4 | 🔒 locked |
| Plasma Deck | Blue/cyan plasma | (1,381) | Row 5, Col 0 | 🔒 locked |
| Erratic Deck | Random/chaotic | (72,381) | Row 5, Col 1 | 🔒 locked |

**Check:** Press LEFT/RIGHT on the deck carousel. Each deck should show a unique card back artwork from `Enhancers.png`. None should show the magenta/black checkerboard (`TEX_GEN_MISSING` fallback).

**Note:** Only 12 decks are reachable on a fresh save — indices 12-14 (Anaglyph, Plasma, Erratic) are locked until stakes are cleared (thresholds: 0/3/7).

---

## 2. Run Setup — Stake Chip

**Navigate:** Run Setup screen → press DOWN to focus stake carousel → press LEFT/RIGHT

The chip icon beside the stake name shows the current stake's chip from `chips.png`:

| Stake | Expected Chip Colour | Tex Coord | Verdict |
|-------|---------------------|-----------|---------|
| White Chip | White chip with "W" | `g_chips_tex_coords[0]` (0,0) | ☐ |
| Red Chip | Red chip with "R" | `g_chips_tex_coords[1]` (29,0) | ☐ |
| Green Chip | Green chip with "G" | `g_chips_tex_coords[2]` (58,0) | ☐ |
| Blue Chip | Blue chip with "B" | `g_chips_tex_coords[3]` (87,0) | ☐ |
| Black Chip | Black chip with "K" | `g_chips_tex_coords[4]` (116,0) | ☐ |
| Purple Chip | Purple chip with "P" | `g_chips_tex_coords[5]` (0,29) | ☐ |
| Orange Chip | Orange chip with "O" | `g_chips_tex_coords[6]` (29,29) | ☐ |
| Gold Chip | Gold chip with "G" | `g_chips_tex_coords[7]` (58,29) | ☐ |

**Non-linear mapping check:** Scroll to Blue Stake then Black Stake. The chip graphic swaps between them (blue chip shows on Black Stake, black chip on Blue Stake) but the chip **colour tint** corrects it so they look right. This is intentional.

---

## 3. Main Menu — Generated Textures

**Navigate:** Main Menu

| Texture | Location | Expected Visual | Verdict |
|---------|----------|----------------|---------|
| `TEX_GEN_SOCIAL_X` | Bottom-right | X/Twitter icon (16×16) | ☐ |
| `TEX_GEN_LANG_GLOBE` | Bottom-right | Globe icon (16×16) | ☐ |
| `TEX_GEN_B_BUTTON` | Bottom-right | Red circle B-button | ☐ |

---

## 4. Blinds Select — Blind Chips

**Navigate:** Start a run → Blind select screen

| Blind Type | Expected Chip | Tex Coord | Verdict |
|-----------|--------------|-----------|---------|
| Small Blind | White/grey animated chip scrolling horizontally | `g_blind_chips_tex_coords[0]` row 0 | ☐ |
| Big Blind | Red/orange animated chip | `g_blind_chips_tex_coords[1]` row 1 | ☐ |
| Boss Blind | Purple/black animated chip | `g_blind_chips_tex_coords[2]` row 2 | ☐ |

**Check:** Each blind type shows a different coloured chip animation scrolling across.

---

## 5. Blind Skip Tags

**Navigate:** Blind select screen → press CIRCLE to skip → tag reward icons appear

Tags render from `tags.png` (6×5 grid of 34×34 cells):

| Tag Position | Grid Cell | Verdict |
|-------------|-----------|---------|
| First tag (top-left) | `g_tags_tex_coords[0]` (0,0) | ☐ |
| Second tag | `g_tags_tex_coords[1]` (34,0) | ☐ |
| ... | `g_tags_tex_coords[i]` formula | ☐ |

**Check:** No tags show magenta/black checkerboard. Each has distinct icon art.

---

## 6. In-Game — Card Faces

**Navigate:** Start a run → deal hand

| Card | Expected Back/Front | Texture | Verdict |
|------|--------------------|---------|---------|
| Card face (any) | Playing card rank+suit artwork | `TEX_8BIT_DECK_LOW` (ranks 0-6) / `TEX_8BIT_DECK_HIGH` (ranks 7-12) | ☐ |
| Card back (when selected) | Red/orange card back pattern | `TEX_ENHANCERS` deck back area | ☐ |

**Check:** All 52 cards show correct faces. No garbled pixels at the 512px swizzle boundary.

---

## 7. In-Game — Joker Icons

**Navigate:** During a round with jokers → look at owned joker row

Jokers render from the 8 atlas tiles (`Jokers_0_0` through `Jokers_1_3`):

| Joker | Expected Art | Atlas cell | Verdict |
|-------|---------------|-----------|---------|
| Greedy Joker (ID 0) | Purple joker face | `Jokers_0_0` tile, cell (1,1) | ☐ |
| Jolly Joker (ID 1) | Smiling joker | cell (1+1*71, 1) | ☐ |
| Blue Joker (ID 5) | Blue joker face | cell (1+5*71, 1) | ☐ |

**Check:** Joker icons are crisp, no swapped art, no checkerboard fallback. Grid formula `1 + (col % 7) * 71, 1 + (row % 5) * 95` produces correct cells.

---

## 8. Fallback Detection

Anywhere you see a **magenta/black checkerboard** pattern, a texture failed to load.

| Potential Failure | Likely Cause |
|------------------|-------------|
| Deck preview shows checkerboard | `Enhancers.png` not in archive or load failed |
| Stake chip shows checkerboard | `chips.png` not in archive |
| Card face shows checkerboard | `8BitDeck.png` not in archive or split failed |
| Joker icon shows checkerboard | Atlas tile not found in carray registry |
| Button shows checkerboard | Generated PNG not deployed to game directory |

---

## Quick Reference: Atlas Cell Layouts

```
Enhancers.png (TEX_ENHANCERS)       chips.png (TEX_CHIPS)
┌────┬────┬────┬────┬────┬────┬────┐  ┌────┬────┬────┬────┐
│ RD │ BL │ YL │ GN │ BK │ MG │ NB │  │ W  │ R  │ G  │ B  │  ← row 0
│(1) │(72)│(143)│(214)│(285)│(356)│(427)│ │(0) │(29)│(58)│(87)│
├────┼────┼────┼────┼────┼────┼────┤  ├────┼────┼────┼────┤
│ GH │ AB │ CK │ ZD │ PT │ AG │ PL │  │ P  │ O  │ G  │    │  ← row 1 (29)
│(1) │(72)│(143)│(214)│(285)│(356)│(427)│ │(0) │(29)│(58)│    │
│ 96 │ 96 │ 96 │ 96 │ 96 │ 96 │ 96 │  └────┴────┴────┴────┘
├────┼────┼────┼────┼────┼────┼────┤
│ ER │    │    │    │    │    │    │
│(1) │    │    │    │    │    │    │
│ 191│    │    │    │    │    │    │
└────┴────┴────┴────┴────┴────┴────┘

8BitDeck Low (ranks 0-6)           8BitDeck High (ranks 7-12)
┌──┬──┬──┬──┬──┬──┬──┐             ┌──┬──┬──┬──┬──┬──┐
│A │2 │3 │4 │5 │6 │7 │             │8 │9 │10│J │Q │K │
└──┴──┴──┴──┴──┴──┴──┘             └──┴──┴──┴──┴──┴──┘
```

**Legend:** RD=Red Deck, BL=Blue, YL=Yellow, GN=Green, BK=Black, MG=Magic, NB=Nebula, GH=Ghost, AB=Abandoned, CK=Checkered, ZD=Zodiac, PT=Painted, AG=Anaglyph, PL=Plasma, ER=Erratic. W/R/G/B/P/O/Gold = chip colours.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
