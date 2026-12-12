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
| Jokers | 150 (5 legendary: Caino/Triboulet/Yorick/Chicot/Perkeo) | 150 enum (`JOKER_TYPE_COUNT`), 150 dispatch rows (94 table rows + 56 custom-case impls, 0 dead). **Wired** = a dispatch row / call site exists; **behaviourally verified** = a cross-check test pins the rule against the canonical classifier. The table-driven predicate branches are now cross-checked by `tests/unit/test_joker_parity_2138.c` and `tests/unit/test_joker_parity_2308.c` | ✅ wired; 🟡 predicate rules verified (see #2138/#2308 below), rest unverified |
| Tarots | 22 | 22/22 (`events_actions_tarot.c`); conversion choreography (#981) + Hanged Man fix (#985) landed | ✅ |
| Planets | 12 | 12/12 (hand-level upgrade) | ✅ |
| Spectrals | 18 (incl. Soul) | 18/18 | ✅ |
| Vouchers | 32 (16 base + 16 upgraded) | 32/32 + base→plus upgrade path | ✅ |
| Boosters | 5 kinds × 3 sizes | 5 × 3, open flow + screen | ✅ |
| Challenges | 20 playable | 20 (`challenge.c:96`), rules 13+, persistence | ✅ |
| Tags | 24 / 10 triggers | 24 / 10 (`tag_data.c`, `tag.c`); `min_ante` + `requires` discovery gate both match Lua (tag.c:9-26, tag_data.c:14-37) | ✅ (audit #825 DRIFT resolved by #897) |
| Boss blinds | 28 (5 showdown, ante-windowed) | 33 (`BOSS_TYPE_COUNT`) | ✅ 28/28 core + windows match; +5 = deliberate custom ante-8 showdown pool (audit #825); 5 real showdown bosses now reachable at ante 10 in endless (util_boss.c:158-162) |
| Ante scaling | 3 profiles, 8-row chip tables + endless formula | 3 profiles × 9 antes (`game.c:22`); endless formula for ante > 8 ported (`game.c:22-38`) | ✅ all 3 profiles × 8 antes equal; 100 sentinel matches Lua `ante<1`; endless formula no longer a gap (#821) |
| Blind multipliers | boss = base×2, Wall ×4, Violet Vessel ×6 | `util_boss.c:158-162` | ✅ all 28 boss mults + small 1.0/big 1.5 match (audit #825) |
| Decks | 15 playable (+1 hidden challenge) | 15 (`g_deck_configs`, game_data.c:51-67) | ✅ PSP-4: all 15 modifiers verified vs `back.lua apply_to_run` + deck configs (game.lua:628-642, reference 1.0.1o-FULL mirror) — hands/discards/hand-size/joker-slot/consumable-slot/dollars (game_state.c game_start_run) ✅; Green $2/hand+$1/discard+no-interest (cashout events_actions.c, PSP-4 fixed double-pay of base $1/hand); Magic/Nebula/Zodiac vouchers (flags + shop upgrade path = used_vouchers semantics); Ghost spectral_rate=2 → shop spectral singles (game_shop.c, PSP-4: was constant 6 + pack-weight hack); Checkered Clubs→Spades/Diamonds→Hearts 52 cards (PSP-4: was 26-card removal); Abandoned no faces; Anaglyph Double Tag after each Boss Blind (PSP-4: was once at run start); Plasma blind ×2 (game.c ante_scaling, PSP-4: was row-select) + balance = floor((c+m)/2) (events_score.c, PSP-4: was sqrt); Erratic seeded random deck; unlock gates win_deck/win_stake/discover_amount — win_stake 4/5/7 = Black/Blue/Orange (PSP-4: was Blue/Purple/Gold); continue-load re-derives Ghost/Plasma modifiers (save_run.c) |
| Stakes | 8, sticker modifiers (eternal/perishable/rental at ≥4/7/8) | 8 + `Modifiers` effects | ✅ sticker mechanics: 30%/30%/30% shop poll, mutually exclusive eternal/perishable (game_items.c:48-68 vs common_events.lua:2133-2147), 5-round perishable countdown → debuff at 0, permanent (game_items.c:355-372, called events_score.c:1522; JOKER_PERISHABLE_ROUNDS=5 game_types.h:223 vs card.lua:2280-2291), $3 rental/joker/round (game_items.c:377-387, events_actions.c:433-440 vs card.lua:2273-2278, rental_rate=3), eternal blocks sell/destroy (game_items.c:333-338 vs card.lua:1642-1652, common_events.lua:1434), all_eternal challenge, stickers rendered (draw_gameplay.c:187-189, card_render.c:180); per-round eval verified vs state_events.lua:108-109 (PSP-3): countdown ticks after rental for every rail joker regardless of debuff, rental fee has no $0 floor (ease_dollars common_events.lua:68-98) |
| Enhancements | 8 | 9 enum | ✅ 9 = NONE + 8 real; names match (audit #825) |
| Editions | 5 (foil/holo/poly/negative) | 5 | ✅ |
| Seals | 4 (gold/red/blue/purple) | 5 enum | ✅ 5 = NONE + 4 real (audit #825) |
| Endless mode | win screen → Endless, post-8 chip curve | win panel offers Endless (`screen/endgame.c:244`); `game_continue_endless()` resumes into shop (game.c:49-53, input_game.c:635); ante 9+ uses Lua `get_blind_amount` curve rounded to 2 sig figs (game.c:22-38); furthest ante/round recorded (events_score.c:1546-1558) | ✅ (#821) |
| Seeded runs | seed entry + named pseudorandom | seed editor + xorshift32, persisted in save (v13) | ✅ |
| Save/load | — | SAVE_VERSION 16, min 8 (game_types.h:1610); profiles, high scores, collection, challenges; checkpoint stage + shop snapshot | ✅ |
| Stats screen | per-card + joker stickers | Card Stats top-10 usage per category (`screen/stats.c:168-258`) + Joker Stickers paged grid (`stats.c:266-380`); usage tracked per won round (save_profile.c:180-229, events_score.c:1563) | ✅ (#823) |
| Collection | 12 categories, unlock conditions | 12 categories incl. vouchers/boosters/tags/blinds with real discovery (ui_builders.c:195-255); voucher purchase discovery (game_shop.c:855-857, game_util.c:613); deck/stake unlock gates | ✅ (#824; reference count 12 — matches C; see #2313) |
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
   sell/destroy, stickers rendered (`draw_gameplay.c:187-189`, `card_render.c:180`).
   PSP-3: verified end_round order (rental → perishable per joker,
   state_events.lua:108-109), both run for every rail joker regardless of
   debuff, and the rental fee carries into debt — `ease_dollars` has no $0
   floor (common_events.lua:68-98), so `game_charge_rental_fees` no longer
   clamps wealth (PSP-3 fix). Known divergence: on a LOST round the C
   game-over guard (events_score.c:1269) skips `SCORE_END_ROUND`, so no tick
   or fee is applied — unobservable in C (Mr. Bones rescue is unreachable),
   matches "run over" semantics.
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

Deliberate deviations (not drift):
ante-8 showdown pool uses 5 custom bosses (util_boss.c:40-45) instead of the real
showdown bosses, which are now reachable at ante 10 in endless; Chicot forces
non-Needle boss mults to 2.0 (game.c:59-68, audit #825 side note).

## See Also

- [[docs/architecture/game-systems|Game Systems]]
- [[docs/porting/lua-to-c-psp|Lua to C Porting]]
- [[docs/ARCHITECTURE|Architecture]]
