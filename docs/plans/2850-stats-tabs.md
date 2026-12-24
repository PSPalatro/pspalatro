# Plan: #2850 — the stats tabs

**Current** — the plan being implemented for the stats half of #2850.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2850
**Primary source:** `tools/prototype/options-text-d1.html` (approved)

## Goal

`screen/stats.c` shows four tabs — **Records**, **Completion**, **Cards**, **Hands** — with the
containers and 11 px type already used by the settings screen.

## Order

1. **Tab state.** `static int g_stats_tab;` 0–3. `stats_goto_view()` becomes `stats_goto_tab()`;
   the existing views map as `0 = Records`, `1 = Cards`, `2 = Completion` (it already holds the
   progress totals), and `3 = Hands` is new. Keep the sticker grid reachable from Completion.
2. **Strip.** Copy `build_tab_bar()` from `ui_settings.c`: four red/tile buttons, `L`/`R` chips at
   the ends, red underline under the active tab. The chips are already the landed shape
   (`0f0e0a53`).
3. **Input.** In `game_input_update_menu_stats`, add L/R → `stats_goto_tab(g_stats_tab ± 1)` with
   wrap, beside the existing UP/DOWN navigation. L/R must not also move the focus list.
4. **Records.** 3 × 2 `ui_zstack` tiles, 124 × 42 at 420 wide: 9 px label, 22 px value. Data is all
   in `g_high_scores` and `g_profiles` today.
5. **Completion.** Six rings. `stats_ring(cx, cy, r, pct, colour)` draws 36 dot-quads at
   `cos/sin` positions — no rotation primitive needed, and dots suit the pixel art. Three collection
   rings (cards, jokers, vouchers) over three ten-segment bars (challenges, stickers, decks), all
   from the totals the save already carries.
6. **Cards.** Five slots (30 × 40) + a detail card. **Data gap:** the save keeps one
   `most_played_hand`, not per-card play counts. Until the field exists, show the type and its
   collection count and label the tab honestly; do not invent play counts.
7. **Hands.** Six cards, one bar each, so the focus ring encircles the value with the bar.
8. **Goldens.** Re-record stats and the five subpages — every one moved in this ticket.

## Decisions already taken

- Panels are as wide as their content: menus 220–300, charts 420.
- Rows 21 px, detail cards 46 px, buttons 26 px.
- Gold Back everywhere; red is an action on the page.
- No text without a container.

## Out of scope

- The per-card play counts and per-item completion flags (a save-format change; its own ticket).
- Re-recording goldens for screens this ticket did not touch.
