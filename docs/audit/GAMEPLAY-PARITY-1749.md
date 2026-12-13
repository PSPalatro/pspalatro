---
type: doc
status: done
area: project
tags: [audit,gameplay,parity,1749]
---

# Gameplay-rules parity vs the Lua reference — #1749 (scoring, antes, bosses, vouchers, jokers, shop)

**Reference** — dated audit report. Every finding is a *citation*: a Lua line and a C line, each read
out of the tree at the line number given. Nothing here is inferred from a screenshot or from the
port's own documentation; where the port's documents and the reference disagree, the reference is the
claim and the document is named.

**Issue:** #1749 — gameplay-rules parity audit (reading only; no code changes).
**Date:** 2026-09-21.
**Anchor:** `github/main` @ `324ddd10` (branch `wt/1749-gameplay-parity-audit`).
**Reference:** the licensed archive the port loads at runtime — `~/.config/ppsspp/PSP/GAME/PSPalatro/Balatro.exe`
is a plain Zip; `unzip` of it yields the complete line-addressable Lua. The canonical copy audited here
is `~/.balatro-ref/game_unpacked` (game.love md5 `7c8e1c56c86344cf05bd6bd061fd40af`), read in place.
No licensed bytes are copied into the repo.

## 0. Ranked list

Severity: **S1** = a rule that is not the reference's rule and changes runs (roster, economy, a card
that pays for the wrong thing); **S2** = the rule is there but observably wrong (wrong number, wrong
trigger, wrong currency, a disabled ability still charging); **S3** = rare or boundary — odds skew,
rounding, timing; **S4** = informational, no reachable behaviour difference found.

| # | Finding | Sev | Reference | Port |
|---|---|---|---|---|
| 1 | Ante-8 boss pool is five bosses that exist nowhere in the reference; the reference's five showdown bosses are selectable only at ante 10 | S1 | `game.lua:282`, `functions/common_events.lua:2353-2357` | `src/util_boss.c:193-197`, `src/util_boss.c:160-166` |
| 2 | Mail-In Rebate is a different card: $2 for playing four of a kind, instead of $5 per discarded card of the round's rank | S1 | `card.lua:2827-2830` | `src/events_score.c:471-475` |
| 3 | "Rich get Richer": chips capped at 10× money (reference: at 1× money) and an invented Mult cap | S1 | `functions/misc_functions.lua:709-713`, `localization/en-us.lua:4239` | `src/events_score.c:1395-1398` |
| 4 | Matador pays **+8 Chips** instead of **$8**, and cannot trigger against The Hook or The Tooth | S2 | `card.lua:2738-2741`, `blind.lua:484`, `blind.lua:505` | `src/events_score.c:1084-1085`, `src/util_boss.c:434-440` |
| 5 | Chicot leaves The Water's 0 discards, The Needle's 1 hand and The Manacle's −1 hand size in place | S2 | `blind.lua:361-363`, `blind.lua:374-376`, `blind.lua:386-390` | `src/game.c:506-509`, `src/game.c:674-676` |
| 6 | Black Hole (Spectral) adds a flat +5 Chips / +2 Mult to every hand instead of each hand's own level increment | S2 | `functions/common_events.lua:466-468`, `game.lua:1990` | `src/events_actions_spectral.c:96-98` |
| 7 | The Arm subtracts a flat 5 Chips / 2 Mult instead of the played hand's own per-level increment | S2 | `blind.lua:550-558`, `functions/common_events.lua:466-468` | `src/events_score.c:1525-1533` |
| 8 | Magic Trick / Illusion: the port forces the first shop item to be a Tarot (and Hieroglyph forces a Planet); the reference makes **playing cards** purchasable | S2 | `card.lua:1907-1910`, `functions/UI_definitions.lua:754-766` | `src/game_shop.c:483-507` |
| 9 | Petroglyph (Hieroglyph's upgrade) takes a second hand instead of the reference's discard | S2 | `card.lua:1968-1971`, `localization/en-us.lua:3175-3179` | `src/events_actions_shop_buy.c:509-514` |
| 10 | Spectral packs are twice as common as the reference's weights (all other pack kinds match exactly) | S2 | `game.lua:686-689` | `src/game_data.c:456` |
| 11 | Tarot/Planet Merchant and Tycoon multiply the shop weight by 2×/4×; the reference's `tarot_rate = 4*extra` gives 2.4×/8× | S3 | `card.lua:1894`, `game.lua:1890` | `src/game_shop.c:470-473` |
| 12 | The hand score is not floored before it is added to the round total | S3 | `functions/state_events.lua:1049` | `src/events_score.c:1404` |
| 13 | Reserved Parking rolls once per round at cashout, not once per hand played | S3 | `card.lua:3273`, `card.lua:3304-3306` | `src/events_actions.c:568-577` |
| 14 | `ante < 1` is an out-of-bounds read instead of the reference's 100 | S4 | `functions/misc_functions.lua:952` | `src/game.c:33-34` |
| 15 | The Flint halves without the reference's floors (`max(mult,1)`, `max(chips,0)`) | S4 | `blind.lua:514` | `src/events_score.c:246-247` |

## 1. S1 — Ante-8 boss pool: five bosses that exist nowhere in the reference

The reference picks the ante-8 boss from `G.P_BLINDS` entries carrying `boss.showdown = true`
(`game.lua:282`, `:292`, `:293`, `:298`, `:299`), and its selection rule is *"showdown bosses when
`ante % win_ante == 0`"*, with `win_ante = 8` (`game.lua:1872`):

```
functions/common_events.lua:2353  elseif not v.boss.showdown and (v.boss.min <= math.max(1, ...) and (...%G.GAME.win_ante ~= 0 or ... < 2)) then
functions/common_events.lua:2355  elseif v.boss.showdown and (G.GAME.round_resets.ante)%G.GAME.win_ante == 0 and G.GAME.round_resets.ante >= 2 then
```

So at ante 8 the reference's pool is exactly Cerulean Bell, Crimson Heart, Amber Acorn, Verdant Leaf
and Violet Vessel — and at ante 16 (endless) it is the same five again. The port instead hardcodes a
different five at ante 8:

```
src/util_boss.c:193    if (ante == 8) {
src/util_boss.c:195            BOSS_TYPE_ULTRA_WALL, BOSS_TYPE_BLACK_HOLE,
```

`Ultra Wall`, `Black Hole`, `The Eclipse`, `The Abyss` and `The Gauntlet` appear **zero times** in the
reference — a fact the port already recorded as *evidence* while answering a version question
(`docs/design/specs/boss-hand-rule-parity.md:135`), but never as a divergence: that document's reading
was "bosses the port added, and their rules are port rules with no counterpart to diverge from". The
consequence is not neutral, and is what this finding adds:

- The reference's five showdown bosses **are** implemented in the port
  (`src/game_types.h:726-729`), but their availability window is `10, 10`
  (`src/util_boss.c:160-166`), so in a normal run they can never be drawn: ante 8 is the inventions'
  window, and the reference's finals only become selectable once the run is already past `win_ante`.
- At that point (ante 10) the port's pool is *mixed*, because the ordinary bosses' windows end at 10
  (`src/util_boss.c:142` and following, `{ ..., 1, 10 }`) while the finals are `10, 10`. The reference
  never mixes them: ante 10 is `10 % 8 != 0`, so it is an ordinary-boss ante.
- Net effect: a player who reaches the end of a run never meets the reference's climax, and a player in
  endless meets it at the wrong antes. This is the largest behavioural gap the audit found, and it is
  data-only — a table edit, not a logic change.

## 2. S1 — Mail-In Rebate pays for the wrong thing

Reference (`card.lua:2827-2836`): the joker pays its `extra` (5, `game.lua` `j_mail_in_rebate`
`config = {extra = 5}`) **per discarded card whose rank equals the round's roll**
(`G.GAME.current_round.mail_card.id`, re-rolled each round by `reset_mail_rank()`,
`functions/common_events.lua:2288-2301`).

```
card.lua:2827            if self.ability.name == 'Mail-In Rebate' and
card.lua:2829            context.other_card:get_id() == G.GAME.current_round.mail_card.id then
card.lua:2830                ease_dollars(self.ability.extra)
```

Port (`src/events_score.c:471-477`): pays **$2** when the *played hand contains four of a kind*.

```
src/events_score.c:471            case JOKER_TYPE_MAIL_IN_REBATE: {
src/events_score.c:472                if (game_util_played_hand_contains_four_of_a_kind()) {
src/events_score.c:473                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 2,
```

Wrong amount, wrong trigger, wrong event (discard vs play), and the round-rank mechanism the reference
rolls (`mail_card`) does not exist anywhere in `src/`. This is not a drift in one number: the card in
the port is a different card that happens to share a name.

## 3. S1 — "Rich get Richer": chips capped at 10× money, plus an invented Mult cap

Reference: the challenge rule is one line of `mod_chips`, applied wherever chips are modified, and its
own text is unambiguous — *chips cannot exceed the current $*:

```
functions/misc_functions.lua:709  function mod_chips(_chips)
functions/misc_functions.lua:711      _chips = math.min(_chips, math.max(G.GAME.dollars, 0))
functions/misc_functions.lua:716  function mod_mult(_mult)          -- identity: no Mult cap exists
localization/en-us.lua:4239                "{C:blue}Chips{} cannot exceed the current {C:money}$",
```

Port (`src/events_score.c:1390-1401`, inside the scoring path's challenge block):

```
src/events_score.c:1395                    if (g_game_state.scoring.current_base_chips > (double)(money * 10))
src/events_score.c:1397                    if (g_game_state.scoring.current_base_mult > (double)money)
src/events_score.c:1398                        g_game_state.scoring.current_base_mult = (double)money;
```

Two divergences in one block. Money is stored in dollars in this port (`"$%d", (int)g_shop_display_wealth`,
`src/ui/sidebar.c:810`), so `money * 10` is a ×10 cap the reference does not have: with $100 the port
lets 1000 chips through where the reference allows 100. And the Mult cap has no counterpart at all —
`mod_mult` is the identity function. The port's own spec agrees with the reference
(`docs/design/specs/challenges.md:198` — "Chips cannot exceed current `$`"), so the code contradicts
both trees.

## 4. S2 — Matador: Chips instead of money, and two triggers missing

Reference: `$8` (`ease_dollars`), conditioned on the boss having activated this hand:

```
card.lua:2738            if self.ability.name == 'Matador' then
card.lua:2740                    ease_dollars(self.ability.extra)
```

`localization/en-us.lua:1200` — *"Earn {C:money}$#1#{} if played hand triggers the Boss Blind ability"*.

Port (`src/events_score.c:1083-1089`) passes `8` in the **chips** slot of the add-score call and the
port's own description was rewritten to match the bug (`src/game_data.c:227` — `"#3+8#- Chips when",
"Boss Blind activates"`):

```
src/events_score.c:1084            if (g_game_state.boss.boss_triggered && g_game_state.boss.current_boss >= 0) {
src/events_score.c:1085                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 8, 0, 0, 0,
```

Second half: the port decides "the boss activated" from a hand-maintained list of bosses
(`src/util_boss.c:434-440`) rather than from the reference's `self.triggered`. Two bosses the reference
sets it for are absent from that list — The Hook (`blind.lua:484`) and The Tooth (`blind.lua:505`) —
so Matador pays nothing against either. (The list's inclusion of the suit bosses and The Plant is
right, for a different reason: the reference's scoring loop sets `triggered` whenever a *scored card*
is debuffed, `functions/state_events.lua:655-656`.)

## 5. S2 — Chicot disables the ability everywhere except the round's hands, discards and hand size

The reference's Chicot disables the blind itself (`card.lua:2494-2498` → `G.GAME.blind:disable()`), and
`Blind:disable()` gives back what the blind took:

```
blind.lua:361    if self.name == 'The Water' then
blind.lua:362        ease_discard(self.discards_sub)
blind.lua:374    if self.name == 'The Needle' then
blind.lua:375        ease_hands_played(self.hands_sub)
blind.lua:386    if self.name == 'The Manacle' then
blind.lua:387        G.hand:change_size(1)
```

The port has no disabled-blind state; it re-asks `game_util_has_joker_type(JOKER_TYPE_CHICOT)` at nine
sites (score-time boss effects, card debuffs, `can_play_hand`, the face-down rules, the boss mult).
Three of the round's resources are not among them:

```
src/game.c:506    if (g_game_state.boss.current_boss == BOSS_TYPE_THE_NEEDLE)
src/game.c:508    if (g_game_state.boss.current_boss == BOSS_TYPE_THE_WATER)
src/game.c:674    case BOSS_TYPE_THE_MANACLE:
```

So a Chicot holder still plays The Needle with one hand, The Water with no discards, and The Manacle at
−1 hand size — the three blind abilities that cost the most. (The boss *requirement* half is correct:
Chicot's ×2 mult for every boss and the Needle's ×1 are handled at `src/game.c:93-99`, matching
`Blind:disable()`'s `chips/2` for The Wall and `chips/3` for Violet Vessel.)

## 6. S2 — Black Hole adds a flat +5 Chips / +2 Mult to every hand

A level is not a constant. The reference recomputes a hand's chips and mult from its own per-level
increments:

```
functions/common_events.lua:466    G.GAME.hands[hand].level = math.max(0, G.GAME.hands[hand].level + amount)
functions/common_events.lua:467    G.GAME.hands[hand].mult = math.max(G.GAME.hands[hand].s_mult + G.GAME.hands[hand].l_mult*(G.GAME.hands[hand].level - 1), 1)
functions/common_events.lua:468    G.GAME.hands[hand].chips = math.max(G.GAME.hands[hand].s_chips + G.GAME.hands[hand].l_chips*(G.GAME.hands[hand].level - 1), 0)
```

Those increments run from +10 Chips/+1 Mult (High Card) to +50 Chips/+3 Mult (Flush Five) —
`game.lua:1990-2001`. Black Hole is "upgrade every poker hand by 1 level"
(`card.lua:1155`), so it applies each hand's own row. The port applies one constant to all twelve:

```
src/events_actions_spectral.c:96                    g_game_state.poker_hands.poker_hand_base_chips[h] += 5;
src/events_actions_spectral.c:97                    g_game_state.poker_hands.poker_hand_base_mult[h] += 2;
```

Pair gains +5/+2 where the reference gains +15/+1; Flush Five gains +5/+2 where the reference gains
+50/+3. The port stores only the current base, not the increment, which is why the constant exists —
the fix is a per-hand increment table, not a different constant.

## 7. S2 — The Arm subtracts a flat 5 Chips / 2 Mult

Same root cause, opposite direction. Reference (`blind.lua:550-558`): if the played hand is above level
1, `level_up_hand(..., -1)`, which re-derives chips and mult from the hand's own increments and floors
them (mult ≥ 1, chips ≥ 0) — `functions/common_events.lua:466-468`. The port decrements the level and
then adjusts the base by hand:

```
src/events_score.c:1529                g_game_state.poker_hands.poker_hand_base_chips[...] -=
src/events_score.c:1531                g_game_state.poker_hands.poker_hand_base_mult[...] -=
```

(the comments on those lines say "approximate level-down"). A Flush loses 15 Chips in the reference
and 5 here; a Two Pair loses 20 Chips and 1 Mult in the reference and 5/2 here. A level-2 High Card
loses 1 Mult in the reference, and the port takes 2 — taking the hand below what the reference allows
its floor to be.

## 8. S2 — Magic Trick and Illusion: the port forces a shop slot instead of adding playing cards

Reference: both vouchers set the rate at which **playing cards** appear in the shop — Magic Trick sets
it, Illusion inherits the mechanism (they share the branch, and Illusion is `requires =
{'v_magic_trick'}`):

```
card.lua:1909            G.GAME.playing_card_rate = center_table.extra          -- 4
functions/UI_definitions.lua:762            {type = (G.GAME.used_vouchers["v_illusion"] and pseudorandom(pseudoseed('illusion')) > 0.6) and 'Enhanced' or 'Base', val = G.GAME.playing_card_rate},
```

`localization/en-us.lua:3079-3081` — *"Playing cards can be purchased from the shop"*. Illusion's own
text is "Playing cards in shop may have an Enhancement, Edition, and/or a Seal"
(`localization/en-us.lua:3050-3055`), which the reference implements at `UI_definitions.lua:776-784`.

Port (`src/game_shop.c:483-507`): owning either flag overrides shop slot 0 — Magic Trick makes it a
Tarot, and **Hieroglyph** (a −1 Ante voucher) makes it a Planet:

```
src/game_shop.c:490                    g_game_state.shop.items[i].type = ITEM_TYPE_TAROT;
src/game_shop.c:498                    g_game_state.shop.items[i].type = ITEM_TYPE_PLANET;
```

So both vouchers buy an effect the reference does not give them, and Illusion's actual effect
(editions/seals on shop playing cards) has no implementation at all: `playing_card_rate` does not
exist in `src/`, and the port's shop never offers a playing card.

## 9. S2 — Petroglyph takes a hand instead of a discard

Reference, Hieroglyph and Petroglyph share the Ante line and then split:

```
card.lua:1969            G.GAME.round_resets.discards = G.GAME.round_resets.discards - center_table.extra
localization/en-us.lua:3178                    "{C:attention}-#1#{} Ante,"
localization/en-us.lua:3179                    "{C:red}-#1#{} discard",
```

Port (`src/events_actions_shop_buy.c:509-514`): Hieroglyph's `-1 hand` is right
(`src/events_actions_shop_buy.c:511`), but the upgrade branch repeats it instead of taking a discard:

```
src/events_actions_shop_buy.c:513                        g_game_state.run.total_hands = MAX(1, g_game_state.run.total_hands - 1);
```

Petroglyph therefore costs a hand *and* another hand, and never a discard — a voucher the player pays
for that taxes the wrong resource.

## 10. S2 — Spectral packs are twice as common as the reference's weights

The reference weights each booster entry and sums them per kind; the Spectral row is
`0.3 / 0.3 / 0.07` (two normal entries, one jumbo, one mega):

```
game.lua:686        p_spectral_normal_1 =       {order = 29, ... name = "Spectral Pack", weight = 0.3, ...
game.lua:689        p_spectral_mega_1 =         {order = 32, ... name = "Mega Spectral Pack", weight = 0.07, ...
```

The port's table matches the reference exactly for Standard, Arcana, Celestial (4 / 2 / 0.5) and
Buffoon (1.2 / 0.6 / 0.15 = 2×0.6 / 0.6 / 0.15), but is exactly doubled for Spectral:

```
src/game_data.c:456    {1.2, 0.6, 0.15}    // BOOSTER_PACK_TYPE_SPECTRAL
```

`1.2 / 0.6 / 0.15` is `2 × (0.6 / 0.3 / 0.07)`. Every other kind's relative weight is the reference's,
so this is a spectral pack appearing about twice as often as the reference's odds — the row's own
comment blames a Ghost-Deck doubling that was removed elsewhere.

## 11. S3 — Merchant and Tycoon weights: 2×/4× where the reference is 2.4×/8×

Reference: the voucher sets an absolute rate, four times its `extra`, and the rate is polled against
the other rates (`joker_rate = 20`, `tarot_rate = 4`, `planet_rate = 4` at `game.lua:1889-1891`):

```
card.lua:1894            G.GAME.tarot_rate = 4*center_table.extra
game.lua:605        v_tarot_merchant=   {..., config = {extra = 9.6/4, extra_disp = 2}},
game.lua:622        v_tarot_tycoon=     {..., config = {extra = 32/4, extra_disp = 4}},
```

i.e. Merchant 9.6 and Tycoon 32 against a base of 4 — 2.4× and 8×, with the displayed "2X"/"4X"
(`extra_disp`) being the rounded text, not the number used. The port multiplies the weight instead:

```
src/game_shop.c:471        tarot_w *= VOUCHER_HAS_PLUS(VOUCHER_TYPE_TAROT_MERCHANT) ? 4 : 2;
```

Measured against the port's own pool (joker 67, tarot 14, planet 19, spectral 0 — `src/game_shop.c:419-421`),
the tarot share is 24.6% with Merchant and 39.4% with Tycoon; the reference's rates give 27.0% and 55.2%
(base 20+9.6+4 vs 20+32+4). The baseline weights themselves are the reference's, rounded to a
100-point pool, so only the voucher multipliers diverge.

## 12. S3 — The hand score is not floored before it joins the round total

Reference: the hand's contribution is floored, and the total is a sum of floored contributions:

```
functions/state_events.lua:1049      ease_to = G.GAME.chips + math.floor(hand_chips*mult),
```

Port (`src/events_score.c:1404`): the raw double is added.

```
src/events_score.c:1404        g_game_state.scoring.score += g_game_state.scoring.current_base_chips * g_game_state.scoring.current_base_mult;
```

Fractional Mult is ordinary (Polychrome is ×1.5 on a Mult of 7 → 10.5), so a round's total can sit up
to one point per hand above the reference's, and a blind decided by a fraction of a point is decided
differently. Note `mod_mult`/`mod_chips` in the reference are identity functions
(`functions/misc_functions.lua:716-718`), so this floor is the *only* rounding in the scoring path —
the port matches the reference everywhere else in that path (see §16).

## 13. S3 — Reserved Parking rolls once per round, not once per hand played

Reference: the branch lives in the held-in-hand context (`card.lua:3273` — `if context.cardarea ==
G.hand then`), so it is evaluated for every held card each time a hand is scored:

```
card.lua:3304                    if self.ability.name == 'Reserved Parking' and
card.lua:3306                    pseudorandom('parking') < G.GAME.probabilities.normal/self.ability.extra.odds then
```

Port (`src/events_actions.c:568-577`): the roll happens once, at cashout, over whatever is left in hand.

```
src/events_actions.c:571                for (int i = 0; i < g_game_state.hand.card_count; i++)
src/events_actions.c:574                        game_util_chance_occurs(1, 2))
```

A three-hand round with two face cards held gives the reference up to six rolls and the port two. The
per-roll amount and odds (1 in 2, $1) are the reference's; only the number of rolls is not.

## 14. S4 — `ante < 1` reads outside the table

Reference: `if ante < 1 then return 100 end` (`functions/misc_functions.lua:952`). Port:
`if (ante <= 8) return ante_score[scaling][ante];` (`src/game.c:33-34`) — `ante == 0` lands on the
table's leading `100` entry, and a negative ante is an out-of-bounds read. No reachable path was found
that feeds a negative ante (`g_game_state.run.ante` is clamped at 1 elsewhere, e.g.
`src/events_actions_shop_buy.c:510`), so this is recorded as informational rather than a bug.

## 15. S4 — The Flint halves without the reference's floors

Reference: `math.max(math.floor(mult*0.5 + 0.5), 1), math.max(math.floor(hand_chips*0.5 + 0.5), 0)`
(`blind.lua:514`). Port: `ceil(x / 2.0)` for both (`src/events_score.c:246-247`). `ceil(x/2) ==
floor(x/2 + 0.5)` for integer inputs, which is what the port's own comment claims, and the floors only
bite at mult 0 / chips 0 — so no difference was found for any hand type's base (all bases are ≥ 1 Mult,
≥ 5 Chips, `src/game_state.c:131-166`). Recorded so the next reader does not have to re-derive it.

## 16. Verified as matching (so an absent finding is a result, not an absence of looking)

Walked against the reference and found clean, with the lines that settle each:

- **Ante → blind chips.** All three scaling rows, including the `ante <= 8` table and the `ante < 1`
  entry: `src/game.c:27-29` against `functions/misc_functions.lua:949-951`, `:959-961`, `:970-972`.
  The endless formula's `k = 0.75`, `a*(b+(k*c)^d)^c` and the 2-significant-figure truncation match
  term for term (`src/game.c:36-46` against `functions/misc_functions.lua:954-956`), plus a
  finite-value cap the reference lacks (`src/game.c:43-44`, #1071 — deliberate, documented in place).
- **Blind multipliers and rewards.** Small 1, Big 1.5, Boss 2, The Wall 4, Violet Vessel 6, The
  Needle 1, all others 2: `src/util_boss.c:88-123` against `game.lua:269-299`.
- **Boss debuffs, one by one.** Suit bosses (Club/Goad/Head/Window), The Plant, The Pillar
  (`card.played_this_ante`), Verdant Leaf (all cards until a Joker is sold), The Wheel (1 in 7), The
  House (first hand, no discard used), The Mark (face cards), The Fish — `src/util_boss.c:288-317`,
  `:504-535` against `blind.lua:605-652`; The Hook (2 random cards), The Tooth ($1 per card played),
  The Ox (money to 0 on the most-played hand), The Arm's level gate, The Eye and The Mouth (state
  written only on a real play), The Psychic (`h_size_ge = 5`, at least five), The Water/Needle round
  counts, The Manacle −1 hand size, Cerulean Bell's forced card, Crimson Heart's one Joker, Amber
  Acorn's flip-and-shuffle — `src/util_boss.c:352-423`, `:425-492`, `:537-639`, `src/events_score.c:1519-1545`,
  `src/game.c:670-700` against `blind.lua:173-205`, `:464-508`, `:519-570`, `:572-603`. Two of these
  are named divergences the port chose and commented (Cerulean Bell refuses a play without the forced
  card, `src/util_boss.c:389-408`; The House's suit rule was removed, `src/util_boss.c:419-420`).
- **Scoring path order.** The reference's per-effect order is chips → mult → dollars → `extra` →
  `x_mult` → edition (`functions/state_events.lua:758-776`); the port's per-card stages are chips,
  enhancement, edition, then jokers (`src/events_score.c:587-681`) — the same relative order where it
  matters (an enhancement's Mult is added before the edition's ×1.5). Enhancements Bonus +30, Mult +4,
  Glass ×2, Lucky 1-in-5 for +20 Mult and 1-in-15 for $20 (`src/events_score.c:626-654` against
  `game.lua:653-660`); editions Foil +50 Chips, Holographic +10 Mult, Polychrome ×1.5
  (`src/events_score.c:664-680` against `game.lua:663-667`); Steel ×1.5 held and Gold $3 held
  (`src/events_score.c:888-891`, `:1170-1174` against `game.lua:657`, `m_gold`); card chips Ace 11 /
  faces 10 / pips `rank+2` / Stone 50 (`src/game_util.c:254-275`).
- **Hand base values.** All twelve hand types' Chips and Mult match the reference's table entry for
  entry (`src/game_state.c:131-166` against `game.lua:1989-2002`).
- **Reroll pricing.** Base 5, +1 per reroll, reset per shop, Chaos the Clown's free rerolls (one per
  copy, consumed before the increment), Reroll Surplus −2 and Reroll Glut −2 more:
  `src/util_shop.c:317-338`, `src/events_actions_shop_buy.c:470-472`, `src/game_shop.c:634` against
  `functions/common_events.lua:2263-2269`, `:312`, `card.lua:1927-1932`.
- **Pack contents.** Card counts and picks: Standard/Arcana/Celestial 3 and 5, Buffoon/Spectral 2 and
  4, Mega choose 2 (`src/game_shop.c:240-333`, `src/events_actions_blind_booster.c:532`) against the reference's `config = {extra, choose}`
  entries (`game.lua:670-694` and following). Pack prices 4/6/8 with Clearance Sale 25% and Liquidation
  50% (`src/util_shop.c:80-106` against `game.lua:670`, `:614-616`).
- **Common-pool jokers.** Roster compared name by name against the reference's `set = 'Joker'` entries:
  every common joker is present. Effect numbers spot-checked and matching, with the rows that settle
  each: Joker +4 Mult (`src/joker_effect_table.c:149-152` against `game.lua` `j_joker`); the suit family
  +3 Mult each; Jolly +8/`Pair`, Zany +12, Mad +10, Crazy +12, Droll +10; Sly +50 Chips, Wily +100,
  Clever +80, Devious +100, Crafty +80; Half Joker +20 with ≤ 3 cards; Fibonacci's rank set {A,2,3,5,8}
  at +8; Even Steven {2,4,6,8,10} at +4; Odd Todd {A,3,5,7,9} at +31 Chips; Scholar +20/+4 per Ace;
  Walkie Talkie 10 or 4 at +10/+4; Smiley Face +5; Scary Face +30; Business Card's 1-in-2 gate for $2
  (`src/events_joker_table.c:26-27`); To the Moon's interest doubling (`src/events_actions.c:599-610`
  against `card.lua:613-614`, `functions/state_events.lua:1202`); Chaos the Clown's free reroll.
  Fibonacci's rarity is Uncommon in both (`game.lua:405` against `src/game_data.c:129`).
- **Interest.** `min(floor(dollars/5), interest_cap/5) × interest_amount` is the port's shape too
  (`src/events_actions.c:602-603` against `functions/state_events.lua:1202`).

## 17. Could not verify

- **Anything that needs a running game.** Every finding above is a static comparison. Nothing here was
  reproduced in PPSSPP, so "the port does X" always means "the code path that runs is X" — no claim is
  made about what a player sees on screen.
- **The other ~110 jokers.** The common pool was walked entry by entry; Uncommon/Rare/Legendary were
  checked only for roster presence (except where a finding needed one: Matador, Chicot, To the Moon).
  A rarity-2+ sweep is a separate job.
- **Shop rarity odds inside `create_card`.** The type weights were audited; the rarity/edition/eternal/
  perishable/rental rolls inside `functions/common_events.lua:2082-2200` were not compared number by
  number.
- **Vouchers not cited above.** Overstock/Plus, Clearance Sale/Liquidation, Hone/Glow Up, Crystal
  Ball, Telescope/Observatory, Grabber/Nacho Tong, Wasteful/Recyclomancy, Seed Money/Money Tree,
  Blank/Antimatter, Director's Cut/Retcon, Paint Brush/Palette, Tarot/Planet Tycoon were read on both
  sides and showed the reference's effect, but only the ones in §1-§15 were line-verified to the
  standard the rest of this report holds; treat the unlisted ones as *seen, not verified*.
- **Anything licensed.** No asset, localization string or atlas was compared, and no licensed byte was
  copied into the tree.
- **Probability streams.** The port's rolls come off its own RNG (`game_util_chance_occurs`,
  `game_util_rand`); the reference's `pseudorandom` seeds were not compared, so no claim is made that
  the same seed produces the same run.

## 18. Disposition

Reading-only, as #1749 specifies: no `src/` change is part of this report, and no follow-up issue is
filed from it. Ranked so the operator can take §1-§3 first — §1 and §3 are table/constant edits with a
single reference line each, and §2 is a card whose rule has to be re-stated rather than adjusted.

## See also

- `docs/audit/README.md` — the audit corpus index.
- `docs/design/specs/boss-hand-rule-parity.md` — the earlier boss pass (hand-rejection rules, #1545);
  its §"Evidence" is where the invented showdown names were first recorded.
- `docs/design/specs/challenges.md` — the challenge rules §3 measures against.
- `docs/porting/lua-to-c-psp.md` — the Lua → C seam this audit reads across.
