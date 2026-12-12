---
type: doc
status: deprecated
area: gameplay
tags: [parity, audit, historical]
---

# Parity Audit #825 — Boss Blinds / Enhancements / Seals / Ante Tables / Blind Mults / Tag Gating

**Historical** — Parity audit #825 — boss blinds, enhancements, seals, ante tables. Dated record (2026-09-06); it reads as what was found then, not as guidance now.
Audit date: 2026-08-10 · Branch: docs/825-parity-sweep (merged as PR #898; the branch has since been deleted), based on github/main `86f7989`
Reference build: Balatro `1.0.1n-FULL` extracted at `<local>/tmp/opencode/balatro_ref` (game.lua, blind.lua, functions/misc_functions.lua, functions/common_events.lua)
C side: `src/` in this worktree. Research/verification only — **no code changed**.

Legend: **MATCH** = values equal · **DEVIATION** = documented deliberate difference · **DRIFT** = real mismatch (fix issue needed)

---

## 1. Boss blinds — `BOSS_TYPE_COUNT 33` vs Lua 28

**Verdict: DEVIATION** (28-boss core and all ante windows MATCH; +5 custom bosses are a documented, deliberate ante-8 pool)

**Set reconciliation — 28/28 core bosses match:**
| Boss | Lua window (game.lua:269-299) | C window (util_boss.c:134-169) |
|---|---|---|
| The Ox | 6-10 (bl_ox, :271) | {THE_OX, 6, 10} (:157) |
| The Hook | 1-10 (bl_hook, :272) | {THE_HOOK, 1, 10} (:135) |
| The Mouth | 2-10 (bl_mouth, :273) | {THE_MOUTH, 2, 10} (:151) |
| The Fish | 2-10 (bl_fish, :274) | {THE_FISH, 2, 10} (:150) |
| The Club | 1-10 (bl_club, :275) | {THE_CLUB, 1, 10} (:136) |
| The Manacle | 1-10 (bl_manacle, :276) | {THE_MANACLE, 1, 10} (:141) |
| The Tooth | 3-10 (bl_tooth, :277) | {THE_TOOTH, 3, 10} (:152) |
| The Wall | 2-10 (bl_wall, :278) | {THE_WALL, 2, 10} (:143) |
| The House | 2-10 (bl_house, :279) | {THE_HOUSE, 2, 10} (:146) |
| The Mark | 2-10 (bl_mark, :280) | {THE_MARK, 2, 10} (:149) |
| Cerulean Bell | 10-10 showdown (bl_final_bell, :282) | {CERULEAN_BELL, 10, 10} (:158) |
| The Wheel | 2-10 (bl_wheel, :283) | {THE_WHEEL, 2, 10} (:148) |
| The Arm | 2-10 (bl_arm, :284) | {THE_ARM, 2, 10} (:145) |
| The Psychic | 1-10 (bl_psychic, :285) | {THE_PSYCHIC, 1, 10} (:140) |
| The Goad | 1-10 (bl_goad, :286) | {THE_GOAD, 1, 10} (:137) |
| The Water | 2-10 (bl_water, :287) | {THE_WATER, 2, 10} (:144) |
| The Eye | 3-10 (bl_eye, :288) | {THE_EYE, 3, 10} (:153) |
| The Plant | 4-10 (bl_plant, :289) | {THE_PLANT, 4, 10} (:155) |
| The Needle | 2-10 (bl_needle, :290) | {THE_NEEDLE, 2, 10} (:154) |
| The Head | 1-10 (bl_head, :291) | {THE_HEAD, 1, 10} (:138) |
| Verdant Leaf | 10-10 showdown (bl_final_leaf, :292) | {VERDANT_LEAF, 10, 10} (:159) |
| Violet Vessel | 10-10 showdown (bl_final_vessel, :293) | {VIOLET_VESSEL, 10, 10} (:160) |
| The Window | 1-10 (bl_window, :294) | {THE_WINDOW, 1, 10} (:139) |
| The Serpent | 5-10 (bl_serpent, :295) | {THE_SERPENT, 5, 10} (:156) |
| The Pillar | 1-10 (bl_pillar, :296) | {THE_PILLAR, 1, 10} (:142) |
| The Flint | 2-10 (bl_flint, :297) | {THE_FLINT, 2, 10} (:147) |
| Amber Acorn | 10-10 showdown (bl_final_acorn, :298) | {AMBER_ACORN, 10, 10} (:161) |
| Crimson Heart | 10-10 showdown (bl_final_heart, :299) | {CRIMSON_HEART, 10, 10} (:162) |

All 5 showdown bosses (Cerulean Bell, Verdant Leaf, Amber Acorn, Crimson Heart, Violet Vessel) present on both sides with window 10-10.

**The 5 extra C entries are a deliberate custom pool** (util_boss.c:40-45 names, :163-168 windows, :189-227 pick logic):
`BOSS_TYPE_ULTRA_WALL 28`, `BLACK_HOLE 29`, `ECLIPSE 30`, `ABYSS 31`, `GAUNTLET 32` (game_types.h:716-720), all gated `{_, 8, 8}` and selected only when `ante == 8` (util_boss.c:192). Comments at util_boss.c:40 and :163 explicitly label them "Showdown bosses (ante 8)" — deliberate original design.

**Why it diverges from Lua:** Balatro's win ante is 8 (`win_ante = 8`, game.lua:1872) and `get_new_boss()` picks a real showdown boss at `ante % win_ante == 0` (common_events.lua:2362-2364), i.e. ante 8 = one of the 5 real showdown bosses. PSP-latro's ante 8 = one of the 5 customs, and the 5 real showdown bosses (fully implemented: Cerulean Bell util_boss.c:363-375, Crimson Heart :432-435/:504-518, Verdant Leaf :287-288) are parked at 10,10 → **unreachable** in an 8-ante run (win check: events_score.c:1496; endless is a documented separate gap #821).

> If strict parity with Balatro's ante-8 boss identity is desired, file a fix issue to swap the ante-8 pool to the 5 real showdown bosses (customs could move to an endless-mode pool).

---

## 2. Enhancements — C 9 enum vs Lua 8

**Verdict: MATCH** — the extra C entry is the NONE sentinel; all 8 real values and display names identical.

- C: `CARD_ENHANCEMENT_NONE 0` + BONUS/MULT/WILD/GLASS/STEEL/STONE/GOLD/LUCKY 1-8, `CARD_ENHANCEMENT_COUNT 9` (types.h:142-151).
- Lua: `m_bonus, m_mult, m_wild, m_glass, m_steel, m_stone, m_gold, m_lucky` — 8 Enhanced centers (game.lua:653-660).
- C display names (game_data.c:452-462) = Lua `label`s exactly: "Bonus Card", "Mult Card", "Wild Card", "Glass Card", "Steel Card", "Stone Card", "Gold Card", "Lucky Card".
- No drift: 9 = 1 NONE + 8 real. **MATCH.**

## 3. Seals — C 5 enum vs Lua 4

**Verdict: MATCH** — the extra C entry is the NONE sentinel; all 4 real values match.

- C: `CARD_SEAL_NONE 0` + GOLD/RED/BLUE/PURPLE 1-4, `CARD_SEAL_COUNT 5` (types.h:166-171).
- Lua: `P_SEALS = { Gold, Red, Blue, Purple }` — 4 (game.lua:222-227).
- No drift: 5 = 1 NONE + 4 real. **MATCH.**

## 4. Ante chip tables — C 3 profiles × 9 antes vs Lua 3 scalings × 8-row tables

**Verdict: MATCH** — every reachable ante (1-8) matches exactly on all 3 profiles; C prepends the Lua `ante < 1 → 100` sentinel.

- C (game.c:14-16), indexed `ante_score[scaling][ante]`, ante 1-based (game_state.c:81), scaling 1/2/3 → index 0/1/2 (game_state.c:100):
  - scaling 1: `{100, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000}`
  - scaling 2: `{100, 300, 900, 2600, 8000, 20000, 36000, 60000, 100000}`
  - scaling 3: `{100, 300, 1000, 3200, 9000, 25000, 60000, 110000, 200000}`
- Lua (`get_blind_amount`, functions/misc_functions.lua:946-975), ante 1-based (`round_resets.ante = 1`, game.lua:1954):
  - scaling 1: `{300, 800, 2000, 5000, 11000, 20000, 35000, 50000}`; `if ante < 1 then return 100 end` (:952)
  - scaling 2: `{300, 900, 2600, 8000, 20000, 36000, 60000, 100000}` (:960)
  - scaling 3: `{300, 1000, 3200, 9000, 25000, 60000, 110000, 200000}` (:971)
- Mapping: C row = `100` sentinel (index 0, = Lua `ante < 1 → 100`) + Lua amounts[1..8] at indices 1..8. **All 8 values identical per scaling.** The "9th ante" values in the checklist (scaling 2 → 100000, scaling 3 → 200000) are Lua `amounts[8]` = ante-8 boss chips, which C index 8 matches exactly.
- Win ante 8 on both sides (C: events_score.c:1496; Lua: game.lua:1872 `win_ante = 8`). Lua's endless ante-9+ exponential formula (:954-957) is absent in C — consistent with the documented missing endless mode (gap #821), out of this audit's scope.
- Blind score application also matches: C `score = base × mult` (game.c:24-36) vs Lua `chips = get_blind_amount(ante) × mult × ante_scaling` (blind.lua:107). **MATCH.**

## 5. Blind multipliers — boss ×2, Wall ×4, Violet Vessel ×6

**Verdict: MATCH**

- Lua (game.lua P_BLINDS): small `mult = 1` (:269), big `mult = 1.5` (:270), boss default `mult = 2` (all boss entries), The Wall `mult = 4` (:278), Violet Vessel `mult = 6` (:293), The Needle `mult = 1` (:290).
- C: `mult = 1.0 + blind × 0.5` → small 1.0, big 1.5 (game.c:26); boss mult from `g_boss_mult/10` (util_boss.c:87-122, :183-187): Wall 40 → **4.0** (:88), Violet Vessel 60 → **6.0** (:94), Needle 10 → **1.0** (:90), all other 24 bosses 20 → **2.0**.
- All 28 boss mults + small/big match. **MATCH.**
- Side note (out of scope): under Chicot, C forces non-Needle bosses to 2.0 (game.c:31-35) — Wall drops 4→2, Vessel 6→2 — while Lua keeps the blind's configured mult. Not part of this checklist item; flag if Chicot parity is ever audited.

## 6. Tag gating — `min_ante` + `requires`

**Verdict: DRIFT** — `min_ante` gates MATCH (all 9 equal); the `requires` discovery gate exists in Lua but is entirely absent in C (not documented as deliberate).

**UPDATE 2026-09-06 (#1255, fixed by #897): the `requires` DRIFT below is resolved — `tag_requires_met()` (`src/tag.c:9-26`) gates all 5 conditions (`TAG_REQUIRES_JOKER_BLUEPRINT/EDITION_FOIL/HOLO/POLY/NEG`, `game_types.h:599-604`), wired into `tag_assign_blind_tags()`. Original text kept for history:**

- **min_ante — MATCH.** Both sides gate the same 9 tags at ante ≥ 2: negative, standard, meteor, buffoon, handy, garbage, ethereal, top_up, orbital.
  - C (tag_data.c:10-34): min_ante 2 on negative/standard/meteor/buffoon/handy/garbage/ethereal/top_up/orbital; 0 (no gate) on all others.
  - Lua (game.lua:230-254): `min_ante = 2` on the same 9; `nil` (no gate) on all others. All 24 tags and names match.
- **requires — DRIFT.** Lua culls tags at selection: `if (not v.requires or (G.P_CENTERS[v.requires] and G.P_CENTERS[v.requires].discovered)) and (not v.min_ante or v.min_ante <= G.GAME.round_resets.ante)` (functions/common_events.lua:1983-1984). Requires-gated tags: rare→`j_blueprint`, negative→`e_negative`, foil→`e_foil`, holo→`e_holo`, polychrome→`e_polychrome` (game.lua:231-235).
  - C has no `requires` field: `struct TagConfig { name; trigger; min_ante; value; }` (game_types.h:589-594); `tag_assign_blind_tags()` filters **only** on min_ante (tag.c:9-22); `DiscoveriesState` tracks jokers/tarots/planets/spectrals only — no edition discovery (game_types.h:1021-1026). E.g. PSP-latro's Rare Tag appears even when Blueprint is undiscovered, and Negative/Foil/Holo/Polychrome tags appear with no edition-discovery gate. Not commented as intentional → **DRIFT** → fix issue: add `requires`-style discovery gating to tag selection (and edition discovery tracking, which also feeds the collection gap #824).

---

## DRIFT items (fix issues to file)

| # | Item | What's missing |
|---|---|---|
| 1 | Tag `requires` gating (item 6) | C tag selection (tag.c:9-22) never checks discovery of `j_blueprint`/`e_negative`/`e_foil`/`e_holo`/`e_polychrome`; no edition-discovery state exists (game_types.h:1021-1026). Lua gates these (common_events.lua:1983). |

Optional follow-up (not counted as drift — deliberate per code comments): ante-8 showdown pool uses 5 custom bosses (util_boss.c:40-45) instead of Balatro's 5 real showdown bosses, which are unreachable at 10,10. See item 1 note.

---

## Files consulted

- `src/util_boss.c`, `src/game_types.h`, `src/game_data.c`, `src/game.c`, `src/tag_data.c`, `src/tag.c`, `src/game_state.c`, `src/events_score.c`
- `<local>/tmp/opencode/balatro_ref/game.lua`, `blind.lua`, `functions/misc_functions.lua`, `functions/common_events.lua`
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
