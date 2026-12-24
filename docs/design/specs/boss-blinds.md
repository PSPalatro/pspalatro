---
type: doc
status: done
area: project
tags: [boss,blinds]
---

# Boss Blinds — Specification

**Current** — Boss Blinds — Specification, re-audited against the local licensed Balatro
1.0.1n extraction in #2933.
**Purpose:** Defines the 28 reference Boss Blinds (23 regular + 5 Showdown), their rules,
selection, rewards, lifecycle hooks and persistence, and records the five port-only custom
boss types.

**Source:** `src/util_boss.c`, `src/game.c`, `src/events_score.c`, `src/events_actions.c`,
`src/events_actions_shop_buy.c`, `src/events_actions_blind_booster.c`, `src/game_items.c`,
`src/ui/sidebar.c`, `src/screen/blinds.c`, `src/tag.c`
**Reference:** `game.lua:268-301` (`P_BLINDS`), `blind.lua`, `functions/common_events.lua:2326-2383`
(`reset_blinds` / `get_new_boss`), `functions/state_events.lua`, `card.lua`.
**Audit matrix:** [`docs/card-effect-audit-matrix.md`](../../card-effect-audit-matrix.md) — 28 `boss` rows.

---

## 1. Reference roster

Regular bosses (`boss.showdown` absent): `order`, `mult`, `min` ante and `debuff` come from
`game.lua:271-299`. Showdown bosses have `showdown = true`, `min = 10`, `max = 10` and pay $8.

| Boss | Enum | Kind | Min ante | Mult | Reward | Rule |
|---|---|---|---|---|---|---|
| The Wall | `BOSS_TYPE_THE_WALL` | regular | 2 | 4.0x | $5 | Extra large blind |
| The Flint | `BOSS_TYPE_THE_FLINT` | regular | 2 | 2.0x | $5 | Base Chips/Mult halved after pre-score Jokers (`floor(x*0.5+0.5)`, min 1/0) |
| The Needle | `BOSS_TYPE_THE_NEEDLE` | regular | 2 | 1.0x | $5 | Play only 1 hand |
| The Water | `BOSS_TYPE_THE_WATER` | regular | 2 | 2.0x | $5 | Start with 0 discards |
| The Manacle | `BOSS_TYPE_THE_MANACLE` | regular | 1 | 2.0x | $5 | -1 hand size; defeat/disable restores +1 (disable draws 1) |
| The Psychic | `BOSS_TYPE_THE_PSYCHIC` | regular | 1 | 2.0x | $5 | Must play 5+ cards (`h_size_ge = 5`) |
| The Club | `BOSS_TYPE_THE_CLUB` | regular | 1 | 2.0x | $5 | All Club-eligible cards debuffed |
| The Goad | `BOSS_TYPE_THE_GOAD` | regular | 1 | 2.0x | $5 | All Spade-eligible cards debuffed |
| The Head | `BOSS_TYPE_THE_HEAD` | regular | 1 | 2.0x | $5 | All Heart-eligible cards debuffed |
| The Window | `BOSS_TYPE_THE_WINDOW` | regular | 1 | 2.0x | $5 | All Diamond-eligible cards debuffed |
| The Plant | `BOSS_TYPE_THE_PLANT` | regular | 4 | 2.0x | $5 | All face cards debuffed (`is_face(true)`; Pareidolia applies) |
| The Pillar | `BOSS_TYPE_THE_PILLAR` | regular | 1 | 2.0x | $5 | Cards played previously this ante are debuffed |
| The Hook | `BOSS_TYPE_THE_HOOK` | regular | 1 | 2.0x | $5 | On play, discard 2 random held (unselected) cards with hook=true |
| The Tooth | `BOSS_TYPE_THE_TOOTH` | regular | 3 | 2.0x | $5 | Lose $1 per played card, no $0 floor |
| The Arm | `BOSS_TYPE_THE_ARM` | regular | 2 | 2.0x | $5 | Played hand level drops 1 before it scores (only if level > 1) |
| The Ox | `BOSS_TYPE_THE_OX` | regular | 6 | 2.0x | $5 | Playing the round's most-played hand sets money to $0 |
| The Serpent | `BOSS_TYPE_THE_SERPENT` | regular | 5 | 2.0x | $5 | After play or discard, draw `min(3, deck)` ignoring hand size |
| The Eye | `BOSS_TYPE_THE_EYE` | regular | 3 | 2.0x | $5 | No repeat hand types this round |
| The Mouth | `BOSS_TYPE_THE_MOUTH` | regular | 2 | 2.0x | $5 | Only one hand type may be played this round |
| The House | `BOSS_TYPE_THE_HOUSE` | regular | 2 | 2.0x | $5 | First hand face down while no discard has been used |
| The Mark | `BOSS_TYPE_THE_MARK` | regular | 2 | 2.0x | $5 | Face cards drawn face down |
| The Wheel | `BOSS_TYPE_THE_WHEEL` | regular | 2 | 2.0x | $5 | Each drawn card has a 1-in-7 chance (Oops doubles) to stay face down |
| The Fish | `BOSS_TYPE_THE_FISH` | regular | 2 | 2.0x | $5 | Cards drawn after each played hand stay face down |
| Cerulean Bell | `BOSS_TYPE_CERULEAN_BELL` | Showdown | 8 / 16 / 24 ... | 2.0x | $8 | Forces one random hand card to stay highlighted |
| Crimson Heart | `BOSS_TYPE_CRIMSON_HEART` | Showdown | 8 / 16 / 24 ... | 2.0x | $8 | Disables one random Joker every hand (excludes the previously disabled one when 2+ Jokers are held) |
| Amber Acorn | `BOSS_TYPE_AMBER_ACORN` | Showdown | 8 / 16 / 24 ... | 2.0x | $8 | Flips all Jokers face down; shuffles them 3x when more than one |
| Verdant Leaf | `BOSS_TYPE_VERDANT_LEAF` | Showdown | 8 / 16 / 24 ... | 2.0x | $8 | All playing cards debuffed until one Joker is sold |
| Violet Vessel | `BOSS_TYPE_VIOLET_VESSEL` | Showdown | 8 / 16 / 24 ... | 6.0x | $8 | Very large blind |

The `boss.max` field in the Lua table is not an eligibility bound in `get_new_boss`;
regular bosses remain eligible in endless past ante 10 when it is not a showdown ante.

### Port-only types (28–32) — deviation

`BOSS_TYPE_ULTRA_WALL` (8x), `BOSS_TYPE_BLACK_HOLE` (debuffs non-Stone cards),
`BOSS_TYPE_ECLIPSE` (disables 2 random Jokers per hand), `BOSS_TYPE_ABYSS` (money to $0 on
play) and `BOSS_TYPE_GAUNTLET` (one hand, 4 cards) are port prototypes retained in the enum
and direct-apply handlers for save compatibility. They are **never selected** by
`game_util_pick_boss_blind`; the reference pool is authoritative. See the deliberate
deviations register in [`docs/feature-parity.md`](../../feature-parity.md#deliberate-deviations).

---

## 2. Selection (`game_util_pick_boss_blind`)

Reference: `functions/common_events.lua:2338-2383` (`get_new_boss`).

1. `effective_ante = max(1, ante)`; `showdown_round = (effective_ante % 8 == 0 && effective_ante >= 2)`.
2. Eligible entries:
   - regular: `!showdown_round && effective_ante >= min_ante`;
   - showdown: `showdown_round` (all five are eligible).
   - challenge bans are excluded (`challenge_is_banned(2, boss_type)`).
3. Avoidance: only eligible bosses with the **fewest prior appearances**
   (`boss_uses[bt]`) are candidates; one is picked uniformly and its counter is incremented.
   If the challenge ban leaves no candidate, the safe fallback is The Wall.
4. Counters are per-run state persisted in `SaveData` v21 (`boss_uses[]`); a v20 save migrates
   its `seen_bosses` bitmask to one use per seen boss.
5. Boss reroll (Director's Cut / Retcon / Boss Tag) calls the same function for the current
   ante. Boss Tag is free and sets `boss_rerolled` equivalent (clears Director's Cut's
   remaining reroll unless Retcon is owned); paid rerolls cost $10.

`game_apply_boss_effect()` is called at **round start** (`game_start_ingame`), not when the
boss is picked, so rerolling on blind select never leaks or applies set_blind state.

---

## 3. Rewards and score target

- Regular boss reward $5; Showdown boss reward $8 (`game_util_get_boss_reward`).
  Used by blind-select cards, the in-game sidebar reward line and the cashout
  `CASHOUT_BLIND_MONEY` stage. The normal challenge no-reward rules still zero it.
- Blind chips = `get_blind_amount(ante) * mult * ante_scaling`; `game_get_current_blind_score`
  applies the active boss's effective mult, and `game_util_get_effective_boss_mult` models
  `Blind:disable()`: The Wall drops 4x -> 2x, Violet Vessel 6x -> 2x, The Needle stays 1x,
  everything else is already 2x. The blind-select screen keeps showing the base P_BLINDS
  `mult` as the reference does.

---

## 4. Lifecycle hooks

### 4.1 Round start — `Blind:set_blind` (`blind.lua:78-216`)

`game_apply_boss_effect` runs in `game_start_ingame` after the round counters reset and
before setting_blind Jokers (Burglar):

- **The Needle**: saves `hands_sub = total_hands - 1`, sets current hands to 1.
- **The Water**: saves current discards, sets current discards to 0.
- **The Manacle**: `base_hand_size--` (tracked by `boss_manacle_applied`).
- **Amber Acorn**: if any Joker is held, flips all Jokers face down; if more than one,
  shuffles them three times.
- **The Eye / The Mouth / The Fish** round state is reset; Crimson Heart starts prepped for
  the opening draw (so the first hand has a disabled Joker just like the reference).
- Debuffs are recomputed for every playing card using `Blind:debuff_card` semantics
  (`is_suit(..., true)`, `is_face(true)`, `played_this_ante`, Verdant Leaf).
- Chicot at setting_blind (or acquired later via `game_add_joker`) calls
  `game_util_disable_boss()`.

### 4.2 The disable state — `Blind:disable` (`blind.lua:356-415`)

`game_util_disable_boss()` is one-way for the active blind and is called by Chicot,
Luchador (on sale), Verdant Leaf (on any Joker sale), and never resets until defeat:

- reveals face-down Jokers and hand cards;
- The Water restores its saved discards; The Needle restores its saved hands;
- The Manacle restores +1 hand size and draws 1 card;
- Cerulean Bell clears `forced_selection`; Verdant Leaf clears all card debuffs;
- clears Crimson Heart/Eclipse Joker references and all card debuffs;
- `game_util_boss_is_disabled()` makes hand restrictions, score effects, pressed/
  drawn/stay-flipped rules, Serpent draw override and Matador triggers no-ops.
- The Luchador sale path keeps `current_boss` intact (the blind remains named/identified)
  instead of setting `BOSS_TYPE_NONE`.

### 4.3 Press play — `Blind:press_play` (`blind.lua:464-508`)

`game_util_press_play_boss_effects` runs when the player starts a hand. It resets
`boss_triggered` and:

- **The Hook**: removes up to 2 random held (unselected) cards; played/selected cards are
  untouched, `stats.cards_discarded` counts them, and no discard count is spent
  (`hook=true`). The normal post-play draw refills the hand.
- **The Tooth**: loses $1 per selected/played card with no $0 floor (debt allowed).
- **The Fish**: arms `boss_fish_prepped` so the next draw stays flipped.
- **Crimson Heart**: arms `boss_crimson_prepped` when at least one Joker is held.
- Port-only Eclipse/Abyss prototypes retain their direct behavior.

The Hook/Crimson/Tooth `triggered = true` writes in the reference are overwritten by
`Blind:debuff_hand` before scoring, so they do not arm Matador.

### 4.4 Play-time hand rules — `Blind:debuff_hand` (`blind.lua:519-570`)

`game_util_apply_hand_start_boss_effects` runs at `SCORE_BOSS_EFFECTS` (after the played
cards move and scoring cards are marked, before pre-score Jokers):

- clears `boss_triggered` and, unless disabled, records:
  - **The Eye**: marks `boss_eyes_used[current_hand] = true`;
  - **The Mouth**: locks `boss_mouth_hand = current_hand` on the first hand;
  - **The Arm**: if the hand is level > 1, levels it down before base chips/mult are read,
    refreshes base chips/mult from the `level_up_hand` derivation, and sets `boss_triggered`;
  - **The Ox**: if the hand equals `boss_most_played_hand`, sets money to $0 and sets
    `boss_triggered`;
  - any debuffed **scoring** card sets `boss_triggered` (suit/face/Pillar/Verdant Leaf).
- `boss_most_played_hand` starts as High Card; after each Boss defeat it is recomputed from
  the run's played-hand counts with the higher-tier hand winning ties (reference
  `state_events.lua:129-138`).

**Deliberate deviation:** the port enforces The Psychic/Eye/Mouth (and Cerulean Bell's
forced-card check) before play and shows the pre-play warning instead of letting the
reference play a 0-score "Not Allowed!" hand and trigger Matador's `debuffed_hand` branch.
See [`boss-hand-rule-parity.md`](boss-hand-rule-parity.md).

### 4.5 Modify hand — `Blind:modify_hand` (`blind.lua:510-517`)

`game_util_apply_hand_modify_boss_effects` runs after the pre-score Jokers (so Space Joker
level-ups are included):

- **The Flint**: `mult = max(floor(mult*0.5 + 0.5), 1)`,
  `chips = max(floor(chips*0.5 + 0.5), 0)`; sets `boss_triggered`.

### 4.6 Drawn to hand — `Blind:drawn_to_hand` (`blind.lua:572-603`)

`game_util_drawn_to_hand_boss_effects` runs after each draw settles:

- **Cerulean Bell**: if no hand card has `forced_selection`, clears selections, picks a random
  hand card as `forced_selection`, highlights it, and recomputes the selected-hand preview
  (so playing the forced card immediately uses the right hand). Forced flags clear on play,
  discard and disable.
- **Crimson Heart**: when prepped and Jokers are held, clears the previous Joker and picks a
  random eligible Joker (all Jokers when fewer than 2 are held; with 2+, excludes the
  previously disabled Joker and physically debuffed Jokers), sets `white_factor` and the
  index. Disabled Jokers lose static add_to_deck modifiers (e.g. Juggler hand size).
- Clears Fish/Crimson/Eclipse prepped flags at the end of the draw even when disabled.
- **Serpent** draw count is handled by `game_util_get_draw_count()`: `min(3, deck)` after a
  play or discard when enabled; disabled falls back to ordinary hand space.

### 4.7 Face-down draws — `Blind:stay_flipped` (`blind.lua:605-622`)

`game_util_stay_flipped(card)` is asked per card as it enters the hand:
The Wheel (1/7 via the dedicated wheel stream, Oops! copies doubling differently from
debuffed copies), The House (no hand played and no discard used), The Mark
(`is_face(true)`), The Fish (`boss_fish_prepped`). Disabled/Chicot returns false.

### 4.8 Card debuffs — `Blind:debuff_card` (`blind.lua:624-652`)

`game_util_is_card_debuffed_by_boss(card, boss_type)` implements suit bosses
(`game_util_is_card_suit`: Wild, Smeared, Stone exclusion), The Plant (`is_face(true)` with
Pareidolia), The Pillar (`played_this_ante`), Verdant Leaf (all cards until disabled) and
disabled/Chicot suppression. Tarot/spectral conversions and new-card creation paths recompute
the debuff through the same helper.

### 4.9 Defeat — `Blind:defeat` (`blind.lua:276-344`)

`game_boss_round_defeated()` runs before the shop transition (cashout `END_ROUND`, or WON_END
on the final boss):

- recomputes `boss_most_played_hand`;
- restores The Manacle's hand size (if not already restored by disable);
- clears boss state (`current_boss` -> `BOSS_TYPE_NONE`, disabled/triggered/prepped/eyes/
  mouth/Verdant flags, Joker debuff references, face-down Jokers);
- clears card debuffs, forced selections, face-down flags and Pillar `played_this_ante`
  flags.
During the boss round, `played_this_ante` flags from Small/Big are preserved into the Boss
blind and cleared only here (reference `state_events.lua:265-267`).

### 4.10 Matador

Matador pays $8 per copy when `boss_triggered` is true during `joker_main`. The flag is armed
by a debuffed scoring card, The Flint, The Arm (level > 1) or The Ox (matching hand), stays
true for the hand so every Matador copy pays, and is reset at the next play / score start.
Rejected-hand Matador payouts do not happen because of the pre-play refusal deviation above.

---

## 5. Persistence (SaveData v21)

Appended to `struct SaveData` after `ecto_minus`:

- `int boss_uses[BOSS_TYPE_COUNT]` — reference `G.GAME.bosses_used` counters;
- `uint8_t card_played_ante_bits[(MAX_CARDS + 7) / 8]` — The Pillar's per-card flags.
- `boss.boss_most_played_hand` uses the existing `BossState` field and is now written/read
  (defaults to High Card for saves older than v21).

v20 and earlier saves migrate boss uses from the old `seen_bosses` bitmask (one use per set
bit), default most-played to High Card, and load Pillar flags as false. Runtime-only
`boss_disabled`/Manacle/Water/Needle transients are not persisted because saves are only
taken at the BLINDS/SHOP checkpoints outside a boss round.

---

## 6. Testing and evidence

Host regressions (all literal reference expectations):

- `tests/unit/test_boss_effects.c` — selection/avoidance/showdown/$8 reward/effective mult,
  set_blind + disable restores, Amber single Joker, Chicot apply, Verdant Leaf sale,
  Crimson Heart prep/exclusion/Juggler hand size, Cerulean forced card/preview/clear, Hook,
  Tooth debt, Eye/Mouth/Arm/Ox score-start timing, most-played tie order, Serpent draw,
  Wheel Oops, Flint rounding, Fish prepped, debuffed-card Matador trigger.
- `tests/unit/test_events_score.c` — real scoring coroutine: Arm before scoring, Flint after
  Space Joker, Matador pays per copy, Pillar marks non-scoring played cards.
- `tests/unit/test_events_cashout.c` — Showdown $8 vs regular $5 reward and boss defeat
  cleanup before shop.
- `tests/unit/test_events_actions.c` — Luchador sale disables (Manacle restored, boss named).
- `tests/unit/test_save_load.c`, `tests/unit/test_stats.c` — SaveData v21 round-trip, v20
  migration, Pillar flags, most-played hand.
- `tests/unit/test_sidebar.c`, `tests/unit/test_tag_system.c` — Showdown reward display and
  Boss Tag reroll wiring.
- `tests/unit/test_automated_events.c` — Psychic/Serpent/Cerulean/Chicot pre-play predicate.

## See Also

- [`docs/card-effect-audit-matrix.md`](../../card-effect-audit-matrix.md)
- [`docs/design/specs/boss-hand-rule-parity.md`](boss-hand-rule-parity.md)
- [`docs/design/specs/ingame.md`](ingame.md)
- [`docs/feature-parity.md`](../../feature-parity.md)
