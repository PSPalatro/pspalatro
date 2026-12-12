---
type: doc
status: done
area: project
tags: [edge,states]
---

# Edge & Empty State Handling — PSPalatro

**Current** — Empty and edge state handling for every screen.
**Purpose:** What every screen looks like when data is at zero, max, or missing.

---

## 1. Menu

| State | Behaviour |
|-------|-----------|
| **No save data** | CONTINUE button hidden (only 6 of 7 buttons visible) |
| **All jokers locked** | Joker Grid shows 15 card backs per page |
| **Collection empty (0/150)** | All items show locked state in every category |

---

## 2. Run Configuration

| State | Behaviour |
|-------|-----------|
| **No save data** | Continue tab disabled (greyed out) |
| **Deck index at edge** | ← arrow dimmed at deck 0, → arrow dimmed at deck 14 |
| **Stake index at edge** | ← arrow dimmed at stake 0, → arrow dimmed at stake 7 |
| **Seeded run unchecked** | Seed field hidden |
| **Seeded run checked** | Seed input field appears |

---

## 3. Blind Select

| State | Behaviour |
|-------|-----------|
| **Blind at index 0** | ← wraps to last blind (3 total) |
| **Blind at index 2** | → wraps to first blind |
| **Boss blind defeated** | Shows next ante's 3 blinds |
| **Ante 8 boss (final)** | No "Next Round" — transitions to win screen |

---

## 4. In-Game

| State | Behaviour |
|-------|-----------|
| **No cards selected** | Play Hand disabled (grey), Discard disabled (grey) |
| **Cards selected** | Play Hand + Discard enabled, "N selected" shown in toolbar |
| **0 hands remaining** | "No Hands Left" overlay, auto-play or score check |
| **0 discards remaining** | Discard button disabled (grey) |
| **Money $0** | Money box shows "$0" |
| **Ante 1** | Starting ante |
| **Ante 8** | Final ante — boss blind only |

---

## 5. Shop

| State | Behaviour |
|-------|-----------|
| **All items purchased** | Shelf shows empty slots / "SOLD" placeholders |
| **Insufficient funds** | Item tiles dimmed (`#5D6265`), reroll disabled |
| **No voucher available** | Voucher slot hidden, nav skips to booster → nav |
| **No booster available** | Booster row hidden, nav skips items → voucher → nav |
| **Reroll cost > wealth** | Reroll button disabled, tooltip: "Sell to reroll?" |
| **Joker slots full (5/5)** | Buy joker shows "Joker Slots Full" prompt |
| **Voucher slots full (2/2)** | Voucher slot shows "Voucher Slots Full" label |

---

## 6. Booster Open

| State | Behaviour |
|-------|-----------|
| **Only 1 item** | Single card shown, no navigation needed |
| **Mega pack (choose 2)** | Select first item → item dims → select second → confirm |
| **All items face-down** | Revealing animation in progress (15 frames per item) |
| **Items fully revealed** | All cards face-up, ready for selection |

---

## 7. Collection

| State | Behaviour |
|-------|-----------|
| **Empty category (0/N)** | All slots locked (dark card backs) |
| **Full category (N/N)** | All slots unlocked, no notification dots |
| **Single page** | Pagination hidden (only 1 page) |
| **Page at start (1/10)** | ← arrow dimmed, → arrow active |
| **Page at end (10/10)** | ← arrow active, → arrow dimmed |

---

## 8. Stats

| State | Behaviour |
|-------|-----------|
| **Never played** | All stats show 0, progress bars at 0% |
| **Collection 0/340** | 0% progress bar |
| **Max collection (340/340)** | 100% progress bar, all items unlocked |
| **Best hand $0** | Shown as "0" not "—" |

---

## 9. Game Over

| State | Behaviour |
|-------|-----------|
| **1st round defeat** | Round: 1, Ante: 1, minimal stats |
| **Deep run defeat (Ante 8)** | All stats populated, best hand set |
| **Seed always shown** | Every run generates a seed, always visible |

---

## 10. Cash Out

| State | Behaviour |
|-------|-----------|
| **No remaining hands** | Hand bonus shows "$0" (0 × $1 = $0) |
| **Max ante reward** | Scales with ante level |
| **$0 before cashout** | Money box shows "$0" pre-cashout |

---

## 11. Overlays

| State | Behaviour |
|-------|-----------|
| **Settings — first visit** | Default values shown (Game Speed 1, Screenshake 50, etc.) |
| **Settings — all defaults** | Carousels at position 0, toggles unchecked |
| **Pause — no save slot** | Continue works regardless (save is auto) |

---

## 12. High Scores

| State | Behaviour |
|-------|-----------|
| **No save data / fresh install** | `game_load_high_scores()` zeroes struct → all stats show `0` / `$0` (never `—`) |
| **Corrupt or version-mismatched file** | Struct reset to zeros, screen renders normally |
| **No best round on any deck** | Deck column shows `—` (em dash) instead of a value |
| **Deck column overflow (15 decks)** | Scrollable list (12 visible), arrows dimmed at top/bottom |
| **Large scores** | Doubles formatted `"%.0f"` — values reach millions |
| **Screen never entered** | Records only update on run end (`game_update_high_scores()`); stale values persist until then |

---

## 13. Profile

| State | Behaviour |
|-------|-----------|
| **Fresh install (no profiles)** | All slots show `W:0  Best:0`, active = slot 0 |
| **Empty profile name** | Falls back to `P1` / `P2` / `P3` in the button label |
| **Active profile** | Visually distinct (brighter + marker); switching persists via `game_save_settings()` |
| **Profile stats change** | Overlay rebuilds (`ui_update_profile()`) to refresh `W` / `Best` values |

---

## 14. Credits

| State | Behaviour |
|-------|-----------|
| **Long lines** | No text wrapping on PSP — lines must fit the 320px panel at `text_size=0.6-0.7f` |
| **Re-entry** | Static content; tree rebuilt/reused each visit — no state drift |

---

## 15. Pause

| State | Behaviour |
|-------|-----------|
| **No seed set** | Seed line renders empty (hidden) |
| **No save slot** | Continue works regardless (save is auto) |
| **Settings sub-overlay** | CIRCLE returns to pause; focus returns to Settings |
| **Restart Run** | `game_restart_game()` wipes run state and overlay trees (`g_pause_root`, `g_runinfo_root`) |
| **Exit Game** | Must exit the app; currently returns to menu (duplicates Main Menu) — see spec audit #645 |

---

## 16. Run Info

| State | Behaviour |
|-------|-----------|
| **Fresh run** | All hands level 1, base chips/mult, plays `0` |
| **Scroll at top (scroll 0)** | UP jumps to close button (zone `RUN_INFO_CLOSE`) |
| **Scroll at bottom (scroll 2)** | DOWN clamps — no wrap |
| **12 hands vs 10 rows** | 2 scroll steps; `hand_idx = 1 + scroll + row` skips the `NONE` slot |
| **Overlay open** | Base stage still interactive; SELECT re-trigger suppressed while open |

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
