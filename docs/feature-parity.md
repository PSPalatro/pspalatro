---
type: doc
status: done
area: gameplay
tags: [parity, gameplay]
priority: p0
effort: medium
---

# Feature Parity — PSPalatro C port vs Balatro 1.0.1n-FULL (Lua reference)

**Current** — What the port has against the reference, plus the register of deliberate deviations.
Audited 2026-08-14 (post endless #821, tag requires gate #897, tarot feel #981/#985,
stats screen #823, collection #824). Deck modifiers re-verified 2026-08-15 (PSP-4).
Reference build: official VITA-port `1.0.1n-FULL`
(extracted at `<local>/tmp/opencode/balatro_ref`; deck/back.lua cross-checked against a
public 1.0.1o-FULL mirror — GladdonT/balatro-source-code — identical deck data).
C side: `src/` at `2fd2ef0`
(issue/1004-parity-doc-refresh off github/main). All counts verified against source
on both sides.

## Coverage matrix

| Area | Reference (Lua) | C port | Status |
|---|---|---|---|
| Jokers | 150 (5 legendary: Caino/Triboulet/Yorick/Chicot/Perkeo) | 150 enum (`JOKER_TYPE_COUNT`), 150 dispatch rows (94 table rows + 56 custom-case impls, 0 dead). **Wired** = a dispatch row / call site exists; **behaviourally verified** = a cross-check test pins the rule against the canonical classifier. The table-driven predicate branches are now cross-checked by `tests/unit/test_joker_parity_2138.c` and `tests/unit/test_joker_parity_2308.c`; all 94 table-driven rows (#2927) and all 56 custom-case implementations (#2928) carry a reference-backed verdict and evidence in `docs/card-effect-audit-matrix.md` | ✅ all 150 joker rows verified (#2927, #2928) |
| Tarots | 22 | 22/22 (`events_actions_tarot.c`); conversion choreography (#981) + Hanged Man fix (#985); all 22 reference-backed verdicts/evidence in `docs/card-effect-audit-matrix.md` (#2929): conversion debuff recompute, Death facing, Wheel name/bands/gate/Oops, Fool/High Priestess/Emperor/Judgement pools, Temperance sell-cost basis, Fortune Teller global count, Hanged Man debuff edges and tarot gates | ✅ all 22 rows verified (#2929) |
| Planets | 12 | 12/12 (hand-level upgrade); all 12 reference-backed verdicts/evidence in `docs/card-effect-audit-matrix.md` (#2930): `level_up_hand` derivation, Saturn +3 Mult, softlock pool gating, unique-planet run mask and v19 persistence | ✅ all 12 rows verified (#2930) |
| Spectrals | 18 (incl. Soul) | 18/18 (`events_actions_spectral.c`); all 18 reference-backed verdicts/evidence in `docs/card-effect-audit-matrix.md` (#2931): hand/deck creation-destruction, Gold Seal Talisman, Aura bands/gate, rare/legendary Joker pools+edition polls, Ankh/Hex eternal+edition rules, cumulative Ectoplasm with v20 save, Cryptid hand copies, Sigil/Ouija debuff+counts, use gates | ✅ all 18 rows verified (#2931) |
| Vouchers | 32 (16 base + 16 upgraded) | 32/32 + reference eligible pool and all 16 Plus unlock conditions; all 32 rows verified in `docs/card-effect-audit-matrix.md` (#2932): $10 costs, discount rounding, Overstock +1 each, reroll decrements, Crystal Ball/Omen Globe, Telescope/Observatory scoring + packs, Hone/Glow Up Negative-fixed bands, Merchant/Tycoon exact rates, Magic Trick/Illusion shop cards, Hieroglyph/Petroglyph, Blank/Antimatter fallback, Director's Cut/Retcon, Profile v8 progress | ✅ all 32 rows verified (#2932) |
| Boosters | 5 kinds × 3 sizes | 5 × 3, open flow + screen | ✅ |
| Challenges | 20 playable | 20 (`challenge.c:96`), rules 13+, persistence | ✅ |
| Tags | 24 / 10 triggers | 24 / 10 (`tag_data.c`, `tag.c`); `min_ante` + `requires` discovery gate match Lua (tag.c:9-26, tag_data.c:14-37). #2960 reconciled assignment/trigger/effect wiring with `tag.lua`/`game.lua`: tags assigned at run start and ante wrap only; `NEW_BLIND` fired on skip and blind-select entry; Boss Tag works from any blind; Handy/Garbage immediate run totals, Investment boss-only persistence, Skip $5/skip, Juggle round-scoped +3, Top-up slot-aware; shop Joker/edition tags create free Jokers on generation; Coupon marks all current singles/boosters free; D6 rerolls start at $0; Voucher Tag queues a second purchasable voucher; Ethereal normal Spectral. #2964 fixed the tag UI: reference `tags.png` cell mapping via `tag_atlas_cell()` (Skip no longer draws Ethereal), one in-game tag display above the deck, reference descriptions (`tag_get_description()`) in collection/focus tooltips, and d-pad focusable tag surfaces (blind-select `BLIND_TAG`, in-game `TAG`) | ✅ all 24 tags reconciled (#2960, #2964) |
| Boss blinds | 28 (5 showdown, ante-windowed) | 33 (`BOSS_TYPE_COUNT`) | ✅ all 28 reference bosses audited in `docs/card-effect-audit-matrix.md` (#2933): reference `get_new_boss` eligibility (showdown at ante % 8 == 0, min-ante regulars), fewest-used avoidance, $5/$8 rewards, set_blind/disable/press_play/modify_hand/debuff_hand/drawn_to_hand/stay_flipped/debuff_card timing, Matador triggers, Luchador/Chicot disable restore, Pillar/save v21. Port-only custom types 28-32 are never selected (deviation register). |
| Ante scaling | 3 profiles, 8-row chip tables + endless formula | 3 profiles × 9 antes (`game.c:22`); endless formula for ante > 8 ported (`game.c:22-38`) | ✅ all 3 profiles × 8 antes equal; 100 sentinel matches Lua `ante<1`; endless formula no longer a gap (#821) |
| Blind multipliers | boss = base×2, Wall ×4, Violet Vessel ×6; disable: Wall 2x, Vessel 2x, Needle 1x | `util_boss.c` (`game_util_get_boss_mult` / `game_util_get_effective_boss_mult`) | ✅ all 28 boss mults + small 1.0/big 1.5 match (audit #825); disabled/Chicot effective mults match `Blind:disable` (#2933) |
| Decks | 15 playable (+1 hidden challenge) | 15 (`g_deck_configs`, game_data.c:51-67) | ✅ PSP-4: all 15 modifiers verified vs `back.lua apply_to_run` + deck configs (game.lua:628-642, reference 1.0.1o-FULL mirror) — hands/discards/hand-size/joker-slot/consumable-slot/dollars (game_state.c game_start_run) ✅; Green $2/hand+$1/discard+no-interest (cashout events_actions.c, PSP-4 fixed double-pay of base $1/hand); Magic/Nebula/Zodiac vouchers (flags + shop upgrade path = used_vouchers semantics); Ghost spectral_rate=2 → shop spectral singles (game_shop.c, PSP-4: was constant 6 + pack-weight hack); Checkered Clubs→Spades/Diamonds→Hearts 52 cards (PSP-4: was 26-card removal); Abandoned no faces; Anaglyph Double Tag after each Boss Blind (PSP-4: was once at run start); Plasma blind ×2 (game.c ante_scaling, PSP-4: was row-select) + balance = floor((c+m)/2) (events_score.c, PSP-4: was sqrt); Erratic seeded random deck; unlock gates win_deck/win_stake/discover_amount — win_stake 4/5/7 = Black/Blue/Orange (PSP-4: was Blue/Purple/Gold); continue-load re-derives Ghost/Plasma modifiers (save_run.c) |
| Stakes | 8, sticker modifiers (eternal/perishable/rental at ≥4/7/8) | 8 + `Modifiers` effects | ✅ sticker mechanics: 30%/30%/30% shop poll, mutually exclusive eternal/perishable (game_items.c:48-68 vs common_events.lua:2133-2147), 5-round perishable countdown → debuff at 0, permanent (game_items.c:355-372, called events_score.c:1522; JOKER_PERISHABLE_ROUNDS=5 game_types.h:223 vs card.lua:2280-2291), $3 rental/joker/round (game_items.c:377-387, events_actions.c:433-440 vs card.lua:2273-2278, rental_rate=3), eternal blocks sell/destroy (game_items.c:333-338 vs card.lua:1642-1652, common_events.lua:1434), all_eternal challenge, stickers rendered (draw_gameplay.c, card_render.c); per-round eval verified vs state_events.lua:99-122 (PSP-3, #2935): end-of-round Joker loop, rental fee and perishable countdown run on a LOST round too (`test_lost_round_runs_end_round_jokers_rental_perishable`), countdown ticks for every rail joker regardless of debuff, rental fee has no $0 floor (ease_dollars common_events.lua:68-98). #2943: `game_start_run` clears the three modifier flags and challenge runs force White stake (reference start_challenge_run, button_callbacks.lua:1792); ability stickers draw unconditionally when present (card.lua:4480-4498); `run_stake_stickers` defaults false (globals.lua:105) and gates only in-run earned win stickers (card.lua:4152-4154, 4499-4502) |
| Enhancements | 8 | 9 enum | ✅ all 8 reference-backed verdicts/evidence in `docs/card-effect-audit-matrix.md` (#2934): Bonus +30, Mult +4, Wild (incl. debuffed flush_calc fallback), Glass X2 + single post-score shatter roll + Glass Joker/Canio/Sixth Sense, Steel held X1.5, Stone pure-card scoring (+50), Gold end-of-won-round $3 with Red/Mime, Lucky independent rolls + Lucky Cat; debuff and Hiker/Midas/Vampire transitions |
| Editions | 5 (foil/holo/poly/negative) | 5 | ✅ all 5 rows verified (#2934): playing-card order (enhancement → edition → individual Jokers), Joker Foil/Holo before ability and Polychrome after, debuff gating, edition pricing, Negative Joker/consumable slot release and save round-trip |
| Seals | 4 (gold/red/blue/purple) | 5 enum | ✅ all 4 rows verified (#2934): Gold Seal $3 per scoring pass (not cashout), Red Seal per-card scoring + held/end-of-round retrigger (with Mime), Blue Seal exact last-hand Planet at end of won round with room/Mime rules, Purple Seal discard-time Tarot; all debuffed cards silent |
| Endless mode | win screen → Endless, post-8 chip curve | win panel offers Endless (`screen/endgame.c:244`); `game_continue_endless()` resumes into shop (game.c:49-53, input_game.c:635); ante 9+ uses Lua `get_blind_amount` curve rounded to 2 sig figs (game.c:22-38); furthest ante/round recorded (events_score.c:1546-1558) | ✅ (#821) |
| Seeded runs | seed entry + named pseudorandom | seed editor + xorshift32, persisted in save (v13) | ✅ |
| Save/load | — | SAVE_VERSION 22, min 8 (game_types.h:1714); profiles (format v8: voucher unlock counters/mask appended, #2932), high scores, collection, challenges; checkpoint stage + shop snapshot + run-start deck size + consumable edition + used-card masks/tarot total/last used + unique-planet mask + cumulative Ectoplasm penalty + boss-use counters/most-played hand/Pillar ante flags + Handy/Garbage run counters and Voucher Tag second voucher (#2927, #2929, #2930, #2931, #2932, #2933, #2960); hand chips/mult derived from restored levels | ✅ |
| Stats screen | per-card + joker stickers | Card Stats top-10 usage per category (`screen/stats.c:168-258`) + Joker Stickers paged grid (`stats.c:266-380`); usage tracked per won round (save_profile.c:180-229, events_score.c:1563) | ✅ (#823) |
| Collection | 12 categories, unlock conditions | 12 categories with reference `P_CENTER_POOLS` order (planets/vouchers/decks/boosters/blinds), reference locked/undiscovered art per set, 32 booster variants and Edition Base; real discovery and unlock gates (`ui_builders.c`, `game_util.c`, `game_shop.c`) | ✅ (#824, #2941, #2964, #2976) |
| Audit | 2026-08-14, C @ `2fd2ef0` | all rows verified against `src/` in this worktree | ✅ |

## Gaps → v1.0 stories

All five gaps from the 2026-08-07 audit are now closed:

1. **Endless mode** — shipped (#821): win panel Endless button (`screen/endgame.c:244`),
   run continues past ante 8 (`game.c:49-53`), Lua chip curve ported with 2-sig-fig
   rounding (`game.c:22-38`), furthest ante/round tracked (`events_score.c:1546-1558`).
2. **Sticker mechanics** — shipped (#822), per-round eval verified (PSP-3): perishable
   countdown 5→0 → permanent debuff, joker retained (`game_items.c:355-372`,
   `events_score.c:1522` — matches `calculate_perishable` card.lua:2280-2291),
   rental $3/joker/round (`game_items.c:377-387`, `events_actions.c:433-440` —
   matches `calculate_rental` card.lua:2273-2278), eternal blocks
   sell/destroy, stickers rendered (`draw_gameplay.c`, `card_render.c`).
   PSP-3: verified end_round order (rental → perishable per joker,
   state_events.lua:108-109), both run for every rail joker regardless of
   debuff, and the rental fee carries into debt — `ease_dollars` has no $0
   floor (common_events.lua:68-98), so `game_charge_rental_fees` no longer
   clamps wealth (PSP-3 fix). #2935 removed the former LOST-round divergence:
   a losing round now runs the reference `end_round()` Joker end-of-round
   loop, rental fee and perishable countdown (`state_events.lua:99-122`)
   before entering GAME_OVER, skipping only the held-card loop and cashout,
   pinned by `test_lost_round_runs_end_round_jokers_rental_perishable` in
   `tests/unit/test_events_score.c`.
3. **Stats screen** — shipped (#823): Card Stats + Joker Stickers views
   (`screen/stats.c:168-380`), usage/sticker tracking (`save_profile.c:180-229`).
4. **Collection + unlock system** — shipped (#824): 12 categories with discovery
   (ui_builders.c:195-255), voucher/booster/tag/blind tracking, deck unlock gates
   (game_data.c:47-50, game_util.c:548).
5. **Parity sweep** — completed (audit #825 2026-08-10 + #897): boss 33 vs 28, enhancement
   9 vs 8, seal 5 vs 4 (NONE sentinels), ante tables, blind mults, tag `min_ante` +
   `requires` — all MATCH. Full evidence: `docs/archive/parity-audit-825.md`.

No verified parity gaps remain as of 2026-08-14 — **except the predicate defects below**, which
this audit did not cover because it counted *call sites that exist* (**wired**) rather than
checking that a rule is implemented the same way as its canonical helper (**behaviourally
verified**). Keeping the two apart is the point of #2308:

- **#2138** — four table-driven predicates bypassed the classification helpers: `JP_CARD_SUIT`
  skipped `game_util_is_card_suit()` (Wild cards and Smeared Joker under-paid), `JP_CARD_FACE`
  and `JP_RANK_BITMASK` paid on Stone cards, MIME/Dusk/Sock got `repeat = 0` and were inert, and
  Erosion's mult went negative past 52 cards. Pinned by `tests/unit/test_joker_parity_2138.c`.
- **#2308** — a branch-by-branch cross-check of `src/joker_predicates.c` against the helpers the
  hand-written paths use found the same Stone-hole on the rank branches #2138 did not reach:
  `JP_CARD_RANK`, `JP_CARD_ACE` (Scholar), `JP_CARD_RANK_RANGE` (Hack) and `JP_CARD_RANK_SET`
  (Walkie Talkie) read `card->rank` without the `card_is_stone()` exclusion that
  `game_util_is_card_rank()` owns, so a Stone Ace/King/4/10/2-5 paid where the reference pays
  nothing. Fixed, and pinned with the rest of the table-driven rank rules, by
  `tests/unit/test_joker_parity_2308.c` — which also pins `JP_DECK_HAS_RANK`'s Stone exclusion,
  the `JP_DECK_HAS_ENHANCED` threshold boundary and the `JP_PARAM_GT_100` `repeat` arm.
- **#2404** — the two parity gaps #2308 recorded rather than guessed, now reference-verified
  (balatrowiki.org/w/Driver%27s_License, /w/Baron) and fixed. Driver's License is **RARE** (was
  UNCOMMON) and needs **16** Enhanced cards in the full deck: `JP_DECK_HAS_ENHANCED` paid at
  `count >= 5`, the localized description read "at least 5", and the row's value was 5 against a
  reference buy 7 / sell 3 (`JokerType.value` is the buy price; `game_util_get_joker_sell_price()`
  is `value / 2`). The hand-written `Baron` rank check (`events_score.c`) read
  `card->rank == CARD_RANK_KING` and paid X1.5 on a **Stone** King; a Stone card has no rank, so
  the branch now routes through `game_util_is_card_rank()` — the helper that owns the exclusion
  (same class as #2308). Pinned by `tests/unit/test_joker_parity_2308.c` (the 15/16 boundary and
  the Rare / buy-7 row) and the real-coroutine Baron case in `tests/unit/test_events_score.c`.

- **#2927** — audited all 94 table-driven joker rows against the local licensed Balatro
  1.0.1n extraction and recorded each verdict in `docs/card-effect-audit-matrix.md`. Fixed
  the confirmed mismatches: Misprint range 0–23, Hack repeat=1 without param1, Seltzer 10
  hands, Runner +15 Chips, Flash Card +2, Fortune Teller +1 Mult, Bootstraps +2 per full
  $5, Erosion's run-start deck size (save v17), Steel Joker X(1 + 0.2/count), Hologram
  every copy, Cloud 9 end-of-round dollars, Perkeo negative consumable copy (slot returned on removal), Ramen
  discard decay, Castle suit-matched +3, Madness at blind select, Burglar after round
  reset, Troubadour/Merry Andy hand/discard modifiers, Vampire per enhanced card, Lucky
  Cat debuff guard, Glass Joker +0.75x shatter, Canio/Hanged Man destruction hooks,
  Campfire +0.25x per sale, Red Card skip booster, Credit Card stacking, Astronomer free
  Celestial packs, Hallucination per-copy rolls, full-house Two Pair semantics, sell-price
  floor, and the matching hint/name text. Pinned by `test_card_effect_audit.c` plus the
  scoring, actions, cashout, shop, save/load and predicate suites.

- **#2928** — audited all 56 custom-case joker implementations against the licensed
  1.0.1n extraction and recorded every verdict in `docs/card-effect-audit-matrix.md`.
  Fixed confirmed mismatches: Wee Joker +8 per scored 2 and chips payout, Shoot the Moon
  +13 Mult per Queen, Seeing Double Club-plus-other-suit, Flower Pot single-suit Wild,
  Sixth Sense destroy-without-X6, Mail-In Rebate round-rank $5, Trading Card first-discard
  condition, Burnt Joker pre-discard hand level, Delayed Gratification remaining-discard
  cashout bonus, Gift Card/Egg/consumable extra sell value, Invisible Joker 2-round random
  copy, Cartomancer blind-select timing, Certificate first-hand random seal, Matador $8,
  Joker Stencil copy count, Raised Fist Stone/debuff, Superposition Straight Flush,
  Blackboard suit rules, Satellite unique-planet mask, Bloodstone roll order, Mr. Bones
  rescue, Ancient Joker suit rotation, Midas debuff, Blueprint/Brainstorm compatibility,
  and debuff guards across discard/cashout/select-blind/passive queries. Pinned by
  `test_card_effect_audit.c`, `test_events_cashout.c`, `test_game_shop.c`,
  `test_poker_evaluation.c`, `test_util_cards.c`, `test_boss_effects.c` and the existing
  parity/predicate suites.

- **#2929** — audited all 22 Tarot cards against the licensed 1.0.1n extraction and recorded
  every verdict in `docs/card-effect-audit-matrix.md`. Fixed confirmed mismatches: conversion
  boss-debuff recomputation and full-deck counts, Death facing, Hanged Man debuff rules and
  held debuffed Steel/Gold/Glass guards, the central boss-debuff helper (Wild/Smeared/
  Stone/Pareidolia), Fool copy/self gate/hint, High Priestess/Emperor creation and live-used
  pool culling with Showman/fallbacks, Wheel name/gate/edition bands/Oops, Temperance
  sell-cost formula and $50 cap, Judgement fresh Joker creation/edition/discovery/pools,
  Fortune Teller run-global total and Blueprint sync, plus SaveData v18 fields. Pinned by
  `test_events_actions.c`, `test_events_score.c`, `test_capacity_rules.c`,
  `test_automated_events.c`, `test_save_load.c`, `test_game_shop.c` and `test_boss_effects.c`.

- **#2930** — audited all 12 Planet cards and recorded every verdict in
  `docs/card-effect-audit-matrix.md`. Fixed Saturn's Straight growth Mult (+3, not +4),
  implemented the reference `level_up_hand` chips/mult derivation in one helper and routed
  planets, Space Joker, Burnt Joker, The Arm, Black Hole and Orbital Tag through it, fixed
  save/load hand chips/mult derivation, persisted `run_planets_used` directly in SaveData
  v19 (v18 fallback from Satellite `param1`), reset run planet/softlock state per run, and
  made the Satellite hint read the run-global mask. Pinned by `test_consumable_effects.c`,
  `test_events_actions.c`, `test_events_score.c`, `test_card_effect_audit.c`,
  `test_tag_system.c`, `test_save_load.c` and `test_stats.c`.

- **#2931** — audited all 18 Spectral cards and recorded every verdict in
  `docs/card-effect-audit-matrix.md`. Fixed Familiar/Grim/Incantation and Immolate to destroy
  random hand cards and create into the hand, Talisman to add a Gold Seal, Aura's edition
  bands/gate, Wraith/Soul Joker pools/edition polls/room gates, Ankh/Hex eternal and Negative
  copy rules, cumulative Ectoplasm via SaveData v20 `ecto_minus`, Cryptid hand copies,
  Sigil/Ouija debuff+count refresh, and the full Spectral use-gate set. Pinned by
  `test_events_actions.c`, `test_capacity_rules.c`, `test_save_load.c`, `test_stats.c`,
  `test_game_state.c` and `test_game_shop.c`.
- **#2932** — audited all 32 Vouchers and recorded every verdict in
  `docs/card-effect-audit-matrix.md`: fixed $10 costs and reference hints, generic
  `Card:set_cost` discount rounding, Overstock/Plus +1 slot each, reroll decrements,
  Crystal Ball vs Omen Globe (no extra slot, 20% Arcana Spectral), Telescope handlist
  tie rules, Observatory X1.5 consumable scoring, Hone/Glow Up bands with Negative
  fixed at 0.3%, merchant/tycoon rates, Magic Trick/Illusion shop playing cards,
  Hieroglyph/Petroglyph, Paint Brush/Palette, Blank fallback, Director's Cut/Retcon
  current-ante enablement, the reference eligible voucher pool, all 16 Plus unlock
  conditions with Profile v8 counters (`src/save_profile.c`), and literal host
  regressions in `tests/unit/test_events_actions_shop_buy.c`, `test_game_shop.c`,
  `test_events_score.c`, `test_events_cashout.c`, `test_voucher_pipeline.c`,
  `test_stats.c` and `test_save_load.c`.
- **#2933** — audited all 28 reference Boss Blinds plus the five port-only custom
  bosses and recorded every verdict in `docs/card-effect-audit-matrix.md`. Fixed
  the reference `get_new_boss` eligible pool (real Showdown bosses at
  `ante % 8 == 0`, regulars by min ante with no max cutoff, custom types never
  selected), fewest-used avoidance and v21 save persistence, $8 Showdown reward
  (display and cashout), score mult after `Blind:disable`, set_blind timing at
  round start (Manacle/Water/Needle/Amber Acorn, reroll no longer leaks effects),
  Luchador/Chicot/Verdant Leaf disable restores, Eye/Mouth/Arm/Ox state and
  timing (record at play, Arm levels the hand before scoring, Ox uses
  `most_played_poker_hand` recomputed after Boss defeats), Flint after
  pre-score Jokers with reference rounding, Matador trigger/payout rules, Hook
  held-card discard timing, Tooth $1 per played card with debt, Pillar
  `played_this_ante` marking/clearing/persistence, Crimson Heart first-hand prep
  and prior-Joker exclusion plus static Joker modifiers, Serpent disabled draw
  rule and Wheel Oops copies. Pinned by literal host regressions in
  `test_boss_effects.c`, `test_events_score.c`, `test_events_actions.c`,
  `test_events_cashout.c`, `test_save_load.c`, `test_stats.c`,
  `test_sidebar.c` and `test_tag_system.c`.

- **#2960** — reconciled the tag system with `tag.lua`, `game.lua`,
  `functions/state_events.lua`, `functions/button_callbacks.lua` and
  `functions/UI_definitions.lua` after a play report that tags were not working.
  Fixed blind-tag assignment timing (run start + ante wrap, preserved across
  advances), `NEW_BLIND` dispatch on skip and blind-select entry, Boss Tag from
  any blind, Handy/Garbage immediate run totals, Investment persistence until
  boss defeat, Skip $5/skip, Economy debt floor, Top-up slot capacity, Juggle
  round-scoped temp hand size and lifecycle, shop Joker/edition tags creating
  free forced Jokers on generation, Coupon covering all current singles and
  boosters for the shop, D6 reroll cost starting at $0, Voucher Tag queuing a
  second purchasable voucher, and Ethereal using a normal Spectral pack.
  Added SaveData v22 for run tag counters and the second voucher, with literal
  host regressions in `test_tag_system.c`, `test_game_shop.c`,
  `test_events_actions_blind_booster.c`, `test_events_actions_shop_buy.c`,
  `test_game_state.c` and `test_save_load.c`. Details:
  `docs/design/specs/tags.md`, `CHG-2960-tags-not-working.md`.

- **#2964** — tag UI follow-up from #2960 play testing. Root cause of the
  "spectral tag did nothing" report: `TAG_TYPE_*` enum order was used directly as
  the `tags.png` atlas cell, so Skip Tag (21) drew Ethereal's cell `(3,3)`.
  Added `tag_atlas_cell()` mapping all 24 types to reference `pos` cells, applied
  it at blind-select, in-game and collection draw sites, removed the duplicate
  top-right in-game tag queue (kept the row above the deck), added the 24
  reference descriptions via `tag_get_description()`, and made tags focusable:
  `BLIND_TAG` (LEFT from Skip Blind) and in-game `TAG` (UP from deck, LEFT/RIGHT
  cycles) with `game_draw_tag_hint_at()` popups; collection popups now show the
  description. Verified real Ethereal Tag → `SHOP/BOOSTER_HAND` spectral pack
  generation in `test_game_state.c`. Regressions: `test_tag_system.c`,
  `test_tag_hint.c`, `test_blinds_builder.c`, `test_collection_runinfo_focus.c`,
  `test_input_matrix.c`, `test_events_actions_blind_booster.c`,
  `test_game_state.c`.

- **#2935** — closed the card-effect sweep (#2925). Re-validated
  `docs/card-effect-audit-matrix.md`: 284 rows (150 Jokers — 94 table + 56
  custom — 22 Tarots, 12 Planets, 18 Spectrals, 32 Vouchers, 33 Bosses [28
  reference + 5 port-only], 8 Enhancements, 5 Editions, 4 Seals), with 275
  `verified`, 9 `deviation` and 0 `mismatch`; every row has a reference
  citation, expected mechanism, issue link and named regression test present
  in `tests/unit/`. Reviewed all documented deviations: the 9 matrix rows map
  to the two intentional entries below (pre-play refusal of four hand-rule
  Bosses; five never-selected port-only custom Bosses) and retain their
  rationale. Fixed the one accidental/obsolete documented deviation: a LOST
  round now runs the reference `end_round()` Joker end-of-round loop, rental
  fee and perishable tick (`state_events.lua:99-122`) before GAME_OVER,
  skipping only held-card effects and cashout, pinned by
  `test_lost_round_runs_end_round_jokers_rental_perishable` in
  `tests/unit/test_events_score.c`. Final verification evidence is recorded in
  `docs/changes/CHG-2935-deviation-register-reconciliation-sweep-closeout.md`.

### Deliberate deviations

These are intentional differences, not drift — reviewed against all 9
`deviation` rows in `docs/card-effect-audit-matrix.md` at the #2935 sweep
closeout and retained with the rationale below:
- **Pre-play refusal of hand-rule Boss Blinds:** The Psychic, The Eye and The
  Mouth enforce their hand restriction before the play (with the pre-play
  warning) instead of letting the reference's `evaluate_play` score the hand 0,
  consume it, and pay Matador from the `debuffed_hand` branch. Cerulean Bell's
  predicate likewise also refuses a play that omits the forced card; the
  reference's `forced_selection` already prevents unhighlighting it. See
  `docs/design/specs/boss-hand-rule-parity.md` and #1545. These are the
  The Psychic, The Eye, The Mouth and Cerulean Bell `deviation` rows.
- **Port-only custom boss types 28–32 (Ultra Wall, Black Hole, Eclipse, Abyss,
  Gauntlet):** prototypes retained in the enum and direct-apply handlers for
  save compatibility; `game_util_pick_boss_blind` never selects them, so the
  reference 28-boss pool is authoritative. They are the five port-only boss
  `deviation` rows in `docs/card-effect-audit-matrix.md`.

## See Also

- [[docs/architecture/game-systems|Game Systems]]
- [[docs/porting/lua-to-c-psp|Lua to C Porting]]
- [[docs/ARCHITECTURE|Architecture]]
