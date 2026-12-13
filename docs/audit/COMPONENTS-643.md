---
type: doc
status: done
area: project
tags: [components,643]
---
> **Citations are as-of the audit date below.** This is a point-in-time record: several of the
> `file:line` references name code that has since moved or been removed, which is the finding
> being recorded rather than a stale reference. `tools/audit_citations.py` flags them as
> OUT-OF-RANGE for exactly that reason.


# Component Library Audit — #643 (All Screens vs `docs/design/component-library.md`)

**Auditor:** ui-developer
**Date:** 2026-08-06
**Issue:** #643 — component library audit
**Scope:** Spec-vs-implementation audit of every screen against the 10 standard patterns in `docs/design/component-library.md`. RESEARCH ONLY — no implementation code was modified (phase 2 will implement). No PPSSPP run (per task instructions); color claims below are deterministic byte-order math against the documented ABGR pipeline (`graphics.c:559`, `colors.h:5`), each flagged for visual confirmation.
**Severity:** **blocking** = violates a hard spec property / breaks the pattern contract | **minor** = visible deviation, functionally fine | **cosmetic** = style/size drift

Patterns: (1) standard action button, (2) standard modal panel, (3) standard backdrop, (4) standard title, (5) standard back button, (6) tab bar, (7) carousel, (8) slider, (9) checkbox, (10) progress bar.

---

## Summary

| Screen | Blocking | Minor | Cosmetic | Verdict |
|--------|:---:|:---:|:---:|---------|
| Main Menu (`ui_menu.c`) | 0 | 2 | 2 | Usable; focus-border + color drift |
| Options modal (`ui_menu.c`) | 0 | 1 | 1 | Sub-min-size modal; blue-tinted buttons |
| Run Setup (`ui_run_setup.c`) | 0 | 3 | 2 | Usable; back-button + tab/arrow drift |
| Settings (`ui_settings.c`) | **1** | 3 | 1 | Slider/arrows/tab-bar contract breaks |
| High Scores (`ui_high_scores.c`) | 0 | 1 | 0 | Conformant post-#645; color-constant issue |
| Stats (`stats.c`) | 0 | 3 | 0 | Progress-bar + color deviations |
| Credits (`credits.c`) | 0 | 1 | 1 | Conformant; raw-hex text colours |
| Challenges (`ui_challenges.c`) | 0 | 2 | 1 | Back button not standard; dual builders |
| Collection (`ui.c` / `draw_ui.c`) | 0 | 0 | 0 | Conformant |
| Profile (`ui.c`) | 0 | 0 | 0 | Conformant (post-#645) |
| Blind Select (`blinds.c`) | **1** | 2 | 1 | SELECT/skip render blue, not orange/red |
| Shop (`shop.c` + `ui_shop.c`) | 0 | 2 | 1 | Next-Round colour class; dead second builder |
| Booster (`booster.c`) | 0 | 1 | 1 | No modal; plain title; skip 80px wide |
| In-game HUD (`ingame.c` + `sidebar.c`) | **1** | 1 | 1 | DISCARD/sort buttons wrong channel |
| Cash Out (`ui_cashout.c`) | 0 | 2 | 0 | Panel fill ≠ standard modal; raw hex |
| Run Info (`runinfo.c`) | 0 | 0 | 0 | Conformant (post-#645) |
| Pause (`pause.c`) | 0 | 2 | 0 | All buttons primary; panel < min height |
| End Game (`endgame.c`) | 0 | 1 | 1 | Red overlay on win too; shadow colour |
| **Totals** | **3** | **26** | **13** | |

Cross-cutting: **ABGR/RGB colour-constant family** (blocking, affects ~8 screens), **double-drawn backdrop + fixed 440×250 procedural panel** (minor, affects every subpage).

---

## 1. Blocking — RGB/ABGR swapped colour constants (systemic)

The graphics pipeline is documented ABGR (`graphics.c:559`, `graphics_make_color` packs `(A<<24)|(B<<16)|(G<<8)|R`; `types.h` G.C.* constants carry explicit `RGB(...)` comments and verify). Every constant with an explicit hex comment renders exactly as documented (`COLOR_QUIT_RED 0xFF4242CF → #CF4242` ✓, `COLOR_PLAY_BLUE 0xFF9E5710 → #10579E` ✓, `COLOR_SHOP_RED 0xFF2424D4 → #D42424` ✓, `COLOR_RED_BUTTON 0xFF8080FF → #FF8080` ✓). Every constant commented only with a colour **word** is written in RGB byte order and renders R/B-swapped:

| Constant / literal | Value | Renders | Says | Used at |
|---|---|---|---|---|
| `COLOR_BUTTON_PRIMARY` | 0xFF55AADD | **#DDAA55 amber** | "Blue — confirm/primary" | `pause.c:39` (all 5 buttons), `ui_common.c:143` (New Run), `ui_def.c` |
| `COLOR_BUTTON_DANGER` | 0xFFCC5555 | **#5555CC blue** | "Red — destructive/quit" | (only def; unused) |
| `COLOR_BLIND_RED` | 0xFFFF4444 | **#4444FF blue** | "blind score text" | `ui_high_scores.c:148` (Best Hand), `ui_run_setup.c:426` (Red stake chip) |
| `COLOR_PLAY_GREEN` | 0xFF2E8B57 | **#578B2E olive** | "Play hand button" | `ingame.c:234,340` (PLAY) |
| `COLOR_DISCARD_RED` | 0xFF8B2020 | **#20208B dark blue** | "Discard button" | `ingame.c:240,348` (DISCARD) |
| `COLOR_BUTTON_SORT` | 0xFF4A6A8A | **#8A6A4A brown** | "Sort button" | `ingame.c:228-231` (Rank/Suit) |
| `COLOR_SKIP_BUTTON` | 0xFF663333 | **#333366 dark blue** | "Skip blind button" | `blinds.c:233,573` |
| `COLOR_REROLL_DIM` | 0xFF553333 | **#333355 blue** | "unaffordable" | `shop.c:1071` |
| `0xFFFF4444` (inline) | — | **#4444FF blue** | "Red fill" | `ui_settings.c:125` (screenshake slider), `stats.c:13` STATS_RED, `draw_core.c:731,744` (FPS meter) |
| `0xFFF08A00` (inline) | — | **#008AF0 blue** | "orange (active)" | `blinds.c:542` (SELECT active) |
| `0xFFCC4444` / `0xFFCC5555` (inline) | — | **#4444CC / #5555CC blue** | "red" | `ui_menu.c:138,145` (Options Stats/Credits), `stats.c:238` (Card Stats) |

Spec contract broken by this family:
- **Pattern 8 slider — fill must be Red (`COLOR_BLIND_RED`)** → renders blue (`ui_settings.c:125`).
- **Pattern 1 danger button — Skip Blind / Exit must be red** → renders blue (`blinds.c:573`, `colors.h:39`).
- Balatro colour identity: in-game DISCARD renders dark blue instead of red; blind SELECT active renders blue instead of orange.

The `ui_run_setup.c` PLAY (`0xFFFF8C00 → #008CFF` ✓) and Back (`0xFF00AAFF → #FFAA00` ✓) literals are correctly authored ABGR — proof the pipeline is right and these specific constants/literals are wrong.

**Severity: blocking** (hard spec properties violated; deterministic math, but confirm with a screenshot in PPSSPP before/after — see Slice 1).

---

## 2. Minor gaps

| # | Screen | Gap | Evidence |
|---|--------|-----|----------|
| M1 | All subpages | **Double-drawn backdrop.** `ui_create_subpage_draw()` draws a procedural full-screen backdrop, then `ui_draw(root)` draws the tree's own backdrop node (`ui_create_subpage_root()` adds one). Two 0x88000000 layers ≈ 78% black vs spec 53%. | `ui_common.c:190-195` + `:78-83`; drawn via `ui.c:570-578` |
| M2 | All subpages | **Fixed 440×250 procedural panel overrides per-screen modal sizes.** Pause (280×192), stats (360×210), credits (320×h), profile (280×h) etc. all render as the 440×250 procedural panel; the tree panel node draws only its same-colour fill + shadow lip on top. Per-screen panel sizes are visually nullified. | `ui_common.c:199-219` vs `pause.c:14-15`, `stats.c:268`, `credits.c:27` |
| M3 | Pause | **All 5 buttons use `COLOR_BUTTON_PRIMARY`** — Exit Game should be danger red, Restart/Main Menu secondary. Even after the constant fix, no differentiation. | `pause.c:37-44` |
| M4 | Pause | Panel height 192 < spec min 220. | `pause.c:15` |
| M5 | Pause | Settings sub-overlay view-only (known from #645 — carried over). | `pause.c:103-108`, `input_pause.c:14-21` |
| M6 | Run Setup | Back button hand-rolls `0xFF00AAFF → #FFAA00` instead of `COLOR_BACK_AMBER`/`COLOR_BACK_ORANGE` helper; PLAY hand-rolls `#008CFF` instead of `COLOR_PLAY_BLUE`. Three different "primary blues" and two "back oranges" exist across screens. | `ui_run_setup.c:236,252,988-989`; `ui_common.c:124` |
| M7 | Run Setup | **Tab bar is 3 red-filled buttons at h=14** (spec pattern 6: text tabs, 20px, active red underline, inactive grey). Underline exists (`draw_tab_underline`, correct red `#FF2E16`) but the tab styling differs. | `ui_run_setup.c:73-84,263-295`; `position_nodes` h=14 (`:654-660`); `:476-483` |
| M8 | Run Setup / Settings | **Carousel arrows missing/wrong.** Settings `draw_carousel` draws value + dots only — no ← → arrows at all. Run Setup uses `<`/`>` text labels (grey/white, `COLOR_TEXT_DIM`), not red arrows per spec pattern 7. | `ui_settings.c:65-93`; `ui_run_setup.c:105-122` (`rs_arrow_l/r`) |
| M9 | Run Setup | **Checkbox deviates:** 14×14 filled square (spec: 12×12 white check mark); "on" = seed-edit focus, blue `COLOR_ACCENT_BLUE`/off `COLOR_DARK_GREY_2` — matches issue-brief "blue on / grey off" but not spec doc §5. Product call on which is canonical. | `ui_run_setup.c:516-519,768` |
| M10 | Settings | **Tab bar has no active underline/triangle** — active tab is red bg + white text + 1px border (`COLOR_NEW_RUN_RED`), inactive is dimmed red bg. Spec: white text + red underline, inactive grey text. | `ui_settings.c:250-257` |
| M11 | Stats | **Progress bars:** fill `COLOR_BALATRO_BLUE` (spec `COLOR_STATS_BLUE`), bg `COLOR_PANEL_BG` (spec `COLOR_DARK_GREY_2`), variable width (min 50 + expand) vs fixed 80×10. | `stats.c:21-40,87-90`; `ui_common.c:51-63` |
| M12 | Stats | Local `STATS_RED/ORANGE/YELLOW` #defines duplicate named constants and re-use the broken 0xFFFF4444 (renders blue). | `stats.c:13-15` |
| M13 | Stats | Panel 360×210 < spec min height 220. | `stats.c:268,287` |
| M14 | Blind Select | SELECT active button renders #008AF0 blue (comment says orange) — see Blocking family. Skip Blind renders dark blue, not danger red. | `blinds.c:542,233` |
| M15 | Blind Select | Blind card buttons min_w=90 (spec min 100) and text 1.0 (spec 0.75) — small-target deviation. | `blinds.c:96` |
| M16 | Shop | **Next Round uses `COLOR_SHOP_RED`** (danger class) for a primary advance action (spec: primary blue/orange). Reroll correctly green. | `shop.c:874-890`; `ui_shop.c:332` |
| M17 | Shop | **Dead second builder** `ui_shop.c` (`ui_shop_draw`) — removed from draw path (`draw_core.c:845`), kept only for the debug layout dump (`debug_log.c:757`). Two divergent shop trees to maintain. | `draw_core.c:845`; `debug_log.c:750-757` |
| M18 | In-game | In-game blind progress bar hand-rolled direct draw (`ingame.c:731-776`) — not the pattern-10 component, but a distinct element (blind progress); listed for completeness, no fix needed. | `ingame.c:731` |
| M19 | Cash Out | **Panel fill = `COLOR_DARK_GREY` (0xFF666666) vs standard modal 0xFF413B2B** — cashout renders visibly lighter than every other modal. Shadow explicitly 0x90000000 (the only screen that sets it — see C4). | `ui_cashout.c:68-71` vs `ui_common.c:94` |
| M20 | Cash Out | Joker breakdown lines use raw hex `0xFFFF8844` — duplicates `COLOR_STAKE_ORANGE`. | `ui_cashout.c:161-203` |
| M21 | Challenges | Back button is a plain `ui_label("Back")` — not the standard amber back button (pattern 5 broken on this screen). | `ui_challenges.c:66-74` |
| M22 | Challenges | ~~Dual builders (overlay path `ui_build_challenges` + legacy path `ui_challenges_draw`), like credits pre-#645.~~ — **resolved**: #1334 made the router the single owner (one builder `ui_build_challenges` + draw-only `ui_challenges_draw`); the leftover overlay-guarded updater was the only duplicate and is now the one reconcile owner (#2454). | `ui_challenges.c` |
| M23 | Options | Modal 180×125 < spec min 280×220; hand-rolled panel draw (`draw_options_panel_border`) instead of `ui_create_subpage_panel`. | `ui_menu.c:108-110,81-88` |
| M24 | Booster | Skip button 80×20 (spec min 100×20); "Choose 1" is a plain label, not standard title. Full-screen takeover so no modal panel is legitimate. | `booster.c:54-59,26-29` |
| M25 | Main Menu | Focus border absent on menu buttons (only scale-pulse hover, `menu.c:171-186`); spec standard button needs 1px white focused border. `ui_button()` default border=0, MK_BTN doesn't set it. | `ui.c:780-790`; `ui_menu.c:252-259` |
| M26 | Global | `TEX_BUTTON_BEVEL` created (`draw_core.c:455`) but never used — standard button bg is flat rounded rect, not the spec bevel 9-slice. | `graphics_api.h:121`; `draw_core.c:455` |
| M27 | Global | Dead trees: `ui_game.c` (`ui_game_draw` commented out `draw_core.c:835`) and `ui_shop.c` — see M17. | `draw_core.c:835,845` |

---

## 3. Cosmetic gaps

| # | Gap | Evidence |
|---|-----|----------|
| C1 | Standard title uses text_size 1.0f vs spec 1.2f. | `ui_common.c:110` |
| C2 | ~~Subpage panel shadow defaults to 0x60000000 (ui.c:560) vs spec 0x90000000; only cashout sets `shadow_color`.~~ — **resolved in #2460**: the shared builder now sets the spec's 0x90000000, so every subpage gets it. | `ui_common.c:90`; `ui_cashout.c:85` |
| C3 | Endgame red 50% full-screen overlay drawn for **both** YOU WIN and GAME OVER (win gets a red tint; Balatro win is blue-ish). Also stacks with the double backdrop. | `endgame.c:235-236` |
| C4 | Main menu buttons 106×36 / text 0.65 vs spec 100×20 / 0.75; scale pulse 1.05 vs spec 1.03. | `ui_menu.c:244,253` |
| C5 | Run Setup white desc badges use raw `0xFFFFFFFF`/`0xFF222222`. | `ui_run_setup.c:140,146` |
| C6 | Credits text colours are raw hex (`0xFFDDDDDD` etc.) instead of `COLOR_*`. | `credits.c:33-44` |
| C7 | Booster `ui_update_booster_open` mutates `n->type` at runtime (UI_IMAGE ↔ node reuse) — fragile but functional. | `booster.c:102` |
| C8 | ~~Challenges rows are text labels (min_h=8) rather than standard buttons — sparse hit areas.~~ — **resolved in #2454**: rows are standard action buttons (min 100×20, component-library §1), two columns so all 20 fit the modal. | `ui_challenges.c` |
| C9 | High-scores "X / O to close" hint in `COLOR_DARK_GREY_2` (reads as disabled). | `ui_high_scores.c:177` |
| C10 | Options modal button colours are both blue family (`0xFF663333`→#333366, `0xFFCC4444`→#4444CC) — no class distinction between Settings/Stats/Credits. | `ui_menu.c:131-150` |
| C11 | Main-menu version label ("v0.13") and language row are hardcoded positions — fine, no component contract. | `ui_menu.c:222-332` |
| C12 | ~~Cashout bottom-sheet anim_off_y math: `cash_out_panel_y` tween not wired~~ — **resolved in #2461**: the tween *was* driven (`CASHOUT_RISE`, 100→160 over 24 frames) but the offset was written on the screen's no-fill ZSTACK root, and `anim_off_y` is per-node — nothing moved. It is now stamped on the panel subtree, and the sign is `160 - y` (a rise from below) rather than `y - 160` (a drop from above, title off screen). | `ui_cashout.c`, `ui.c` (`ui_offset_subtree_y`) |
| C13 | ~~In-game PEEK DECK chip is direct-draw (72×18, radius 3)~~ — **resolved in #2431**: the chip was removed because it drew over the deck pile; peek is L-trigger, or focus the deck (RIGHT from the rightmost hand card) and press CROSS. | `src/screen/ingame.c` |

---

## 4. Conformant (checked, no action)

- **Backdrop pattern 3**: every overlay/subpage uses `OVERLAY_BACKDROP_COLOR` at layer 10 (double-draw issue M1 aside) — booster, cashout, run setup, settings, options, profile, collection, challenges.
- **Modal panel pattern 2**: `ui_create_subpage_panel()` matches charcoal/corner 6/shadow 4/border 1 spec (except C2 shadow colour, M19 cashout, M2 size override).
- **Title pattern 4**: subpages use `ui_create_subpage_title` (High Scores, Stats, Credits, Challenges, Run Info, End Game, Pause, Profile).
- **Collection, Profile**: fully standard post-#645 (active-profile marker `ui.c:2616-2624`, focus sync `:2672+`).
- **Run Info**: content now inside modal (`runinfo.c:38-142`) — the #645 blocking bug is fixed.
- **High Scores**: fixed post-#645 — dedicated root, two-column layout, 360×244 panel, all 7 records + deck rows (`ui_high_scores.c:109-185`).
- **Sidebar** (spec §2 sidebar/sub-box/money box): unified hybrid builder, baked texture + runtime text — conformant (`sidebar.c`).
- **Blind panels**: baked textures + overlaid runtime text = spec "hybrid" generation (`blinds.c:121-155,720-734`).

---

## 5. Recommended Phase 2 Slice Order

Ordering: colour-correctness first (touches every screen), then the shared modal chrome (touches every subpage), then per-screen polish. Each slice is one work session.

| # | Slice | Scope | Size |
|---|-------|-------|------|
| S1 | **Colour-constant sweep (blocking family)** | Fix ABGR order in `colors.h` (`COLOR_BUTTON_PRIMARY`, `COLOR_BUTTON_DANGER`, `COLOR_BLIND_RED`, `COLOR_SEL_DOT_RED`, `COLOR_PLAY_GREEN`, `COLOR_DISCARD_RED`, `COLOR_BUTTON_SORT`, `COLOR_SKIP_BUTTON`, `COLOR_REROLL_BG/DIM`) + inline literals (`ui_settings.c:125`, `blinds.c:542,547`, `stats.c:13-15`, `draw_core.c:731,744`, `ui_menu.c:131-150`, `ui_cashout.c:161-203`, `stats.c:238`). Add one HOST_TEST asserting `COLOR_BUTTON_DANGER == RGBA_TO_PSP(204,85,85,255)` to lock the convention. **PPSSPP screenshot before/after** (pause, DISCARD, blind SELECT, settings slider). | ~30 min |
| S2 | **Shared subpage chrome** | `ui_create_subpage_draw`: (a) draw the procedural backdrop only when the root tree has no backdrop child (kills M1 double-backdrop); (b) size the procedural panel from the tree panel node (or skip it when the tree provides `no_fill=false` panel) so per-screen sizes take effect (kills M2). Verify every subpage (pause, endgame, high scores, stats, credits, challenges, profile, runinfo). | ~1 session |
| S3 | **Pause modal** | Differentiate button classes (Continue=primary, Restart/Main Menu=secondary, Exit=danger per pattern 1), panel min_h 220 (M3/M4). | ~20 min |
| S4 | **Settings components** | Add ←/→ arrows to `draw_carousel` (red after S1), slider to spec red fill + segments, active-tab red underline (pattern 6/7/8) (M8/M10). | ~1 session |
| S5 | **Stats progress bars** | `COLOR_STATS_BLUE` fill, `COLOR_DARK_GREY_2` bg, fixed 80×10; replace STATS_* #defines with named constants; panel min_h 220 (M11/M12/M13). | ~20 min |
| S6 | **Back button unification** | Define `COLOR_BACK_ORANGE` (#F08A00) or standardize on `COLOR_BACK_AMBER`; replace run-setup hand-rolled back (`0xFF00AAFF`) and challenges text-"Back" with `ui_create_subpage_back_button` (M6/M21). | ~1 session |
| S7 | **Dead code removal** | Delete `ui_game.c`; decide `ui_shop.c` (delete and stub the debug dump, or keep behind a `#ifdef` with a comment) (M17/M27). | ~20 min |
| S8 | **Run Setup tabs + arrows** | Tabs to 20px, spec underline styling, red triangle arrows (M7/M8). | ~20 min |

Ordering rationale: S1 fixes every screen's most visible wrongness in one small diff; S2 restores each screen's designed modal shape; S3-S6 are bounded per-screen component fixes; S7 is hygiene; S8 completes the run-setup polish. S1 needs a product decision first only if the "renders as computed" interpretation is disputed (see below).

---

## 6. Product calls (not implementation fixes)

1. **Colour family confirmation.** All flagged colours are deterministic ABGR math; confirm in PPSSPP that e.g. the in-game DISCARD button is currently dark blue before fixing. If some of these "wrong" colours are actually the intended look (e.g. endgame "New Run" as #DDAA55 amber is arguably close to Balatro's gold), the fix becomes a comment/spec correction instead of a value change.
2. **Modal fill canonical value.** Spec doc §2 says `COLOR_DARK_GREY` (#666666); issue brief and implementation use charcoal #413B2B. Pick one, define `COLOR_MODAL_PANEL`, repoint `COLOR_MODAL_BG`, and use it everywhere (kills the cashout M19 split).
3. **`COLOR_BLIND_RED` semantics.** Used for high-scores "Best Hand" and the run-setup Red stake chip. Intended red or the current blue?
4. **Skip Blind colour.** Spec pattern 1 says danger red; Balatro ships it grey. Which wins?
5. **Shop "Next Round" colour class** — currently red (danger class) for a primary action; Balatro is muted grey. Product call.
6. **Checkbox spec conflict** — issue brief "blue on / grey off" vs spec doc "white check mark 12×12". Pick one.
7. **Endgame win-screen overlay** — red 50% tint on YOU WIN; Balatro win uses a blue tone. Confirm intent.
8. **`ui_shop.c` fate** — delete (debug dump loses the AI layout view) vs keep-and-label.

---

## Notes

- All colour conclusions follow from `graphics.c:559` ("GU_PSM_8888 stores colours as 0xAABBGGRR"), `graphics_make_color` (`graphics.c:1112`), and the verified constants; no emulator was run per task constraints.
- Spec §8 ("all colours must use named COLOR_* constants, never raw hex") is violated at ~25 call sites (M20, C5, C6, S1 list) — the colour sweep should also replace them.
- `ui_create_subpage_*` helpers in `ui_common.c` are the intended "create standard components via helpers" mechanism from spec §8 — they're consistently used by subpages; the gaps are colour values and the shared draw chrome, not the helper architecture.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
