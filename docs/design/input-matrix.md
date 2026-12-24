---
type: doc
status: done
area: project
tags: [input,matrix]
---

# Input Mapping Matrix — PSPalatro

**Current** — Button mapping per screen.
**Purpose:** Cross-reference of every input action across all screens.

**PSP button reference:** CROSS=A, CIRCLE=B, TRIANGLE=Y, SQUARE=X, START, SELECT, L/R triggers, L/R shoulder, d-pad

---

## 1. Standard buttons (consistent across all screens)

| Button | Action |
|--------|--------|
| **UP/DOWN** | Navigate vertical lists |
| **LEFT/RIGHT** | Navigate horizontal lists, carousels |
| **CROSS/A** | Confirm / Select / Activate |
| **CIRCLE/B** | Back / Cancel / Close overlay |
| **START** | Pause / Options overlay |
| **SELECT** | Run Info overlay |

---

## 2. Per-screen input table

| Screen | L-trigger | R-trigger | TRIANGLE/Y | SQUARE/X | START | SELECT |
|--------|-----------|-----------|------------|----------|-------|--------|
| **Splash** | — | — | — | — | — | — |
| **Main Menu** | — | — | — | — | Options | — |
| **Options Popup** | — | — | — | — | — | — |
| **Settings** | — | Next tab (RB) | — | — | — | — |
| | Prev tab (LB) | — | — | — | — | — |
| **Run Config** | — | — | — | — | — | — |
| **Stats** | — | — | — | — | — | — |
| **Collection Menu** | — | — | — | — | Options | — |
| **Joker Grid** | Prev page (LB) | Next page (RB) | — | — | — | — |
| **Blind Select** | — | — | — | — | Options | Run Info |
| **In-Game** | Peek deck | — | Discard | — | Options/Pause | Run Info |
| **Shop** | Peek deck | Buy+Use consumable | Next Round | — | Options | Run Info |
| **Booster Open** | — | Select focused card | Skip | — | — | — |
| **Cash Out** | — | — | — | — | Options | Run Info |
| **Game Over** | — | — | — | — | — | — |

---

## 3. Per-screen d-pad navigation

| Screen | UP/DOWN | LEFT/RIGHT | Wrap |
|--------|---------|------------|:----:|
| **Main Menu** | — | Navigate button row | ✅ |
| **Options Popup** | Navigate vertical list | — | ✅ |
| **Settings** | Navigate form controls | Adjust carousel/slider | ✅ |
| **Run Config** | Section: deck↔stake↔seeded↔buttons | Adjust carousel value | ✅ |
| **Stats** | — (all visible) | — | — |
| **Collection Menu** | Navigate button grid | — | ✅ |
| **Joker Grid** | Row navigation | Column navigation | ✅ |
| **Blind Select** | UP from tag returns to blind | Switch between 3 blinds; LEFT from Skip Blind focuses the awarded tag, RIGHT returns to Skip Blind | ✅ |
| **In-Game** | On cards: toggle selection | Move focus across hand | ✅ |
| | On rail: UP returns to hand; DOWN from hand enters Play Hand | Play Hand → Rank → Suit → Discard → Deck; LEFT reverses inside the rail (Discard → Suit → Rank → Play Hand, then sidebar) | |
| | On deck: UP enters collected tags; DOWN returns to deck | In tag zone: LEFT/RIGHT cycles collected tags | ✅ |
| **Shop** | Zones: items↔boosters↔voucher↔nav | Move within shelf row | ✅ |
| **Booster Open** | — | Move between cards | ✅ |
| **Cash Out** | — | — | — |
| **Game Over** | Navigate New Run / Main Menu | — | ✅ |

---

## 4. Override notes

| Screen | Exception | Reason |
|--------|-----------|--------|
| **Splash** | CROSS skips to menu | Standard — skips animation |
| **Blind Select** | CROSS = Select blind (focused column); CROSS on the awarded-tag icon only inspects (no skip) | Primary action |
| **In-Game** | UP on the focused deck enters the collected-tag zone when tags are held | Tags are inspectable; the one in-game display sits above the deck (`#2964`) |
| **In-Game** | CROSS on card = play hand (not activate) | Only when cards selected |
| **In-Game** | CROSS on Rank/Suit = sort the hand (`sort_hand_value` / `sort_hand_suit`), not a mode toggle (#2744) | Two separate sort actions, as in the reference |
| **In-Game** | CIRCLE = deselect last card (not back) | Only when cards selected |
| **Booster Open** | CROSS = select card (not R-trigger) | R-trigger is alternate |
| **Settings** | LB/RB = prev/next tab (not L/R trigger) | Standard tab navigation |
| **Joker Grid** | LB/RB = prev/next page | Standard grid navigation |

---

## 5. Agent notes

- Back/Cancel (CIRCLE) must work from EVERY sub-page and overlay
- START and SELECT should work from EVERY gameplay screen (in-game, shop, blind select)
- L-trigger + Peek Deck is the only screen where LEFT vs L-trigger differ
- Navigate → Activate is the standard pattern: d-pad to select, CROSS to confirm
- Disabled buttons (grey) should still show focus highlight but not activate
- All horizontal navigation should wrap by default (except carousels at max/min)

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
