---
type: doc
status: done
area: project
tags: [screens,645]
---

# Screen Spec Audit — #645 (High Scores / Profile / Credits / Pause / Run Info)

**Auditor:** ui-ux-designer
**Date:** 2026-08-06
**Issue:** #645 — misc: high scores, profile, credits screens not covered by specs
**Scope:** Spec-vs-implementation audit. No implementation code was modified (phase 2 will implement).
**Severity:** **blocking** = screen broken/blank or spec-mandated element missing | **minor** = wrong behavior/data or spec deviation | **cosmetic** = polish/size/spacing

Specs: `docs/design/specs/high-scores.md`, `profile.md`, `credits.md`, `pause-overlay.md`, `run-info.md`. Edge states: `docs/design/edge-states.md` §12-16.

---

## Summary

| Screen | Blocking | Minor | Cosmetic | Verdict |
|--------|:---:|:---:|:---:|---------|
| High Scores | 2 | 3 | 1 | **Blank screen** — builder never wired |
| Run Info | 1 | 2 | 1 | **Broken layout** — content outside modal |
| Pause | 0 | 2 | 1 | Usable; 2 behavior gaps |
| Profile | 0 | 3 | 2 | Usable; focus/active-marker polish |
| Credits | 0 | 2 | 2 | Usable; dead duplicate code |
| **Total** | **3** | **12** | **7** | |

---

## 1. High Scores — `src/ui/ui_high_scores.c`

Spec: `docs/design/specs/high-scores.md`

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | **blocking** | **Builder never called → blank screen.** `ui_high_scores_draw()` draws `g_high_scores_panel`, which is only set by `ui_build_high_scores()` — never invoked anywhere. The sub-stage renders an empty modal (backdrop + blank 440×250 panel via `ui_create_subpage_draw(NULL)`). | `ui_high_scores.c:34` (definition only), `:96` (draws NULL panel); `menu.c:233-234` dispatches `GAME_SUBSTAGE_MENU_HIGH_SCORES` → `ui_high_scores_draw()`; input handler only closes (`input_menu.c:262-270`) |
| 2 | **blocking** | **Content hosted on shared `g_overlay_root`** — the overlay system destroys all overlay children on `ui_show_overlay()`/`ui_hide_overlay()` and on profile/collection overlay use, wiping the high-scores panel. Spec requires a dedicated subpage root. | `ui_high_scores.c:88` (`ui_add_child(g_overlay_root, panel)`); `ui.c:1373,1401` (overlay teardown) |
| 3 | minor | **3 of 9 records never shown** — `best_total_score`, `win_streak`, `total_wins` exist in `struct HighScores` but have no row. | `game_types.h:1389-1400`; `ui_high_scores.c:42-76` (only 6 rows) |
| 4 | minor | **No per-deck breakdown.** `best_deck_score[15]` is collapsed into a single "Best Deck:" line; spec targets a per-deck list column. | `ui_high_scores.c:11-27` |
| 5 | minor | **No two-column layout / panel too small** — 340×180 vs spec 360×244; single stacked label list. | `ui_high_scores.c:35` |
| 6 | cosmetic | Empty-state handling is actually correct (`"Best Deck: —"` + zero defaults) — good. | `ui_high_scores.c:10,24` |

---

## 2. Run Info — `src/screen/runinfo.c`

Spec: `docs/design/specs/run-info.md`

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | **blocking** | **Content attached to the root ZSTACK, not the modal VBOX.** Summary lines, separator, header, and scroll table are `ui_add_child(g_runinfo_root, …)` — only title + close go into `modal`. ZSTACK children lay out at the stack origin (top-left) and overlap the centered panel and its "Poker Hands" title. The panel ends up near-empty with the table floating over it. | `runinfo.c:38,45,53,88,138` vs `:142` (close into modal); ZSTACK layout in `ui.c:353-378` |
| 2 | minor | **No scroll-boundary affordance** — no ▲/▼ arrows dimmed at bounds; table rows aren't focusable so there's no visual position cue when the close button gains focus. | `runinfo.c:89-137` (rows not focusable); focus only on `userdata==3000` (`runinfo.c:205-208`) |
| 3 | minor | Scroll range/`hand_idx` math is correct (12 hands, 10 rows, 2 steps, skips NONE) — no fix needed; listed to confirm spec conformance. | `runinfo.c:190`; `input_game.c:997` |
| 4 | cosmetic | Modal contains only title + close (consequence of gap 1); once fixed, table inherits panel padding/scroll clipping for free. | — |

---

## 3. Pause — `src/screen/pause.c`, `src/input/input_pause.c`

Spec: `docs/design/specs/pause-overlay.md`

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **"Exit Game" does not exit** — sets MENU stage + `menu_ticks=0`, duplicating "Main Menu" instead of calling `hal_kernel_exit_game()`. Spec requires real exit (or drop the item). | `input_pause.c:50-53` |
| 2 | minor | **Settings sub-overlay is view-only** — `g_pause_show_settings` draws `ui_settings_draw()`, but input only handles CIRCLE (back); UP/DOWN/CROSS do nothing, so the player cannot change any setting from the pause. Wire settings input or remove the item. | `pause.c:103-109`; `input_pause.c:14-21` |
| 3 | cosmetic | Focus restore after settings returns to "Settings" (index 1) — reasonable, but re-entering pause always lands on "Continue" (index 0), which is correct per spec. | `pause.c:95`; `game_input.c:83` |
| 4 | cosmetic | Seed line hides when empty — correct per edge-states §15. Footer "[X] Select [O] Back" present. | `pause.c:50` |

---

## 4. Profile — `src/ui/ui.c`, `src/input/input_menu.c`

Spec: `docs/design/specs/profile.md`

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Tree focus never synced to `highlighted_item`.** Builder doesn't call `ui_build_focus_list`/`ui_focus_first_visible`; input handler doesn't set `g_focused_node`. The blue-button highlight won't track the d-pad unless it happens to align with the legacy focus map. | `ui.c:2573-2625`; `input_menu.c:493-531` |
| 2 | minor | **No active-profile marker** — all three slots use the same `COLOR_BALATRO_BLUE`; spec adds a brighter fill + left-edge marker for `g_settings.profile`. | `ui.c:2605` |
| 3 | minor | **"Best:%d" uses `high_score_hand`** — ambiguous field (int). Verify intent (best hand score vs best hand index); spec targets explicit "W / Best" semantics. | `ui.c:2604`; `game_types.h:1196` |
| 4 | cosmetic | `min_h=26` vs spec 30; buttons slightly cramped for the `%s W:%d Best:%d` label. | `ui.c:2607` |
| 5 | cosmetic | Rebuild trigger only watches `wins`/`active_profile`, not name or other stat changes. | `ui.c:2634-2646` |

---

## 5. Credits — `src/screen/credits.c`

Spec: `docs/design/specs/credits.md`

| # | Severity | Gap | Evidence |
|---|:---:|-----|----------|
| 1 | minor | **Duplicate builder dead code** — `ui_build_credits()` (overlay-root variant) is never called; `game_draw_credits()` always uses `ui_build_credits_legacy()`. Two divergent trees to maintain. | `credits.c:16,73,129-135` |
| 2 | minor | **Dead input handler** — `game_input_update_credits()` (always returns to menu) is never called; real input uses `game_input_update_menu_credits()`. Footgun if wired accidentally. | `credits.c:124-127`; `input_menu.c:821-845` |
| 3 | cosmetic | Line `min_h` differs between the two builders (12 vs 14) — another symptom of the duplication. | `credits.c:47,102` |
| 4 | cosmetic | UP/DOWN `ui_navigate()` against a single-focusable tree — harmless no-op, acceptable per spec. | `input_menu.c:826-829` |

---

## Recommended Phase 2 Implementation Order

1. **High Scores** (blocking ×2) — wire `ui_build_high_scores()` into the draw path, move host to a dedicated root, add remaining fields + per-deck column. Highest visibility: currently a blank screen.
2. **Run Info** (blocking ×1) — move summary/separator/header/scroll into the `modal` VBOX. Small diff, restores the panel's content containment and scrolling.
3. **Pause** (minor ×2) — decide Exit Game semantics (`hal_kernel_exit_game()` vs remove item) and wire settings sub-overlay input (or drop the item). Needs a product call first.
4. **Profile** (minor ×3) — sync tree focus to `highlighted_item`, add active-profile marker, verify `high_score_hand` semantics.
5. **Credits** (minor ×2) — delete dead builders/handlers, keep one path.

Ordering rationale: blocking screen-content bugs first (1-2), then behavior gaps that need a decision (3), then focus/visual polish (4-5).
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
