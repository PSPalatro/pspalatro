---
type: doc
status: done
area: project
tags: [edge,642]
---
> **Citations are as-of the audit date below.** This is a point-in-time record: several of the
> `file:line` references name code that has since moved or been removed, which is the finding
> being recorded rather than a stale reference. `tools/audit_citations.py` flags them as
> OUT-OF-RANGE for exactly that reason.


# Edge-State Audit — #642 (All Screens vs. edge-states.md)

**Auditor:** ui-developer
**Date:** 2026-08-06
**Issue:** #642 — global: edge states not handled per edge-states.md spec
**Scope:** Spec-vs-implementation audit (phase 1). No implementation code was modified (phase 2 will fix).
**Severity:** **blocking** = crash/garbage/misdraw at a reachable boundary | **minor** = wrong behavior/data or spec deviation | **cosmetic** = spec-deviation, no functional impact

Spec: `docs/design/edge-states.md` (§1–16). Concern areas from the issue: empty/fresh profile, focus wrap, disabled buttons, empty joker slots, no-save-data Continue, empty boosters, full collection, hand > 8 scroll, all-stakes-locked PLAY, forced-skip boosters, crash/garbage at boundary, missing parameter validation.

---

## Summary

| Screen | Blocking | Minor | Cosmetic | Verdict |
|--------|:---:|:---:|:---:|---------|
| Shop (all-sold / empty row) | 1 | 4 | 2 | **OOB read when shop emptied** |
| Boot / Settings load (corrupt file) | 1 | 1 | 0 | **Unsanitized zero settings → degenerate run** |
| In-Game (HUD money) | 0 | 1 | 2 | Money box reads stale shop-only value |
| Blind Select (boss skip) | 0 | 1 | 0 | Hidden SKIP zone still active on boss |
| Menu (Continue) | 0 | 0 | 2 | Continue moved to run-setup tabs; menu spec row N/A |
| Run Setup (stake/deck edges) | 0 | 3 | 2 | Arrows don't dim at edges; seed checkbox decorative |
| Game Over / Seed | 0 | 1 | 0 | Default runs never persist a seed |
| Stats | 0 | 2 | 0 | "—" instead of "0"; dead Card Stats button |
| High Scores | 0 | 1 | 0 | Deck column capped at 12, no scroll |
| Pause | 0 | 1 | 0 | Settings sub-overlay view-only |
| Cash Out | 0 | 0 | 1 | $0 rows hidden instead of shown |
| Collection | 0 | 1 | 1 | Non-joker categories always unlocked |
| Profile | 0 | 2 | 0 | Empty-name fallback missing; menu label stale |
| **Total** | **2** | **18** | **10** | |

Conformance verified good (no gap): blind LEFT/RIGHT wrap (§3), ante-8 boss → win screen (§3), Play/Discard grey+disabled (§4), no-hands score check (§4), sold-item SOLD overlays (§5), booster pick-limit + reveal animation (§6), collection pagination arrows dim at bounds (§7), Continue tab gated on `game_has_save_data()` (§2), run-info scroll clamp (§16), you-win/game-over stat lines (§9).

---

## 1. Shop — `src/input/input_shop.c`, `src/game_shop.c`, `src/screen/shop.c`

Spec §5: all items purchased → SOLD placeholders; nav skips sold items.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | **blocking** | **OOB read when all shop items are sold.** UP from `SHOP_NEXT_ROUND` → `SHOP_SINGLES` with `highlighted_item = game_util_get_first_shop_single_index()` — no `item_count`/availability guard; with both items sold the helper returns `-1` (`shop_find_first_avail` returns -1 when nothing available). The singles handler then fires R-trigger unconditionally → `game_shop_buy_highlighted_item()` reads `shop.items[-1].type` — no `hi < 0` / `available` guard → out-of-bounds read, garbage type branch (crash or wrong buy). Reachable in **normal play**: buy out both shop slots, then UP from Next Round (or DOWN from Reroll, or LEFT from Voucher) and press R. | `input_shop.c:25-27` (UP), `:66-68` (DOWN from reroll), `:275-279` (voucher LEFT — guarded on `item_count>0` but not on helper returning -1); `util_shop.c:154-166` (returns -1); `game_shop.c:22` (`items[hi].type` unguarded) |
| 2 | minor | **No "Joker Slots Full" prompt** — buying a joker with 5/5 slots silently no-ops (`return false`). Spec §5 mandates a prompt. | `game_shop.c:23-26`; `util_shop.c:11-14` |
| 3 | minor | **Reroll unaffordable: dimmed but still focusable, no "Sell to reroll?" tooltip.** CROSS silently no-ops via `game_util_can_buy`. Spec §5 wants disabled + tooltip. | `shop.c:1069-1076` (dim only), `:907` (`focusable=true` always); `game_shop.c:788` (silent return) |
| 4 | minor | **Insufficient-funds item tiles not dimmed** (`#5D6265`) — only the reroll button dims. | `shop.c:352-436` (unified draw loop, no affordability pass) |
| 5 | minor | **Consumable slot-full buy silently no-ops** (same class as #2, tarot/planet/spectral). | `game_shop.c:38,60,82` |
| 6 | cosmetic | Voucher/booster bays always built with accent-blue price-box borders; when voucher unavailable / boosters sold the empty boxes may render as bare outlines (depends on `no_fill` border draw). Spec §5 "slot hidden". | `shop.c:931-1008` |
| 7 | cosmetic | Boosters always generated (2 slots), so the spec "No booster available: row hidden" row is unreachable in normal play; sold boosters show SOLD overlay instead — acceptable, but the "row hidden" state only exists under the corrupt-settings path (§2). | `game_state.c:163` |

---

## 2. Boot / Settings Load — `src/game_settings_load.c`, `src/game_state.c`

Spec: edge-states §2/§5 (config at boundaries); issue concern "missing parameter validation".

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | **blocking** | **Corrupt `settings.ini` → unsanitized zero settings → degenerate run + empty shop (same OOB as §1).** All three corrupt-file branches `memset(&g_settings, 0, …)` and return **without** calling `game_settings_sanitize()` (only the happy path at `:243` sanitizes). Result: `hand_size=0` (1-card hands), `hands=0` (1 hand), `discards=0` (discard permanently disabled), `joker_slots=0`/`consumable_slots=0` (can never buy jokers/consumables), `shop_item_slots=0`/`shop_booster_slots=0` (empty shop → `total_items=0` → `get_first_shop_single_index()` returns -1 → buy triggers read `items[-1]`). `speed=0` also breaks the settings carousel (min 1). | `game_settings_load.c:230-242` (no valid keys), `:271-284` (checksum mismatch), `:307-317` (parse_failed) — all skip `game_settings_sanitize()` (`:304`); consumers `game_state.c:82-88` (hands/discards/hand_size), `:87-88` (joker/consumable slots), `:162-163` (shop slots) |
| 2 | minor | Sanitize defaults `screen_shake=1` on a 0–10 scale — spec §11 says "Screenshake 50" (Balatro 0–100 scale); roughly 10% vs 50%. Scale mismatch, no functional impact. | `game_settings_load.c:327` |

---

## 3. In-Game — `src/ui/sidebar.c`, `src/screen/shop.c`, `src/screen/ingame.c`

Spec §4: money box shows "$0"; issue: empty joker slots, hand > 8 scroll.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **In-game money box reads a shop-only smoothed variable.** Sidebar wallet (`case 11`) renders `g_shop_display_wealth`, which is only ever updated inside `game_draw_shop()`'s per-frame animation. Consequences: round 1 (no shop visited yet) always shows **$0** regardless of actual wealth; blind-reward/interest money is not reflected until the next shop visit; the value survives `game_restart_game()` into the next run. | `sidebar.c:211-212`; `shop.c:12` (decl), `:157-166` (only update site); no reset in `game_state.c` restart path |
| 2 | cosmetic | **Empty joker/consumable slots in-game have no outlines** — only a translucent zone background. The shop draws slot outlines; the in-game screen doesn't. Issue concern "empty joker slots (show outlines, no art)". | `ingame.c:107-143` (no outline) vs `shop.c:498-523` (outlines present) |
| 3 | cosmetic | **Hand > 8 "scroll" is vestigial** — `hand_scroll_offset` is tracked in input (clamped at `HAND_VISIBLE_LIMIT=8`) but the draw fans **all** cards ignoring the offset (`game_draw_ingame_hand` and `game_set_card_hand_positions` shrink per-card spacing so everything always fits). No scroll indicator, no visible windowing. Highlight always lands on a visible card, so no crash — but the scroll machinery is dead weight. 13-card hands fit on screen (24px spacing). | `input_game.c:183-194, 218-250` (tracking); `ingame.c:393-436` (draw ignores offset); `game.c:104-112` (shrinking fan) |

---

## 4. Blind Select — `src/input/input_game.c`, `src/screen/blinds.c`

Spec §3: LEFT/RIGHT wrap (✓ verified: `input_game.c:500-531`).

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Boss blind is skippable via a hidden focus zone.** DOWN from `BLIND` → `BLIND_SKIP` unconditionally, but the SKIP button is hidden on the boss card; CROSS on `BLIND_SKIP` fires `AUTOMATED_EVENT_SKIP_BLIND` with **no boss check** (only the TRIANGLE shortcut guards `blind != BOSS`). Skipping the boss pays $0 (`blind_skip_reward` boss = 0) and advances straight to the shop — a rule violation reachable with DOWN→CROSS. Focus also rests on an invisible element. | `input_game.c:458-464` (DOWN unguarded), `:444-449` (CROSS unguarded); `blinds.c:584-589` (skip hidden on boss); `events_actions_blind_booster.c:213` ($0 boss reward) |

---

## 5. Menu — `src/ui/ui_menu.c`, `src/input/input_menu.c`

Spec §1: CONTINUE button hidden without save data (7-button layout).

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | cosmetic | **No CONTINUE button on the main menu at all.** The menu is a 4-button pill row (PLAY/OPTIONS/EXIT/COLLECTION + profile chip); `menu_on_continue` and the legacy `action == 50` branch are dead code. The §1 7-button spec row does not map to the current design. Continue lives in run-setup tabs where the no-save-data handling is **correct** (tab dimmed + skipped by LB/RB + PLAY guarded). Document as intentional redesign; remove dead handlers. | `ui_menu.c:8-14` (dead), `:271-278` (4 buttons); `input_menu.c:606-618` (action 50 dead); positive: `input_menu.c:63,71` (LB/RB skip), `ui_run_setup.c:824-833` (dim), `input_menu.c:209` (PLAY guard) |
| 2 | cosmetic | UP/DOWN in `game_input_update_menu_default` navigates toward a CONTINUE that doesn't exist in the tree — stale comment/behavior; focus moves to the profile chip instead. | `input_menu.c:571-579` |

---

## 6. Run Setup — `src/ui/ui_run_setup.c`, `src/input/input_menu.c`

Spec §2: arrows dimmed at index edges; seed field hidden when unchecked.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Stake and deck arrows never dim at index edges — both wrap.** Stake cycles 0↔7 with wrap; deck cycles via `FIND_UNLOCKED` which wraps past 14 (and skips locked decks). Arrow color only tracks focus (white when `hl==1`, dim otherwise), never the boundary. Spec §2 wants `←` dimmed at 0 and `→` dimmed at 7/14. | `input_menu.c:91-97` (stake wrap), `:120-126`, `:45-55` (deck wrap); `ui_run_setup.c:840-852` (focus-only dimming) |
| 2 | minor | **PLAY is not visually disabled for a locked stake** — `on_activate_start` silently returns; the button keeps full color. Fresh profile keeps stake 0 unlocked so "all stakes locked" is unreachable, but per-stake lock shows no PLAY feedback (only "(Locked)" on the stake name). | `ui_run_setup.c:591-597`, `input_menu.c:225-230` (silent return); no visual disable in `ui_update_run_setup_data` |
| 3 | minor | **Deck unlock state cached once per process.** `static int highest_stake_any = -2` is computed on first run-setup entry and never invalidated — win a run mid-session and decks 12–14 (which need `highest_stake_any >= 0/3/7`) stay locked until app restart. | `input_menu.c:29-36`, `:39-43` (DECK_UNLOCKED macro reads the stale static) |
| 4 | cosmetic | **"Seeded run" checkbox semantics absent** — the seed field is always visible/editable (CROSS toggles edit mode regardless of any checkbox); the checkbox is decorative. Spec §2 "unchecked: field hidden". | `ui_run_setup.c:516-519` (decorative checkbox), `:523-561` (always-drawn field), `input_menu.c:199-204` (CROSS toggles edit) |
| 5 | cosmetic | Continue tab never shows when save data exists AND tab not active is dimmed (`0xAA…`) — active-tab Continue is bright white; OK. No gap. | — |

---

## 7. Game Over — `src/screen/endgame.c`, `src/game_state.c`

Spec §9: seed always shown.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Default runs never persist a seed.** `game_start_run` seeds the RNG from `run.seed` or `time(0)` but never writes the generated seed back — default runs keep an empty `run.seed`, so the game-over panel shows a bare `"Seed "` line. Spec §9 "every run generates a seed, always visible". (Pause correctly hides the empty line per §15, so the two spec sections conflict; game-over is the violated one.) | `game_state.c:291-297` (RNG seeded, seed not stored); `endgame.c:206-208` (empty `"Seed %s"`); `pause.c:71-75` (hides empty — correct per §15) |

---

## 8. Stats — `src/screen/stats.c`, `src/input/input_menu.c`

Spec §8: never-played → all stats 0 (not "—").

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Zero stats render "—" instead of "0".** Fresh profile: Best Hand, Highest Round, Highest Ante, Most Played all fall back to `\u2014`. Spec §8: "Best hand $0: shown as '0' not '—'" (and §12 extends "never —" to all score surfaces). Most Money correctly shows "$0". | `stats.c:129-138` (Best Hand), `:143-146`, `:151-154` (Round/Ante), `:158-165` (Most Played) |
| 2 | minor | **"Card Stats" button is dead.** Focusable stub whose `on_activate` only prints; the STATS sub-stage has no dedicated input handler, so CROSS falls through to the legacy 7-button `game_input_update_menu_cross` which acts on a stale `highlighted_item` (currently harmless — hl stays 0 — but a latent footgun: hl==1 with save data would load the run). | `stats.c:105-108, 237-245`; `input_menu.c:947-954` (fall-through), `:773-805` (legacy handler) |

---

## 9. High Scores — `src/ui/ui_high_scores.c`

Spec §12: deck column overflow → scrollable (12 visible), arrows dimmed.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Deck column capped at 12 rows with no scroll mechanism** — rows 13–15 are simply never shown when all decks have scores; no arrows, no scroll input (the handler only closes on X/O). Spec §12 wants a scrollable 12-row window with dimmed-at-bounds arrows. | `ui_high_scores.c:11` (HS_DECK_VISIBLE=12), `:53` (cap), `:41-80` (no windowing); `input_menu.c:262-270` (close-only input) |

---

## 10. Pause — `src/input/input_pause.c`, `src/screen/pause.c`

Spec §15: settings sub-overlay; Exit Game (#645 follow-up).

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Pause settings sub-overlay is view-only** — only CIRCLE is handled; UP/DOWN/CROSS do nothing, so settings can't be changed from pause. (Carried over from #645 audit — not yet fixed.) Exit Game now correctly calls `hal_kernel_exit_game()` ✓. | `input_pause.c:14-22` (CIRCLE only); `pause.c:103-109` (draws settings, no input) |

---

## 11. Cash Out — `src/ui/ui_cashout.c`

Spec §10: no remaining hands → "Hands: $0" shown.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | cosmetic | **Zero-value rows are hidden instead of shown as "$0"** — `pb_visible_when_gt0` hides Hands/Interest/Jokers rows at 0. Spec §10: "Hand bonus shows $0 (0 × $1 = $0)". | `ui_cashout.c:29-31` (`visible = *ref > 0`) |

---

## 12. Collection — `src/ui/ui.c`

Spec §1/§7: empty collection → all locked.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Non-joker categories are always unlocked.** Decks, Vouchers, Enhanced, Seals, Editions, Booster Packs, Tags, Blinds hardcode `discovered = true` in the list builder — a fresh profile shows them all unlocked while only jokers/tarots/planets/spectrals respect discovery. Spec §1: "All items show locked state in every category". Likely intentional (only joker-family discovery is persisted) — flag for a product call. | `ui.c:1851-1990` (`discovered = true` at `:1857, 1871, 1881, 1891, 1899, 1916, 1932, 1944`) |
| 2 | cosmetic | Empty-category `max_page` math yields `Pg 1/0` / page -1 if any category ever has 0 items — currently unreachable (all 12 categories have ≥ 4 items); latent only. | `ui.c:1770-1774` |

---

## 13. Profile — `src/ui/ui.c`, `src/ui/ui_menu.c`, `src/save.c`

Spec §13: empty name → P1/P2/P3 fallback; active marker; rebuild on change.

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **No P1/P2/P3 fallback for empty names.** `profile_load` zeroes the whole struct on a missing/corrupt `profileN.dat` (so switching to a never-created slot empties its name), and both the menu chip and profile overlay render the raw (now-empty) name. `game_profiles_init` names are correct until a failed `profile_load` overwrites them — and the emptied name gets persisted by `profile_sync_from_run`. | `save.c:723-726` (memset on missing file); `ui_menu.c:299-300` (no fallback); `ui.c:2598` (raw name in overlay label); `save.c:768-807` (persists empty name) |
| 2 | minor | **Main-menu profile label goes stale after switching profiles** — built once at menu build; switching profiles returns to MENU_DEFAULT without rebuilding the tree → chip still shows the old profile. | `ui_menu.c:299-311` (label set at build); `input_menu.c:508-523` (switch → `game_return_to_main_menu`, no rebuild) |

Active-profile marker + focus sync are implemented ✓ (#645 phase-2 fixes landed).

---

## Recommended Phase 2 Implementation Order

1. **Shop buy-path validation (blocking)** — guard `game_shop_buy_highlighted_item` (and `game_buy_booster`) against `highlighted_item < 0` / `!available`; guard the `SHOP_SINGLES` entry points (`input_shop.c:25-27, 66-68, 275-279`) so a sold-out shop never lands on `-1`. One bounds check in `game_shop_buy_highlighted_item` fixes all vectors; the nav-side guards are belt-and-braces.
2. **Settings sanitize on corrupt paths (blocking)** — call `game_settings_sanitize(&g_settings)` after the memset in the three corrupt branches (`game_settings_load.c:230-242, 271-284, 307-317`). Two-line fix; the function already exists.
3. **In-game money box (minor, highest-visibility)** — make the sidebar read `g_game_state.economy.wealth` directly (or update `g_shop_display_wealth` in `game_start_ingame`/`game_restart_game`).
4. **Boss-blind skip (minor)** — block `BLIND_SKIP` navigation on the boss blind (`input_game.c:458-464`) to match the hidden button.
5. **Stale `highest_stake_any` (minor)** — recompute per frame or invalidate after a run ends; decks 12–14 unlock mid-session.

Worth **documenting as intentional** (no fix): §1 menu CONTINUE redesign (Continue lives in run-setup tabs with correct no-save gating — remove the dead `menu_on_continue`/action-50 code instead), §12 collection non-joker "always unlocked" (pending product call), §11 cash-out row-hiding (spec vs. Balatro actual: Balatro hides zero rows too).
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
