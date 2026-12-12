---
type: doc
status: done
area: process
tags: [review, checklist]
---

# PSPalatro Game Review Checklist

**Current** — What to check before calling a game change done.
## Instructions
Run each screen in PPSSPP using `bash scripts/audit-screenshot.sh <screen>`.
For each item: ✅ = works, ❌ = broken/buggy, ⚠️ = partial/rough, ➖ = missing entirely.

---

## 1. BOOT / SPLASH

### 1.1 Cold boot
- [ ] PSPalatro logo card fades in
- [ ] Balatro title card animates (Ace card scales + fades)
- [ ] Splash animation plays full duration (~4.7s)
- [ ] Auto-transitions to main menu
- [ ] No visual artifacts during transition

### 1.2 Load times
- [ ] Archive loaded within 5 seconds
- [ ] Textures all load without missing-file errors
- [ ] Music starts during boot

---

## 2. MAIN MENU

### 2.1 Visual
- [ ] Balatro logo visible (not placeholder text)
- [ ] Animated background plays (card pattern)
- [ ] Buttons evenly spaced, centred
- [ ] Only one button highlighted at a time
- [ ] Highlight follows d-pad navigation (UP/DOWN wraps)
- [ ] Button colours match original Balatro
- [ ] Profile button visible at bottom-right
- [ ] Version label at bottom-left
- [ ] Splash version label readable (`<version> - Balatro v0.11`)

### 2.2 Navigation
- [ ] UP/DOWN moves between buttons
- [ ] Wrap-around from top to bottom
- [ ] CROSS activates selected button
- [ ] CONTINUE button only shown if save exists
- [ ] CONTROLS settings option works
- [ ] QUIT exits the game

### 2.3 Sub-pages
- [ ] **Run Setup** → deck selector, stake selector, Start + Back
- [ ] **Challenges** → challenge list loads, selectable
- [ ] **Collection** → categories load, items display correctly with art
- [ ] **Options** → all settings functional
- [ ] **High Scores** → scores display correctly
- [ ] **Profile** → profile data shows

---

## 3. RUN SETUP

### 3.1 Deck selection
- [ ] All 15 back decks available
- [ ] LEFT/RIGHT cycles decks
- [ ] Card preview updates
- [ ] Deck name + description shown
- [ ] Focus highlight visible on current selection

### 3.2 Stake selection
- [ ] All 8 stake chips shown (coloured circles with letters)
- [ ] Chips dim below selected stake, bright at/above
- [ ] Stake name + description shown
- [ ] Chips texture loads when archive available

### 3.3 Navigation
- [ ] UP/DOWN switches between deck zone ↔ stake zone ↔ Start ↔ Back
- [ ] LEFT/RIGHT changes selection within deck/stake
- [ ] CROSS on Start begins run (pane slide + shuffling... dealing...)
- [ ] CROSS on Back returns to main menu

---

## 4. BLIND SELECT

### 4.1 Screen layout
- [ ] Sidebar visible (consistent position with ingame)
- [ ] Ante number + round shown
- [ ] Available blinds displayed as cards
- [ ] Blind name + reward text
- [ ] Skip button visible
- [ ] Focus highlight follows UP/DOWN between blinds
- [ ] Wrap-around navigation

### 4.2 Blind cards
- [ ] All 3 blind options shown (Small, Big, Boss)
- [ ] Boss blind has skull/boss indicator
- [ ] Blind chip art renders (BlindChips.png)
- [ ] Blind reward ($ amount) shown

### 4.3 Selection
- [ ] CROSS selects blind → transitions to ingame
- [ ] Skip button works → shows tag rewards
- [ ] Tag descriptions visible
- [ ] Selecting tag skips blind correctly

---

## 5. IN-GAME (PLAYFIELD)

### 5.1 Layout
- [ ] Sidebar visible (hands, discards, money, ante, round)
- [ ] Joker zone visible at top of playfield
- [ ] Consumable zone visible (tarot/planet slots)
- [ ] Hand area centre-screen with card fan
- [ ] Bottom rail with action buttons
- [ ] Score area (chips, mult, total) visible during play

### 5.2 Joker zone
- [ ] Owned jokers render with correct card art
- [ ] Joker count label ("3/5") accurate
- [ ] Empty slots shown as outlines
- [ ] Buying joker in shop → appears here

### 5.3 Consumable zone
- [ ] Tarot/planet cards render correctly
- [ ] Count label ("1/2") accurate
- [ ] Using consumable from shop → appears here

### 5.4 Hand area
- [ ] Cards render with rank + suit visible
- [ ] Card fan spreads across available width
- [ ] Cards face up (not face-down)
- [ ] Hover/select: card lifts up
- [ ] Selected cards have gold border frame
- [ ] Hover outline visible (thicker = 3px)
- [ ] Card count shown in toolbar ("3 selected")

### 5.5 Bottom rail
- [ ] **Sort Rank** button → sorts hand by rank
- [ ] **Sort Suit** button → sorts hand by suit
- [ ] **PLAY** button → plays selected cards
- [ ] **DISCARD** button → discards selected cards
- [ ] Buttons properly sized, text readable
- [ ] Focus highlight follows d-pad LEFT/RIGHT
- [ ] Navigation wraps between sort ↔ sort ↔ play ↔ discard
- [ ] Rail is buttons only (PLAY / Rank / Suit / DISCARD) — no count readouts
- [ ] Hands and discards remaining are readable in the sidebar
- [ ] (The rail's "4H 3D" readout and its last-hand RED warning were removed in #2431 with the count nodes)

### 5.6 Play / discard flow
- [ ] Cards animate up when played
- [ ] Scoring numbers appear (chips, mult, xmult)
- [ ] Score total transitions smoothly
- [ ] Played hand name shown (e.g. "Flush")
- [ ] Cash out screen after winning a blind
- [ ] Game over on 0 hands
- [ ] Score floaters limited, timed properly
- [ ] Blind progress bar fills / drains correctly

### 5.7 Sidebar (consistent across phases)
- [ ] Sidebar same position in blind select ↔ ingame ↔ shop
- [ ] Stat tiles (hands, discards, money) at same Y
- [ ] Ante + round shown
- [ ] Money updates in real time

---

## 6. SHOP

### 6.1 Layout (per #215 fix)
- [ ] **Row 1**: 2 sale items at top
- [ ] **Row 2**: 2 booster packs (left) + voucher (right)
- [ ] **Buttons**: Reroll + Next Round centred at bottom
- [ ] Sidebar shows shop sign animation (flashes "SHOP")
- [ ] Owned joker/consumable zones visible at very top

### 6.2 Items
- [ ] Sale items show correct card art (tile system)
- [ ] Price tags visible (dollar amounts)
- [ ] Booster packs show pack art + prices
- [ ] Voucher shows art + price
- [ ] Sold-out items not shown

### 6.3 Navigation
- [ ] d-pad moves between shop items
- [ ] Reroll → Next Round navigation works
- [ ] Buy button (R-trigger) works for items
- [ ] Buy & Use (L-trigger) works for tarot/planet/spectral
- [ ] Booster buy → opens booster pack screen
- [ ] Voucher buy → applies voucher effect

### 6.4 Booster open
- [ ] Cards spread face-down
- [ ] Choose 1 (or 2 for Mega)
- [ ] Card flips on selection
- [ ] Item added to collection/consumables

---

## 7. SCORING / COMBAT

### 7.1 Score display
- [ ] Base chips shown before scoring
- [ ] Chip value adds up with joker triggers
- [ ] Mult value adds up with joker triggers
- [ ] XMult multiplies final mult
- [ ] Total = chips × mult
- [ ] Score number transitions animated (count-up)
- [ ] Hand name shown (e.g. "Four of a Kind")

### 7.2 Joker effects
- [ ] Jokers trigger in correct order
- [ ] +Chips, +Mult, XMult all calculate
- [ ] Joker card shows activation (pulse/glow)
- [ ] Sell joker in shop works

### 7.3 End of round
- [ ] Cash out screen shows reward
- [ ] Interest calculated + displayed
- [ ] Money total updated
- [ ] Next Round transitions to shop or blind select
- [ ] Game Over screen shows stats (ante, round, score, money, best hand)
- [ ] You Win screen for completing ante 8

---

## 8. SPECIAL FEATURES

### 8.1 Pause menu
- [ ] Opens on START/ESC
- [ ] Overlay backdrop visible
- [ ] Continue, Restart, Main Menu, Exit Game all functional
- [ ] Focus highlight on current option

### 8.2 Run Info
- [ ] Opens during gameplay
- [ ] Shows poker hand levels
- [ ] Run summary (ante, round, money, score)
- [ ] Close button functional

### 8.3 Collection
- [ ] Category tabs (Jokers, Tarots, Planets, Decks)
- [ ] Items show correct art
- [ ] Discovery counter shown
- [ ] Detail view on selection
- [ ] Back/close buttons work

### 8.4 Settings
- [ ] All options functional
- [ ] Changes save + persist
- [ ] Back button returns to menu

---

## 9. PERFORMANCE

### 9.1 Frame rate
- [ ] Menu: stable 60fps
- [ ] Blind select: stable 60fps
- [ ] Ingame: stable 60fps (with ~8 cards + jokers)
- [ ] Shop: stable 60fps
- [ ] Scoring animation: no frame drops
- [ ] Booster open: stable 60fps

### 9.2 Memory
- [ ] No gradual memory increase over 30+ rounds
- [ ] No crash on deck viewing with 100+ items discovered
- [ ] No crash on extended play session (ante 8+)

---

## 10. EDGE CASES

### 10.1 Empty states
- [ ] Collection with 0/150 items discovered
- [ ] Joker zone with 0 jokers
- [ ] Consumable zone with 0 items
- [ ] Shop with 0 items available
- [ ] No save data → no CONTINUE button

### 10.2 Boundary states
- [ ] 5 jokers owned (max slots)
- [ ] 2 consumables owned (max slots)
- [ ] Lucky/steel/glass/mult/bonus/wild/stone enhancements
- [ ] Foil/holographic/polychrome editions
- [ ] Red/blue/gold seals
- [ ] Negative jokers (extra slot)

### 10.3 Input
- [ ] Rapid d-pad input doesn't skip selections
- [ ] CROSS + R-trigger don't conflict
- [ ] No phantom inputs after transition
- [ ] CIRCLE works as back/cancel consistently

---

## Scoring

Count: ✅ = 1, ❌ = 0, ⚠️ = 0.5, ➖ = 0

**Score: 0 / {total}**

Target: 90%+ = release quality, 75%+ = beta, 50%+ = alpha

## See Also

- [[docs/feature-parity|Feature Parity]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/project/WORKFLOWS|Workflows]]
