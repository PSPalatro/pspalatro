---
type: doc
status: done
area: project
tags: [tags]
---

# Tags — Specification

**Current** — Tags — Specification, reconciled with the reference in #2960.
**Purpose:** Defines all 24 Tags, their effects, trigger contexts, ante restrictions, unlock requirements, stack behavior, and implementation against the Balatro reference.

**Source:** `src/tag.c`, `src/tag_data.c`, `src/game.c`, `src/game_state.c`, `src/game_shop.c`, `src/game_types.h`, `src/events_score.c`, `src/events_actions.c`, `src/events_actions_blind_booster.c`, `src/events_actions_shop_buy.c`, `src/save.c`, `src/save_run.c`, `src/screen/blinds.c`, `src/screen/ingame.c`, `src/draw_gameplay.c`, `src/draw_hints.c`, `src/ui/ui_builders.c`, `src/input/input_game.c`
**Reference:** `tag.lua`, `game.lua`, `functions/state_events.lua`, `functions/button_callbacks.lua`, `functions/UI_definitions.lua`, `functions/common_events.lua`
**Wiki reference:** https://balatrowiki.org/w/Tags

---

## 1. Tag Basics

- **24 tags** total
- **15 available in Ante 1** (9 restricted to Ante 2+)
- **Equal probability** — all eligible tags have the same weight, picked independently per slot
- **No avoidance** — the same tag can repeat within a run or ante
- **Assignment** — Small/Big/Boss tags are picked once per ante: at run start (`game_start_run()`) and when an ante wraps (`game_go_to_next_blind()`). Ordinary Small→Big→Boss advances keep the same blind tags.
- **FIFO stack** — oldest tag triggers first
- **Trigger dispatch** — tags fire at skip, blind-select entry, round start, cashout, shop start/final, voucher creation, joker creation/edition generation, round start, and tag acquisition
- **5 tags** have discovery-based unlock requirements (gated by `tag_requires_met()`)

---

## 2. Enum & Types

### TagType (`src/game_types.h`)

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

### TagTrigger (`src/game_types.h`)

```c
#define TAG_TRIGGER_IMMEDIATE      0  // claimed blind tags (also run on blind-select entry)
#define TAG_TRIGGER_NEW_BLIND      1  // on entering blind select / after skip
#define TAG_TRIGGER_EVAL           2  // cashout (boss defeat for Investment)
#define TAG_TRIGGER_SHOP_JOKER_C   3  // creates a forced-rarity shop Joker
#define TAG_TRIGGER_SHOP_JOKER_E   4  // adds an edition to a generated shop Joker
#define TAG_TRIGGER_SHOP_START     5  // shop entry (D6)
#define TAG_TRIGGER_SHOP_FINAL     6  // after shop stock is generated (Coupon)
#define TAG_TRIGGER_VOUCHER_ADD    7  // queued second voucher
#define TAG_TRIGGER_ROUND_START    8  // round start before drawing (Juggle)
#define TAG_TRIGGER_TAG_ADD        9  // Double Tag duplicate on acquisition
```

---

## 3. Data Structures (`src/game_types.h`)

```c
struct TagConfig {
    const char *name;
    int trigger;        // TAG_TRIGGER_*
    int min_ante;       // 0 = available from ante 1
    int value;          // param for effect (booster type, edition, rarity, dollars, hand size)
    int requires;       // #897 discovery gate (TAG_REQUIRES_*)
};

struct Tag {
    uint8_t type;
    bool triggered;
    uint8_t orbital_hand;
    uint8_t booster_type;
};

struct TagState {
    struct Tag tags[8];       // tag queue (max 8)
    uint8_t tag_count;
    uint8_t blind_tags[3];    // tag assigned to each blind slot (small/big/boss)
};
```

Run-scoped tag counters live on `GameState` and persist in SaveData v22
(`#2960`): `run_hands_played_total` (Handy), `run_unused_discards` (Garbage),
and `temp_hand_size` (Juggle, round-scoped).

---

## 4. Ante Restrictions

These **9 tags** cannot appear in Ante 1 (`g_tag_configs[].min_ante == 2`):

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

These **5 tags** are gated behind discoveries in `tag_requires_met()` (`#897`; reference
`get_current_pool` culls tags whose `requires` center is undiscovered):

| Tag | Unlock Condition |
|-----|-----------------|
| Rare Tag | `JOKER_TYPE_BLUEPRINT` discovered |
| Foil Tag | Foil edition discovered |
| Holographic Tag | Holographic edition discovered |
| Polychrome Tag | Polychrome edition discovered |
| Negative Tag | Negative edition discovered |

`tag_assign_blind_tags()` filters by both `min_ante` and `tag_requires_met()` and has a
deterministic eligible-tag fallback after 100 failed draws, so no slot is ever empty or gated.

---

## 6. Full Tag Table

| Tag Name | Effect | Trigger | Ante Restriction | Unlock |
|----------|--------|---------|-----------------|--------|
| Boss Tag | Rerolls the Boss Blind for this ante (works from any blind; boss blinds cannot be skipped) | `NEW_BLIND` | None | None |
| Buffoon Tag | Gives a free Mega Buffoon Pack | `NEW_BLIND` | Ante 2+ | None |
| Charm Tag | Gives a free Mega Arcana Pack | `NEW_BLIND` | None | None |
| Coupon Tag | Current shop's singles and booster packs are free for the whole shop (vouchers stay full price) | `SHOP_FINAL` | None | None |
| D6 Tag | Rerolls in this shop start at $0 and escalate from that base (0, 1, 2, …) | `SHOP_START` | None | None |
| Double Tag | Duplicates the next acquired non-Double Tag | `TAG_ADD` | None | None |
| Economy Tag | Doubles current money, capped at +$40; debt pays $0 | `IMMEDIATE` | None | None |
| Ethereal Tag | Gives a free **normal** Spectral Pack | `NEW_BLIND` | Ante 2+ | None |
| Foil Tag | Next generated base-edition shop Joker is free and becomes Foil | `SHOP_JOKER_E` | None | Foil edition discovered |
| Garbage Tag | Gives $1 per unused discard accumulated across won rounds this run | `IMMEDIATE` | Ante 2+ | None |
| Handy Tag | Gives $1 per played hand this run | `IMMEDIATE` | Ante 2+ | None |
| Holographic Tag | Next generated base-edition shop Joker is free and becomes Holographic | `SHOP_JOKER_E` | None | Holographic edition discovered |
| Investment Tag | Pays +$25 only when the next Boss Blind is defeated; remains queued through non-boss cashouts | `EVAL` | None | None |
| Juggle Tag | +3 hand size for the next round only | `ROUND_START` | None | None |
| Meteor Tag | Gives a free Mega Celestial Pack | `NEW_BLIND` | Ante 2+ | None |
| Negative Tag | Next generated base-edition shop Joker is free and becomes Negative | `SHOP_JOKER_E` | Ante 2+ | Negative edition discovered |
| Orbital Tag | Upgrade a random poker hand by 3 levels | `IMMEDIATE` | Ante 2+ | None |
| Polychrome Tag | Next generated base-edition shop Joker is free and becomes Polychrome | `SHOP_JOKER_E` | None | Polychrome edition discovered |
| Rare Tag | A shop slot generates a free Rare Joker | `SHOP_JOKER_C` | None | Blueprint discovered |
| Skip Tag (Speed Tag) | Gives $5 per blind skipped this run | `IMMEDIATE` | None | None |
| Standard Tag | Gives a free Mega Standard Pack | `NEW_BLIND` | Ante 2+ | None |
| Top-up Tag | Creates up to 2 Common Jokers, respecting Joker slot capacity | `IMMEDIATE` | Ante 2+ | None |
| Uncommon Tag | A shop slot generates a free Uncommon Joker | `SHOP_JOKER_C` | None | None |
| Voucher Tag | Queues a second purchasable voucher for this shop (shown after the normal voucher is bought) | `VOUCHER_ADD` | None | None |

---

## 7. Configuration Table (`src/tag_data.c`)

```c
const struct TagConfig g_tag_configs[TAG_TYPE_COUNT] = {
    [TAG_TYPE_UNCOMMON]   = { "Uncommon Tag",    TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_UNCOMMON, TAG_REQUIRES_NONE },
    [TAG_TYPE_RARE]       = { "Rare Tag",        TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_RARE,     TAG_REQUIRES_JOKER_BLUEPRINT },
    [TAG_TYPE_NEGATIVE]   = { "Negative Tag",    TAG_TRIGGER_SHOP_JOKER_E, 2, CARD_EDITION_NEGATIVE, TAG_REQUIRES_EDITION_NEG },
    [TAG_TYPE_FOIL]       = { "Foil Tag",        TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_FOIL,      TAG_REQUIRES_EDITION_FOIL },
    [TAG_TYPE_HOLO]       = { "Holographic Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_HOLOGRAPHIC, TAG_REQUIRES_EDITION_HOLO },
    [TAG_TYPE_POLYCHROME] = { "Polychrome Tag",  TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_POLYCHROME, TAG_REQUIRES_EDITION_POLY },
    [TAG_TYPE_INVESTMENT] = { "Investment Tag",  TAG_TRIGGER_EVAL,         0, 25, TAG_REQUIRES_NONE },
    [TAG_TYPE_VOUCHER]    = { "Voucher Tag",     TAG_TRIGGER_VOUCHER_ADD,  0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_BOSS]       = { "Boss Tag",        TAG_TRIGGER_NEW_BLIND,    0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_STANDARD]   = { "Standard Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_STANDARD, TAG_REQUIRES_NONE },
    [TAG_TYPE_CHARM]      = { "Charm Tag",       TAG_TRIGGER_NEW_BLIND,    0, BOOSTER_PACK_TYPE_ARCANA,   TAG_REQUIRES_NONE },
    [TAG_TYPE_METEOR]     = { "Meteor Tag",      TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_CELESTIAL, TAG_REQUIRES_NONE },
    [TAG_TYPE_BUFFOON]    = { "Buffoon Tag",     TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_BUFFOON,  TAG_REQUIRES_NONE },
    [TAG_TYPE_HANDY]      = { "Handy Tag",       TAG_TRIGGER_IMMEDIATE,    2, 1,  TAG_REQUIRES_NONE },
    [TAG_TYPE_GARBAGE]    = { "Garbage Tag",     TAG_TRIGGER_IMMEDIATE,    2, 1,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ETHEREAL]   = { "Ethereal Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_SPECTRAL, TAG_REQUIRES_NONE },
    [TAG_TYPE_COUPON]     = { "Coupon Tag",      TAG_TRIGGER_SHOP_FINAL,   0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_DOUBLE]     = { "Double Tag",      TAG_TRIGGER_TAG_ADD,      0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_JUGGLE]     = { "Juggle Tag",      TAG_TRIGGER_ROUND_START,  0, 3,  TAG_REQUIRES_NONE },
    [TAG_TYPE_D6]         = { "D6 Tag",          TAG_TRIGGER_SHOP_START,   0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_TOP_UP]     = { "Top-up Tag",      TAG_TRIGGER_IMMEDIATE,    2, 2,  TAG_REQUIRES_NONE },
    [TAG_TYPE_SKIP]       = { "Skip Tag",        TAG_TRIGGER_IMMEDIATE,    0, 5,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ORBITAL]    = { "Orbital Tag",     TAG_TRIGGER_IMMEDIATE,    2, 3,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ECONOMY]    = { "Economy Tag",     TAG_TRIGGER_IMMEDIATE,    0, 0,  TAG_REQUIRES_NONE },
};
```

---

## 8. Tag Stack Behavior

- Tags are **acquired in order** when skipping blinds
- Stack is **FIFO**: oldest tag triggers first
- **UI display**: newest tag on top of the stack
- **Double Tag** duplicates the next non-Double tag acquired (`tag_add_tag()` scans the queue, marks Double Tag triggered, and appends two copies; it does not duplicate itself)
- **Tags persist** until their effect applies — can carry across multiple rounds
- **Maximum queue size**: 8 tags (`TagState.tags[8]`)
- **Compaction**: triggered tags are removed from the queue after each `tag_process_trigger()` or `tag_take_pending()` call (`tag_compact()`)
- **`NEW_BLIND` fan-out**: `tag_process_trigger(TAG_TRIGGER_NEW_BLIND)` stops after the first tag whose effect applies, matching the reference `new_blind_choice` loop (`button_callbacks.lua:2718-2720`, `game.lua:3279-3281`); remaining queued tags wait for the next trigger

---

## 9. Hook Points (Where Tags Fire)

### 9a. Run start and ante wrap (`game_state.c`, `game.c`)

- `game_start_run()` calls `tag_assign_blind_tags()` so a fresh run has Small/Big/Boss tags immediately.
- `game_go_to_next_blind()` advances the blind; only when it wraps Boss → next Ante does it re-assign blind tags. Small→Big and Big→Boss keep the ante's tags.

### 9b. Skip acquisition (`automated_event_skip_blind()` in `events_actions_blind_booster.c`)

```
1. Pay skip reward ($3 Small, $4 Big)
2. run.skips++
3. tag_get_blind_tag(blind_idx) → tag_add_tag(bt)
4. tag_process_trigger(TAG_TRIGGER_IMMEDIATE)
5. tag_process_trigger(TAG_TRIGGER_NEW_BLIND)
6. Throwback joker update
7. game_go_to_next_blind() — opens a pending tag booster instead of blind select
```

`TAG_TRIGGER_IMMEDIATE` handles Economy, Top-up, Orbital, Skip (Speed), Handy and Garbage.
`TAG_TRIGGER_NEW_BLIND` handles Standard/Charm/Meteor/Buffoon/Ethereal (pending booster) and
Boss Tag (reroll the upcoming boss).

### 9c. Blind select entry (`game_go_to_next_blind()` in `game.c`)

When blind select is entered, the game opens any already-pending tag booster, then fires
`TAG_TRIGGER_IMMEDIATE` and `TAG_TRIGGER_NEW_BLIND` before opening a booster the second trigger
queued. This matches the reference blind-select update (`button_callbacks.lua:2715-2720`,
`game.lua:3276-3281`). A pending booster routes to `GAME_STAGE_SHOP` /
`GAME_SUBSTAGE_SHOP_BOOSTER_*`; completing it returns to blind select through
`tag_booster_return_to_blinds`.

### 9d. Round start and end (`game.c`, `events_score.c`)

- `game_start_ingame()` fires `TAG_TRIGGER_ROUND_START` before drawing the opening hand:
  **Juggle Tag** adds +3 to `temp_hand_size`, which `game_util_get_hand_size()` includes, so the
  opening draw is 3 cards larger.
- Each played hand increments `run_hands_played_total` (Handy).
- At `SCORE_END_ROUND`, a won round (including a Mr. Bones save) adds remaining
  `current_discards` to `run_unused_discards` (Garbage), and `temp_hand_size` resets to 0
  (Juggle lasts one round only). Both match `state_events.lua:124,270`.

### 9e. Cashout / End of Round (`events_actions.c`)

`tag_process_trigger(TAG_TRIGGER_EVAL)` fires during cashout. **Investment Tag** adds $25 only
when the defeated blind was the Boss Blind; on a non-boss cashout it stays untriggered and
persists to the next round.

### 9f. Shop entry and generation (`game_shop.c`)

`game_start_shop(true)` resets per-shop tag flags (`d6_free_reroll`, `extra_voucher_slot`,
`coupon_active`) and then:

| Stage | Trigger | Effect |
|-------|---------|--------|
| Shop start | `TAG_TRIGGER_SHOP_START` | **D6 Tag**: rerolls start at $0, escalating from that base (0, 1, 2, …). |
| Singles | `TAG_TRIGGER_SHOP_JOKER_C` | **Uncommon / Rare Tag**: `tag_take_pending()` makes a shop slot a forced-rarity free Joker (`UI_definitions.lua:743-753`). |
| Singles | `TAG_TRIGGER_SHOP_JOKER_E` | **Foil / Holographic / Polychrome / Negative Tag**: applied to the first generated base-edition Joker and marks it free. |
| Voucher | `TAG_TRIGGER_VOUCHER_ADD` | **Voucher Tag**: after the normal voucher is picked, a second voucher is queued in `voucher_type2` / `voucher_available2`. Buying the first voucher promotes it into the slot (`events_actions_shop_buy.c`, `BUY_VOUCHER_RESTORE_FOCUS`). This is the port's sequential-slot implementation of the reference's side-by-side extra voucher. |
| Shop final | `TAG_TRIGGER_SHOP_FINAL` | **Coupon Tag**: marks the current shop's singles and boosters `couponed`. Each stays $0 for the whole visit; vouchers are not discounted. |

### 9g. Tag add

`TAG_TRIGGER_TAG_ADD` — **Double Tag** duplicates the next non-Double tag inside `tag_add_tag()`.

### 9h. Deck-start tags (`game_state.c`)

- **Zodiac Deck** (back 10): starts with 3 Voucher Tags queued
- **Anaglyph Deck** (back 12): starts with 1 Double Tag queued (and gains a Double Tag after each Boss Blind)

---

## 10. Generation Algorithm

`tag_assign_blind_tags()` in `src/tag.c` picks each of the 3 blind slots independently:

```
for each of 3 blind slots (Small, Big, Boss):
    attempts = 0
    loop:
        type = rand(0, TAG_TYPE_COUNT - 1)
        attempts++
    while (min_ante > ante OR not tag_requires_met(type)) AND attempts < 100
    if still ineligible: pick first eligible tag by enum order
    blind_tags[slot] = type
```

- Uses `game_util_rand()` for uniform distribution; no avoidance across slots/antes
- Filtered by `min_ante` and the discovery `requires` gate
- Deterministic fallback guarantees a valid, eligible tag in every slot

---

## 11. Implementation Status

| Attribute | Status |
|-----------|--------|
| 24 tag names, effects and trigger values | ✓ Match reference (`tag_data.c`, `tag.c`) |
| Ante restrictions | ✓ `min_ante` |
| Discovery unlock requirements | ✓ `#897` `tag_requires_met()`; tested with Blueprint/edition gates |
| Blind tag assignment | ✓ Once per ante at run start and ante wrap; preserved across blind advances (`#2960`) |
| FIFO queue, compaction, 8-tag cap | ✓ |
| Double Tag duplication | ✓ Excludes self-duplication |
| `NEW_BLIND` fan-out and booster packs | ✓ Skip and blind-select trigger; Ethereal normal Spectral, others Mega; opens on blind select and returns to blinds (`#2960`) |
| Boss Tag | ✓ Rerolls upcoming boss regardless of current blind (`#2960`) |
| Handy / Garbage / Investment / Skip | ✓ Immediate run-total payouts, boss-only Investment, $5/skip; v22 counters (`#2960`) |
| Juggle | ✓ `ROUND_START` +3 temporary hand size, cleared at round end (`#2960`) |
| Top-up / Orbital / Economy | ✓ Slot-capacity-aware Top-up, +3 random hand levels, $40-capped Economy with debt floor 0 (`#2960`) |
| Shop Joker tags | ✓ Uncommon/Rare forced free Jokers and edition tags applied on Joker creation (`#2960`) |
| Coupon / D6 / Voucher | ✓ Coupon marks all current singles/boosters free for the shop, D6 reroll cost starts at $0, Voucher queues a second purchasable voucher (`#2960`) |
| Zodiac / Anaglyph decks | ✓ Queued tags |
| Save/load | ✓ Tag queue/blind tags (v8) + run counters and second-voucher fields (v22) |
| Tag UI (#2964) | ✓ `tag_atlas_cell()` maps all 24 `TAG_TYPE_*` to reference `tags.png` cells (Skip=18, Ethereal=21) at every draw site; one in-game display above the deck pile; 24 descriptions via `tag_get_description()` shown in the collection popup and focusable tag tooltips (blind select `BLIND_TAG` and in-game `TAG` zones) |

### Port notes / deliberate differences

- **Voucher Tag layout:** the reference places both vouchers side by side. The port keeps the
  single voucher UI slot and surfaces the second voucher after the first is redeemed (#2960).
- **Tag effects are synchronous:** reference tags animate through `yep()`/`nope()` events before
  applying; the port applies the state change immediately and keeps the visual flow.
- **Tag descriptions use the reference text** (`localization/en-us.lua:2612-2791`) with color
  markup stripped to plain single-line strings; the tooltip wraps them to fit the PSP hint panel.
- **Two focusable tag surfaces on controls:** blind-select awarded tag (`LEFT` from Skip Blind,
  `INPUT_FOCUSED_ZONE_BLIND_TAG`) and collected tags (`UP` from the deck, `INPUT_FOCUSED_ZONE_TAG`,
  `LEFT/RIGHT` cycles). The collection list also shows the description in its hover/selection
  popup. This adapts the reference's pointer hover (`Tag:generate_UI` `h_popup`) to the PSP d-pad.

---

## 12. Agent Notes

### Where to hook a new trigger

| Event | Caller | Trigger | Tags | Effect |
|-------|--------|---------|------|--------|
| Skip blind | `events_actions_blind_booster.c` | `TAG_TRIGGER_IMMEDIATE`, `NEW_BLIND` | Economy, Top-up, Orbital, Skip, Handy, Garbage; Standard/Charm/Meteor/Buffoon/Ethereal/Boss | Apply tag; queue booster or reroll boss |
| Enter blind select | `game.c` `game_go_to_next_blind()` | `TAG_TRIGGER_IMMEDIATE`, `NEW_BLIND` | same | Process queued tags; open pending booster |
| Round start | `game.c` `game_start_ingame()` | `TAG_TRIGGER_ROUND_START` | Juggle | +3 temp hand size before draw |
| Cashout | `events_actions.c` | `TAG_TRIGGER_EVAL` | Investment | +$25 only on boss defeat |
| Shop entry | `game_shop.c` | `TAG_TRIGGER_SHOP_START`, `SHOP_FINAL`, `VOUCHER_ADD` | D6; Coupon; Voucher | Per-shop state |
| Shop Joker generation | `game_shop.c` | `TAG_TRIGGER_SHOP_JOKER_C`, `SHOP_JOKER_E` | Uncommon/Rare; Foil/Holo/Poly/Negative | Forced free Joker / edition |
| Tag acquisition | `tag.c` `tag_add_tag()` | `TAG_TRIGGER_TAG_ADD` | Double | Duplicate next tag |

### Files to modify

| Change | File |
|--------|------|
| Add new tag type | `game_types.h` (`TAG_TYPE_*`), `tag_data.c` (`g_tag_configs` entry), `tag.c` (effect case in `tag_process_trigger`) |
| Add new trigger context | `game_types.h` (`TAG_TRIGGER_*`), call `tag_process_trigger()` at the hook point |
| Modify generation | `tag.c` `tag_assign_blind_tags()` |
| Modify UI display | `src/screen/blinds.c` (tag badge on blind cards), `src/draw_gameplay.c` (collected tags above deck), `src/draw_hints.c` (tag popup), `src/ui/ui_builders.c` (collection art/popup) |
| Tag icon/description metadata | `src/tag_data.c` (`s_tag_atlas_cell`, `s_tag_descriptions`, `tag_atlas_cell()`, `tag_get_description()`) |
| Deck integration | `game_state.c` (Zodiac/Anaglyph back setup) |
| Save fields | `game_types.h` (`SaveData`), `save.c` (`save_struct_size` boundary), `save_run.c` |
| Regressions | `test_tag_system.c`, `test_game_shop.c`, `test_events_actions_blind_booster.c`, `test_events_actions_shop_buy.c`, `test_game_state.c`, `test_save_load.c` |

### Tag icon atlas

All tag art comes from `tags.png` (34×34 cells in a 6×5 grid). **`TAG_TYPE_*` enum order is not
the atlas order**: use `tag_atlas_cell(type)` to get the reference `pos` cell (for example
`TAG_TYPE_SKIP=21` → cell 18 `(0,3)`, while `TAG_TYPE_ETHEREAL=15` → cell 21 `(3,3)`). The
helper is used by blind-select cards, the in-game collected-tag row above the deck, and the
collection grid. The blind-select tag icon is at `(9,160)` size `14×14`; collected tags are
`14×14` above the deck count. See `blind-select.md` section 1 for blind card layout coordinates.

---

## 13. Testing Notes

Host regressions (all in `tests/unit/`):

- `test_tag_system.c` — config/trigger table, assignment + ante/discovery gates, queue/Double Tag,
  every tag effect (Handy/Garbage immediate, Investment persistence, Skip payout, Economy debt,
  Top-up capacity, Juggle temp size, Boss Tag from non-boss, booster sizes incl. Ethereal
  normal, Coupon SHOP_FINAL).
- `test_game_shop.c` — Coupon on shop singles/boosters, Uncommon/Rare forced free Joker,
  edition tags, `game_start_shop(true)` D6/Voucher/Coupon integration, D6 reroll cost 0,1,2.
- `test_events_actions_blind_booster.c` — Charm Tag skip opens Mega Arcana pack and routes to
  booster stage; blind tags persist across Small→Big and re-roll at the new ante.
- `test_events_actions_shop_buy.c` — Voucher Tag promotes the queued second voucher after the
  first purchase and the promoted voucher redeems.
- `test_game_state.c` — `game_start_run()` assigns blind tags.
- `test_save_load.c` — v22 boundaries, Handy/Garbage counters and second-voucher fields
  round-trip.
- `test_tag_hint.c` (#2964) — real `game_draw_tag_hint_at()` records title/body/panel: Skip Tag
  explains `$5` per skipped blind, Ethereal Tag explains the Spectral Pack, body wraps to the
  panel, invalid tag draws nothing.
- `test_tag_system.c` (#2964) — all 24 atlas cells match reference positions and are unique;
  all 24 descriptions are non-empty and fit the collection popup.
- `test_blinds_builder.c` (#2964) — awarded-tag token samples the mapped cell (Skip → `(0,3)`) and
  the `BLIND_TAG` focus stop rings it.
- `test_collection_runinfo_focus.c` (#2964) — collection tag cells sample mapped cells and the
  popup shows the description.
- `test_input_matrix.c` (#2964) — blind-select tag focus navigation and in-game tag cycle.
- `test_events_actions_blind_booster.c` / `test_game_state.c` (#2964) — Ethereal Tag skip routes
  to the real SHOP/BOOSTER_HAND transition and generates 2 spectral cards.

---

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
- [[docs/changes/CHG-2960-tags-not-working|CHG-2960: tags reconciled with reference]]
