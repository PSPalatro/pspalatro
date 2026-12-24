---
type: doc
status: done
area: design
tags: [wireframe]
---

# Wireframes — for design approval

**Current** — every wireframe, with its approval status. A row marked **agreed** is a target the
build follows; **for approval** is not. These are design artefacts, not implementation — nothing in
`src/` follows a row that is still for approval. Open the HTML files in a browser; each is a 480×272
screen drawn at 1–3× and **self-contained by default**. The one declared exception is
`collections-d1.html`, which loads its generated data (`tools/prototype/collections-data.js`) and
game-derived sprite sheets (`tools/prototype/assets/`); keep those alongside it or regenerate the
data with `tools/prototype/gen-collections-data.py`. Any future artefact that needs an external file
must name that dependency in its table row here.

| file | shows | status |
|---|---|---|
| [sidebar.html](sidebar.html) | the sidebar alone, numbered 1–31, with the sampled palette | **agreed** |
| [sidebar-phases.html](sidebar-phases.html) | the sidebar in blind select, in game, shop and cash-out | **agreed** |
| [ingame-layout.html](ingame-layout.html) | the in-game play area's four bands (header, scored row, hand, rail) with a per-phase editor and a JSON export | **agreed** |
| [panel-by-phase.html](panel-by-phase.html) | the four permanent regions and the panel's contents in each phase, numbered 53–68 | **for approval** |
| [shop-overlay.html](shop-overlay.html) | the shop **applied inside a screen** — sidebar, owned row and deck stay visible around it | **for approval** |
| [menu.html](menu.html) | the main menu in four button-row variants — **D agreed**: title-width tray, square profile, compact language | **agreed** |
| [runinfo-d1.html](runinfo-d1.html) | the run info page — labelled columns, alternating bands, a scroll bar for the 10-row window, and Close focused on entry | **agreed** |
| [deck-preview-d1.html](deck-preview-d1.html) | the deck preview — four suit rows ordered A→2, 30×40 cards with real art, a header carrying the total and per-suit counts | **for approval** |
| [collections-d1.html](collections-d1.html) | the collection hub, the twelve category pages and the detail overlay — fanned rows, tags grid, blind pinwall, compact panels and tooltips; declared exception: loads `tools/prototype/collections-data.js` + `tools/prototype/assets/` | **agreed** |

**Citing it.** The change that follows an artefact names it on an `Artefact:` line in its issue
(or a comment):

```
Artefact: sidebar-phases.html
```

`scripts/verify-design-artefact.sh --issue <n>` reads that line and fails unless the row says
**agreed**; a citation it cannot find or confirm is a failure, not a skip. The check exists because
the felt build (#2688) shipped a texture whose hardware defect (#2691) was found afterwards, while
the prototype arrived with the bug report.

## What is settled

- Sidebar `4,0,100,272`; four bands 77 / 20 / 58 / 92; inset 8 px; bands keep their rects in every phase.
- The screen has **four permanent regions**: sidebar, owned row (`108,4,368,70`), panel (`112,82,300,190`),
  deck (`420,82,56,190`). The panel's rect is **derived**, not chosen.
- **32 owns the border; 47 owns the contents.** The border is on three sides — no bottom rule.
- **Zones are trays, not slots**: row → zone → card. A zone carries the shadow; cards do not.
- The **shop is an overlay on the panel**, not a panel of its own.
- The **border takes the colour of the top slot's occupant** — a blind tints it, the shop sign paints it red,
  an empty slot leaves it neutral.

## The overlay is reused, not repeated

The shop is a **component applied within a screen**, not a screen of its own. `shop-overlay.html` shows
it applied: the sidebar takes its shop variant, the owned row and the deck stay where they are, and the
shop fills the panel's rect. Any screen whose panel holds a shop uses this same drawing.

That is why the earlier standalone shop panel (`shop-panel.html`) was **deleted rather than kept as
superseded**. Two drawings of one design is how the two drift: the panel version showed the shop as the
whole bottom of the screen, the overlay shows it inside the panel, and keeping both invites the older
rects to be copied into code.

## What needs your eye

1. **Blind select**: 32 invisible, three blind panels 1:1:1 with a 4 px gap.
2. **In game**: 32 invisible; **table (53)** holds the player's cards, **dock (54)** holds the action bar —
   or the remaining hand once a hand is played. Never both at once.
3. **Owned row**: 60 invisible, split 5 : 2 into 65 (jokers) and 66 (consumables), each a shadow tray.
4. **Shop**: row 1 = buttons 1 : shelf 3; row 2 = voucher : boosters 2 : 2.
5. **Deck (61)**: a card-sized placeholder, not a filled column.
6. **Main menu** (`menu.html`, **agreed**): **D** — a 220 px grey tray under the logo, PLAY/COLLECTION
   62×36, OPTIONS/EXIT 38×24, a 40×40 profile square and an 80×28 language card; no social icons.
   The logo is drawn `220×143`; the spec's `160×104` is stale and corrected with this landing.

## Colours

Every colour is now sampled. The last four — card face, booster pack, table, zone shadow — were invented
in the first pass and are now taken from the reference's own tables: `G.C.SET.Joker` (`#424E54`),
`G.C.BOOSTER` (`#646EB7`), `G.C.BACKGROUND.C` (`#374244`) and `G.C.UI.TRANSPARENT_DARK` (`#22222222`).
Nothing in the drawings is a guess any more.

## Authority and reproducibility

The approved drawings above are hand-authored and authoritative. The draft generator for
#2532 (PR #2544) was closed without merging: it did not reproduce these approved drawings
and is not part of the current prototyping process. Throwaway variants live in `tools/prototype/`;
if wireframe generation is revisited, it should start from the current approved set.
