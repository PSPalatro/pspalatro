---
type: doc
status: done
area: project
tags: [tags]
---

# Tags — Specification

**Current** — Tags — Specification.
**Purpose:** Defines all 24 Tags, their effects, trigger contexts, ante restrictions, unlock requirements, stack behavior, and implementation status against the Balatro wiki.

**Source:** `src/tag.c`, `src/tag_data.c`, `src/game_types.h`, `src/game_shop.c`, `src/events_actions.c`, `src/events_actions_blind_booster.c`, `src/screen/blinds.c`
**Wiki reference:** https://balatrowiki.org/w/Tags

---

## 1. Tag Basics

- **24 tags** total
- **15 available in Ante 1** (9 restricted to Ante 2+)
- **Equal probability** — all eligible tags have the same weight
- **No avoidance** — same tag can repeat within a run
- **FIFO stack** — oldest tag triggers first
- **Trigger dispatch** — tags fire at specific game events (shop enter, boss defeat, round end, immediate on skip)
- **5 tags** have hidden unlock requirements (gated by discoveries)

---

## 2. Enum & Types

### TagType (`src/game_types.h:556-580`)

```c
#define TAG_TYPE_UNCOMMON          0
#define TAG_TYPE_RARE              1
#define TAG_TYPE_NEGATIVE          2
#define TAG_TYPE_FOIL              3
#define TAG_TYPE_HOLO              4
#define TAG_TYPE_POLYCHROME        5
#define TAG_TYPE_INVESTMENT        6
#define TAG_TYPE_VOUCHER           7
#define TAG_TYPE_BOSS              8
#define TAG_TYPE_STANDARD          9
#define TAG_TYPE_CHARM            10
#define TAG_TYPE_METEOR           11
#define TAG_TYPE_BUFFOON          12
#define TAG_TYPE_HANDY            13
#define TAG_TYPE_GARBAGE          14
#define TAG_TYPE_ETHEREAL         15
#define TAG_TYPE_COUPON           16
#define TAG_TYPE_DOUBLE           17
#define TAG_TYPE_JUGGLE           18
#define TAG_TYPE_D6               19
#define TAG_TYPE_TOP_UP           20
#define TAG_TYPE_SKIP             21
#define TAG_TYPE_ORBITAL          22
#define TAG_TYPE_ECONOMY          23
#define TAG_TYPE_COUNT            24
```

### TagTrigger (`src/game_types.h:582-592`)

```c
#define TAG_TRIGGER_IMMEDIATE      0  // fires right after skip
#define TAG_TRIGGER_NEW_BLIND      1  // fires on entering blind select
#define TAG_TRIGGER_EVAL           2  // fires at cashout (boss defeat)
#define TAG_TRIGGER_SHOP_JOKER_C   3  // creates a shop joker (type override)
#define TAG_TRIGGER_SHOP_JOKER_E   4  // modifies shop joker edition
#define TAG_TRIGGER_SHOP_START     5
#define TAG_TRIGGER_SHOP_FINAL     6
#define TAG_TRIGGER_VOUCHER_ADD    7
#define TAG_TRIGGER_ROUND_START    8
#define TAG_TRIGGER_TAG_ADD        9  // Double Tag
```

---

## 3. Data Structures (`src/game_types.h:594-612`)

### TagConfig (registry table, one per type)

```c
struct TagConfig {
    const char *name;
    int trigger;        // TAG_TRIGGER_*
    int min_ante;       // 0 = available from ante 1
    int value;          // param for effect (booster pack type, edition, rarity, dollars, hand size)
};
```

### Tag (per-instance in player queue)

```c
struct Tag {
    uint8_t type;
    bool triggered;
    uint8_t orbital_hand;     // for TAG_TYPE_ORBITAL
    uint8_t booster_type;     // for booster pack tags
};
```

### TagState (run-level state)

```c
struct TagState {
    struct Tag tags[8];       // tag queue (max 8)
    uint8_t tag_count;
    uint8_t blind_tags[3];    // tag assigned to each blind slot (small/big/boss)
};
```

---

## 4. Ante 1 Restrictions

These **9 tags** cannot appear in Ante 1 (enforced via `g_tag_configs[].min_ante == 2`):

| Tag | Restriction |
|-----|-------------|
| Negative Tag | Ante 2+ |
| Standard Tag | Ante 2+ |
| Meteor Tag | Ante 2+ |
| Buffoon Tag | Ante 2+ |
| Handy Tag | Ante 2+ |
| Garbage Tag | Ante 2+ |
| Ethereal Tag | Ante 2+ |
| Top-up Tag | Ante 2+ |
| Orbital Tag | Ante 2+ |

---

## 5. Tags with Unlock Requirements

These **5 tags** are gated behind discoveries:

| Tag | Unlock Condition |
|-----|-----------------|
| Rare Tag | Must have discovered **Blueprint** |
| Foil Tag | Must have discovered **Foil edition** |
| Holographic Tag | Must have discovered **Holographic edition** |
| Polychrome Tag | Must have discovered **Polychrome edition** |
| Negative Tag | Must have discovered **Negative edition** |

*Note: Unlock gating is currently unimplemented — all tags are always available (see Gaps below).*

---

## 6. Full Tag Table

| Tag Name | Effect | Trigger | Ante Restriction | Unlock |
|----------|--------|---------|-----------------|--------|
| Boss Tag | Rerolls the Boss Blind | Immediate | None | None |
| Buffoon Tag | Gives a free Mega Buffoon Pack | Immediate | Ante 2+ | None |
| Charm Tag | Gives a free Mega Arcana Pack | Immediate | None | None |
| Coupon Tag | Initial cards and booster packs in next shop are free | Next Shop | None | None |
| D6 Tag | Rerolls in next shop start at $0 | Next Shop | None | None |
| Double Tag | Gives a copy of the next selected Tag (Double Tag excluded) | On Next Tag | None | None |
| Economy Tag | Doubles your money (Max of $40) | Immediate | None | None |
| Ethereal Tag | Gives a free Spectral Pack | Immediate | Ante 2+ | None |
| Foil Tag | Next base edition shop Joker is free and becomes Foil | Next Shop | None | Foil edition discovered |
| Garbage Tag | Gives $1 per unused discard this run | End of Round | Ante 2+ | None |
| Handy Tag | Gives $1 per played hand this run | End of Round | Ante 2+ | None |
| Holographic Tag | Next base edition shop Joker is free and becomes Holographic | Next Shop | None | Holographic edition discovered |
| Investment Tag | Gain $25 after defeating the next Boss Blind | On Boss Defeat | None | None |
| Juggle Tag | +3 hand size next round | Immediate | None | None |
| Meteor Tag | Gives a free Mega Celestial Pack | Immediate | Ante 2+ | None |
| Negative Tag | Next base edition shop Joker is free and becomes Negative | Next Shop | Ante 2+ | Negative edition discovered |
| Orbital Tag | Upgrade [poker hand] by 3 levels | Immediate | Ante 2+ | None |
| Polychrome Tag | Next base edition shop Joker is free and becomes Polychrome | Next Shop | None | Polychrome edition discovered |
| Rare Tag | Shop has a free Rare Joker | Next Shop | None | Blueprint discovered |
| Speed Tag | Gives $5 per skipped Blind this run | End of Round | None | None |
| Standard Tag | Gives a free Mega Standard Pack | Immediate | Ante 2+ | None |
| Top-up Tag | Create up to 2 Common Jokers (Must have room) | Immediate | Ante 2+ | None |
| Uncommon Tag | Shop has a free Uncommon Joker | Next Shop | None | None |
| Voucher Tag | Adds one Voucher to the next shop | Next Shop | None | None |

---

## 7. Configuration Table (`src/tag_data.c`)

Indexed by `TAG_TYPE_*` enum value:

```c
const struct TagConfig g_tag_configs[TAG_TYPE_COUNT] = {
    [TAG_TYPE_UNCOMMON]   = { "Uncommon Tag",    TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_UNCOMMON },
    [TAG_TYPE_RARE]       = { "Rare Tag",        TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_RARE },
    [TAG_TYPE_NEGATIVE]   = { "Negative Tag",    TAG_TRIGGER_SHOP_JOKER_E, 2, CARD_EDITION_NEGATIVE },
    [TAG_TYPE_FOIL]       = { "Foil Tag",        TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_FOIL },
    [TAG_TYPE_HOLO]       = { "Holographic Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_HOLOGRAPHIC },
    [TAG_TYPE_POLYCHROME] = { "Polychrome Tag",  TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_POLYCHROME },
    [TAG_TYPE_INVESTMENT] = { "Investment Tag",  TAG_TRIGGER_EVAL,         0, 25 },
    [TAG_TYPE_VOUCHER]    = { "Voucher Tag",     TAG_TRIGGER_VOUCHER_ADD,  0, 0 },
    [TAG_TYPE_BOSS]       = { "Boss Tag",        TAG_TRIGGER_NEW_BLIND,    0, 0 },
    [TAG_TYPE_STANDARD]   = { "Standard Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_STANDARD },
    [TAG_TYPE_CHARM]      = { "Charm Tag",       TAG_TRIGGER_NEW_BLIND,    0, BOOSTER_PACK_TYPE_ARCANA },
    [TAG_TYPE_METEOR]     = { "Meteor Tag",      TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_CELESTIAL },
    [TAG_TYPE_BUFFOON]    = { "Buffoon Tag",     TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_BUFFOON },
    [TAG_TYPE_HANDY]      = { "Handy Tag",       TAG_TRIGGER_EVAL,         2, 0 },
    [TAG_TYPE_GARBAGE]    = { "Garbage Tag",     TAG_TRIGGER_EVAL,         2, 0 },
    [TAG_TYPE_ETHEREAL]   = { "Ethereal Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_SPECTRAL },
    [TAG_TYPE_COUPON]     = { "Coupon Tag",      TAG_TRIGGER_SHOP_FINAL,   0, 0 },
    [TAG_TYPE_DOUBLE]     = { "Double Tag",      TAG_TRIGGER_TAG_ADD,      0, 0 },
    [TAG_TYPE_JUGGLE]     = { "Juggle Tag",      TAG_TRIGGER_ROUND_START,  0, 3 },
    [TAG_TYPE_D6]         = { "D6 Tag",          TAG_TRIGGER_SHOP_START,   0, 0 },
    [TAG_TYPE_TOP_UP]     = { "Top-up Tag",      TAG_TRIGGER_IMMEDIATE,    2, 2 },
    [TAG_TYPE_SKIP]       = { "Skip Tag",        TAG_TRIGGER_IMMEDIATE,    0, 0 },
    [TAG_TYPE_ORBITAL]    = { "Orbital Tag",     TAG_TRIGGER_IMMEDIATE,    2, 1 },
    [TAG_TYPE_ECONOMY]    = { "Economy Tag",     TAG_TRIGGER_IMMEDIATE,    0, 0 },
};
```

---

## 8. Tag Stack Behavior

- Tags are **acquired in order** when skipping blinds
- Stack is **FIFO**: oldest tag triggers first
- **UI display**: newest tag on top of the stack
- **Double Tag** duplicates the next tag to trigger (not itself, and not if the incoming tag is also Double Tag)
- **Tags persist** until triggered — can carry across multiple rounds
- **Maximum queue size**: 8 tags (`TagState.tags[8]`)
- **Compaction**: triggered tags are removed from the queue after each `tag_process_trigger()` call

### Double Tag flow (`tag_add_tag()` in `src/tag.c:38-63`)

```
1. Scan queue for untriggered Double Tag
2. If found and incoming tag is not TAG_TYPE_DOUBLE:
   a. Mark Double Tag as triggered
   b. Add original tag x2 to queue (original + duplicate)
   c. Return
3. If no Double Tag: normal add (single copy)
```

### Compaction (`tag_process_trigger()` in `src/tag.c:218-224`)

After processing all matching triggers, the queue is compacted:
```
write = 0
for each tag:
    if !triggered → copy to write position, write++
tag_count = write
```

---

## 9. Hook Points (Where Tags Fire)

### 9a. Skip Acquisition (`automated_event_skip_blind()` in `events_actions_blind_booster.c:205-239`)

Called when player selects "Skip Blind" on a small, big, or boss blind.

```
1. Pay skip reward ($3 small, $4 big)
2. g_game_state.run.skips++
3. tag_get_blind_tag(blind_idx) → get tag for this blind slot
4. tag_add_tag(bt) → add to player queue
5. tag_process_trigger(TAG_TRIGGER_IMMEDIATE)
   → Economy (double cash), Top-up (common jokers), Orbital (+3 level), Skip ($5/skip)
6. Throwback joker update
```

### 9b. New Blind / Blind Select (`game_go_to_next_blind()` in `game.c`)

`tag_assign_blind_tags()` is called at `game.c:682` and `game.c:691` when entering blind select (after booster pack handling).

Tags with `TAG_TRIGGER_NEW_BLIND` (Standard, Charm, Meteor, Buffoon, Ethereal, Boss) are processed in `game_go_to_next_blind()` — they set `tag_booster_pending` flags to open a booster pack on the next blind entry.

### 9c. Cashout / End of Round (`events_actions.c:620-636`)

`tag_process_trigger(TAG_TRIGGER_EVAL)` fires at the `END_ROUND` stage of the cashout coroutine.

Affected tags:
- **Handy Tag**: `cash_out_value += current_hands`
- **Garbage Tag**: `cash_out_value += current_discards`
- **Investment Tag**: `cash_out_value += 25` (only if boss blind)
- **Skip Tag (Speed Tag)**: `wealth += 5 * skips`

### 9d. Shop Entry (`game_shop.c:555-605`)

Called from `game_shop_enter()` when entering the shop screen.

Triggers processed on first entry only (when `init == true`):

| Trigger | Tags | Line |
|---------|------|------|
| `TAG_TRIGGER_SHOP_START` | D6 (free reroll) | 565 |
| `TAG_TRIGGER_VOUCHER_ADD` | Voucher (extra slot) | 568 |
| `TAG_TRIGGER_ROUND_START` | Juggle (+3 hand size) | 571 |
| `TAG_TRIGGER_SHOP_JOKER_C` | Uncommon, Rare (free joker with rarity) | 582-586 |
| `TAG_TRIGGER_SHOP_JOKER_E` | Foil, Holographic, Polychrome, Negative (free edition joker) | 593-597 |

### 9e. Shop Final

`TAG_TRIGGER_SHOP_FINAL` — **Coupon Tag**: sets `coupon_active = true` (initial cards and boosters are free). Applied in the shop item pricing path.

### 9f. Tag Add

`TAG_TRIGGER_TAG_ADD` — **Double Tag**: duplicating logic handled in `tag_add_tag()` via queue scan.

### 9g. Deck-start tags (`game_state.c:354-363`)

- **Zodiac Deck** (back 10): starts with 3 Voucher Tags
- **Anaglyph Deck** (back 12): starts with 1 Double Tag

---

## 10. Generation Algorithm

File: `src/tag.c` — `tag_assign_blind_tags()`

**Flow:**

```
for each of 3 blind slots (small, big, boss):
    attempts = 0
    loop:
        type = rand(0, TAG_TYPE_COUNT - 1)
        attempts++
    while g_tag_configs[type].min_ante > current_ante AND attempts < 100
    blind_tags[slot] = type
```

- Tags are picked **independently** per slot (can repeat across slots)
- Uses `game_util_rand()` for uniform distribution
- Falls back after 100 failed attempts (should never happen with proper ante filtering)
- **No unlock gating** currently implemented (see Gap 1)

---

## 11. Deck Integration

| Deck | Tag Interaction | Code |
|------|----------------|------|
| **Zodiac Deck** (back 10) | Starts run with 3 Voucher Tags | `game_state.c:356-357` |
| **Anaglyph Deck** (back 12) | Starts run with 1 Double Tag | `game_state.c:362-363` |

---

## 12. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| All 24 tag names | ✓ Match wiki |
| All trigger contexts | ✓ Implemented per trigger enum |
| All ante restrictions | ✓ `min_ante` field in `g_tag_configs` |
| FIFO stack behavior | ✓ `tag_process_trigger()` iterates in order |
| Double Tag duplication | ✓ Correctly excludes self-duplication |
| Compaction after trigger | ✓ Removes triggered tags post-process |
| Queue size limit (8) | ✓ `TagState.tags[8]` with count check |
| Zodiac/Anaglyph deck integration | ✓ Hardcoded `tag_add_tag()` calls |
| Speedup / cashout integration | ✓ `TAG_TRIGGER_EVAL` in cashout coroutine |
| Shop triggers (joker creation, edition) | ✓ `game_shop.c` tag scans |

### ❌ Gaps (not yet implemented)

#### Gap 1: Unlock gating not implemented

**Evidence:** `tag_assign_blind_tags()` picks from all 24 tags equally (filtered only by `min_ante`). There is no check for discovery unlocks.

**Fix required:** Before assigning a tag to a blind slot, check the discovery state:
- `TAG_TYPE_RARE` → check `g_game_state.collection.discovered_blueprint`
- `TAG_TYPE_FOIL` → check `g_game_state.collection.discovered_foil`
- `TAG_TYPE_HOLO` → check `g_game_state.collection.discovered_holographic`
- `TAG_TYPE_POLYCHROME` → check `g_game_state.collection.discovered_polychrome`
- `TAG_TYPE_NEGATIVE` → check `g_game_state.collection.discovered_negative`

Add retry logic (similar to `min_ante` loop) if a tag is locked.

#### Gap 2: Boss Tag triggers in wrong context

**Evidence:** `g_tag_configs[TAG_TYPE_BOSS]` has `trigger = TAG_TRIGGER_NEW_BLIND`, but Boss Tag should reroll the boss *immediately* on skip (before entering the next blind). Currently it only fires when the player enters the blind select screen for the *next* round — the Boss Tag should reroll the boss that *follows* the skipped blind.

**Fix:** Move Boss Tag to `TAG_TRIGGER_IMMEDIATE` and have it reroll the current boss before advancing. Or keep `TAG_TRIGGER_NEW_BLIND` but fire on the blind select after the skip, modifying the boss shown there.

**Per wiki:** Boss Tag "Rerolls the Boss Blind" — this means the boss of the current ante if you skip the big blind before it. Should be immediate.

#### Gap 3: Speed Tag triggers immediately, not at end of round

**Evidence:** `g_tag_configs[TAG_TYPE_SKIP]` has `trigger = TAG_TRIGGER_IMMEDIATE`, meaning the $5/skip payout fires right when the blind is skipped. Per spec, this should trigger at End of Round.

**Per wiki:** Speed Tag provides money at end of round based on total skips — allowing interest to apply to the skipped money before the shop. Currently fires immediately, skipping interest.

**Fix:** Change `TAG_TYPE_SKIP` trigger from `TAG_TRIGGER_IMMEDIATE` to `TAG_TRIGGER_EVAL` and move the logic from `tag_process_trigger()` to the `TAG_TRIGGER_EVAL` handler path.

---

## 13. Agent Notes

### How tags are generated

`tag_assign_blind_tags()` in `src/tag.c:9` — called from `game_go_to_next_blind()` at `game.c:682/691`. Picks a random tag per blind slot, filtered by `min_ante`. No unlock filtering yet (Gap 1).

### How tags trigger on game events

| Event | Caller | Trigger | Tags Affected |
|-------|--------|---------|---------------|
| Skip blind | `events_actions_blind_booster.c:223` | `TAG_TRIGGER_IMMEDIATE` | Economy, Top-up, Orbital, Skip, Boss |
| Enter blind select | `game.c` `go_to_next_blind` | `TAG_TRIGGER_NEW_BLIND` | Standard, Charm, Meteor, Buffoon, Ethereal |
| Boss defeated | `events_actions.c:623` | `TAG_TRIGGER_EVAL` | Handy, Garbage, Investment |
| Shop enter | `game_shop.c:565-571` | `TAG_TRIGGER_SHOP_START`, `VOUCHER_ADD`, `ROUND_START` | D6, Voucher, Juggle |
| Shop joker creation | `game_shop.c:582-586` | `TAG_TRIGGER_SHOP_JOKER_C` | Uncommon, Rare |
| Shop edition modifier | `game_shop.c:593-597` | `TAG_TRIGGER_SHOP_JOKER_E` | Foil, Holographic, Polychrome, Negative |
| Shop items checkout | `game_shop.c` | `TAG_TRIGGER_SHOP_FINAL` | Coupon |
| Tag acquisition | `tag.c:38-63` | `TAG_TRIGGER_TAG_ADD` | Double |
| Round start | `game_shop.c:571` | `TAG_TRIGGER_ROUND_START` | Juggle |

### Tag icon atlas

Tag icons are rendered as part of the blind card UI in `src/screen/blinds.c`. Each blind card column shows a tag badge at `{rel_x: 0, rel_y: 0, w: 66, h: 22}` — a pill-shaped colored fill with tag name text.

See `blind-select.md` spec section 1 for blind card layout coordinates.

### Files to modify

| Change | File |
|--------|------|
| Add new tag type | `game_types.h` (TAG_TYPE_*), `tag_data.c` (g_tag_configs entry), `tag.c` (effect case in `tag_process_trigger`) |
| Add new trigger context | `game_types.h` (TAG_TRIGGER_*), calls to `tag_process_trigger()` at the hook point |
| Modify generation | `tag.c` `tag_assign_blind_tags()` |
| Modify UI display | `src/screen/blinds.c` (tag badge on blind cards), `src/screen/ingame.c` (tag queue overlay, `game_draw_tag_queue()`) |
| Deck integration | `game_state.c` (Zodiac/Anaglyph back setup) |

---

## 14. Testing Notes

### Verification checklist

#### Core mechanics
- [ ] All 24 tags can appear across runs
- [ ] Only 15 tags appear in Ante 1 (9 restricted)
- [ ] Same tag can repeat within a run (no avoidance)
- [ ] Tags fire at correct trigger points

#### Tag-specific
- [ ] Economy Tag doubles money (max $40)
- [ ] Double Tag duplicates next non-Double tag
- [ ] Double Tag does not duplicate itself
- [ ] Top-up Tag creates 2 common jokers (if room)
- [ ] Orbital Tag upgrades random poker hand by 3 levels
- [ ] Investment Tag pays $25 only on boss blind
- [ ] Handy Tag pays $1 per hand played
- [ ] Garbage Tag pays $1 per unused discard
- [ ] Speed Tag pays $5 per skipped blind
- [ ] Coupon Tag makes next shop free
- [ ] Voucher Tag adds voucher slot
- [ ] D6 Tag makes rerolls start at $0
- [ ] Rare Tag creates free Rare joker
- [ ] Uncommon Tag creates free Uncommon joker
- [ ] Foil/Holo/Poly/Negative tags make base-edition joker free with edition
- [ ] Boss Tag rerolls the boss blind
- [ ] Juggle Tag gives +3 hand size
- [ ] Booster pack tags (Standard/Charm/Meteor/Buffoon/Ethereal) open mega packs

#### Stack behavior
- [ ] FIFO order: oldest tag triggers first
- [ ] Queue maxes at 8 tags
- [ ] Tags persist until triggered (can carry across rounds)
- [ ] Triggered tags are compacted from queue

#### Deck integration
- [ ] Zodiac Deck starts with 3 Voucher Tags
- [ ] Anaglyph Deck starts with 1 Double Tag

#### Unlocks (when implemented)
- [ ] Rare Tag requires Blueprint discovered
- [ ] Foil Tag requires Foil edition discovered
- [ ] Holographic Tag requires Holographic edition discovered
- [ ] Polychrome Tag requires Polychrome edition discovered
- [ ] Negative Tag requires Negative edition discovered

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Tags*

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
