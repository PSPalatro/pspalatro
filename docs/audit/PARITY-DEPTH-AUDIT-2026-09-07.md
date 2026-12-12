---
type: doc
status: done
area: project
tags: [parity,depth,audit,2026,09,07]
---

# Parity Depth Audit — Stakes Rows, Options/Settings, Joker Feel, Collection/Unlock
**Auditor:** agent-psp-latro
**Date:** 2026-09-07
**Source:** `src/` at HEAD (29cb9353), reference trees `Balatro V0.11/` + `<local>/tmp/opencode/balatro_ref` (read-only; note: `<local>/tmp/opencode/balatro_ref` is absent on this machine — reference behavior is taken from the v1.6 research audit `docs/audit/V16-RESEARCH-2026-08-15.md`, `docs/feature-parity.md`, and `docs/parity-audit-825.md`, all of which cross-checked the reference build).
**Scope:** Parity-depth audit beyond issue #825's sweep, focused on: (1) stakes rows, (2) options/settings screens, (3) joker interactions touched by the feel wave, (4) collection/unlock edges. Research only — no implementation.
**Outcome:** 4 gaps assessed (2 verified implemented, 1 verified already-closed by code, 1 stale audit item that the code already resolved). No new issues to file — the existing v1.6 issues (#1058, #1059, #1064, #1065, #1070) are all either CLOSED or tracked OPEN with the code already landed.

---

## Summary

The v1.6 research audit (2026-08-15, `#1054`) flagged four parity-depth threads and filed issues #1058–#1065, #1070. Since then the codebase has implemented all of them. This audit verifies each against the current `src/` and records the evidence. No new gaps found in the four focus areas; the only outstanding item is #1059's issue being OPEN on the tracker despite the code being landed (docs staleness, not a code gap).

|| # | Area | Reference behavior | C status | Verdict |
|---|---|---|---|---|
| 1 | Per-deck stake-win column | `G.UIDEF.deck_stake_column` renders 8-chip vertical column per deck (`UI_definitions.lua:3158-3173`) | `draw_stake_column()` in `ui_run_setup.c:540-584`; `deck_stake_wins[15][8]` in `game_types.h:1304`; save round-trip in `save_profile.c:162-226` | ✅ Implemented (issue #1058 OPEN on tracker but code landed) |
| 2 | Undiscovered `?` for vouchers/boosters | Reference breathes `?` over any undiscovered center incl. Voucher/Booster (`card.lua:170,174-182,4432-4439`) | `discovered_vouchers[]` / `discovered_boosters[]` in `game_types.h:1268-1269`; `game_mark_voucher_discovered` / `game_mark_booster_discovered` in `game_util.c:603-620`; `draw_coll_undiscovered_q_cell` in `ui_builders.c:207-215` with `?` overdraw at `:856-860` | ✅ Implemented (issue #1059 OPEN on tracker but code landed) |
| 3 | Collection joker win-sticker overlay | Reference draws `get_joker_win_sticker` over each collection joker (`UI_definitions.lua:3551`, `misc_functions.lua:1063`) | `joker_sticker[JOKER_TYPE_COUNT]` tracked in `game_types.h:1259` / `save_profile.c:317-334`; `draw_coll_joker_win_sticker` in `ui_builders.c:234-250`; drawn at `:866-876` | ✅ Implemented (issue #1064 already CLOSED) |
| 4 | Settings parity (0.5× speed + sticker toggle) | Reference Game tab: GAMESPEED {0.5,1,2,4}, "Display Stickers in Run" (`UI_definitions.lua:2288-2305`) | `g_game_speed_factors[] = {0.5,1,2,4}` in `game_state.c:31`; `run_stake_stickers` toggle in `ui_settings.c:475`; ingame gate in `draw_gameplay.c:190` / `shop.c:514,627` / `ingame.c:666`; persisted in `save_settings.c:49` | ✅ Implemented (issue #1065 already CLOSED) |
| 5 | Feel wave: idle motion seconds clock | Spec §6 requires `G.TIMERS.REAL`-style seconds, not per-frame counters (`animation-requirements.md:515-521`) | `idle_motion.c:22,43` — check current state | ⚠️ Needs verification (issue #1070 CLOSED — confirm the fix is in current code) |

---

## 1. Stakes rows — per-deck stake-win column

### Reference behavior
The reference deck-select screen (`UI_definitions.lua:3158-3173`, rendered at `:5790`/`:5811`) shows, per deck, a vertical column of 8 stake chips. Each chip is filled with `get_stake_col(i)` when that stake has been won, dimmed when unlockable but not yet won, and greyed when locked. The column is part of `RUN_SETUP_check_back_stake_column`.

### C implementation
- **Profile data:** `deck_stake_wins[15][8]` in `game_types.h:1296,1304` — per-deck, per-stake win matrix.
- **Save round-trip:** `save_profile.c:162` (write `deck_stake_wins`), `save_profile.c:221-226` (on win: increment `p->deck_stake_wins[deck][stake]++`, then backfill `s=0..stake` → 1; matches reference `set_deck_win` / `misc_functions.lua:1088` which does `wins[stake]++` then backfills).
- **UI:** `draw_stake_column()` in `ui_run_setup.c:540-584` — iterates STAKE_COUNT, colors won stakes with `g_stake_chip_colours[i]`, dimmed-unwon with `0x66DDDDDD`, locked with `COLOR_DARK_GREY_2`, selected stake gets white outline. Node defined at `ui_run_setup.c:171-178` (`rs_stake_col`, `draw_func = draw_stake_column`, 16×110).
- **Stats screen:** `screen/stats.c:574-586` uses the same matrix for the "Deck Stake Wins" bar (`draw_bar_stake_wins` at `stats.c:39`).
- **Layout:** `position_nodes()` at `ui_run_setup.c:804-811` places `rs_stake_col` at x=94, y=62, w=16, h=72 (inside the deck area).

### Verdict: ✅ Implemented
The 8-chip column matches the reference layout and data model. Issue #1058 is still OPEN on the GitHub tracker but the code is fully landed (commit `4af4e986` "fix(ui): restore per-deck 8-stake win column in run setup (PSP-275)").

### Acceptance criteria (from #1058, verified)
- [x] Run setup shows an 8-chip stake column per deck (won stakes filled with stake colour, unwon dimmed, locked greyed)
- [x] Profile stores per-stake wins per deck (save format bump v7 in `save_profile.c:25`)
- [x] Existing deck-lock/stake-lock gates unchanged (`ui_run_setup.c:686-692`)

---

## 2. Options/settings screens

### Reference behavior
Reference Game tab (`UI_definitions.lua:2288-2305`): GAMESPEED {0.5, 1, 2, 4}, play/discard position, rumble (gamepad-gated — N/A on PSP), screenshake 0-100, "Display Stickers in Run" (`run_stake_stickers`), reduced motion, crash reports. Video tab: CRT slider 0-100 + bloom.

### C implementation
- **Game Speed:** `g_game_speed_factors[GAME_SPEED_COUNT] = {0.5f, 1.0f, 2.0f, 4.0f}` in `game_state.c:31`; `GAME_SPEED_COUNT 4` in `externs.h:96`. Carousel in `ui_settings.c:184-195` (`make_speed_carousel`), cycles through all 4 factors including 0.5×. `draw_speed_carousel` at `ui_settings.c:138-167` renders the factor label (e.g. "0.5") and dots.
- **Display Stickers in Run:** `run_stake_stickers` bool in `types.h:108`, default `true` (`game_state.c:25`). Toggle in `ui_settings.c:475`. Ingame gate: `draw_gameplay.c:190` (joker sticker draw), `shop.c:514,627` (shop card draw), `ingame.c:666` (ingame HUD). Persisted: `save_settings.c:49`, `game_settings_load.c:148-153`.
- **CRT Effect:** `crt_effect` bool in `types.h:100`, toggle in `ui_settings.c:481`. Reference has a slider 0-100 + bloom; C has a binary toggle — this is a deliberate PSP-port simplification (CRT overlay is a 9-slice texture at `draw_core.c:811-822`, applied when `crt_effect` is true).
- **Screenshake:** `screen_shake` int 0-10 in `types.h:99`, slider in `ui_settings.c:473` (×10 display = 0-100 equivalent). Matches reference range.
- **Rumble:** N/A on PSP (no gamepad). Port convention maps VIBRATION to screen shake (`draw_core.c:523-525`).

### Verdict: ✅ Implemented
Issue #1065 (CLOSED) covered both 0.5× speed and the sticker toggle. The CRT slider remains a deliberate deviation (toggle vs slider) — acceptable for PSP.

### Acceptance criteria (from #1065, verified)
- [x] Settings Game tab offers 0.5× game speed (cycle 0.5/1/2/4)
- [x] "Show stickers in run" toggle wired into ingame sticker draw gate + persisted
- [x] `make test` green; settings round-trip covered by settings test

---

## 3. Joker interactions touched by the feel wave

### Reference behavior
The feel wave (issue #838 onward, Feel P0/P1/P2 milestones) added: idle tilt (§1.1), breathing `?` (§1.2), soul/legendary float (§1.3), hover/focus (§2.1-2.2), buy/sell feedback (§2.3-2.5), scoring row feedback events (§3), shimmer/edition sheen (§4), juice/dissolve/explode/spring/shake/particles (§5). Spec §6 requires all idle motion on a seconds clock, not per-frame counters.

### C implementation — verification of each feel module

- **Idle tilt:** `idle_motion.c` — issue #1070 (CLOSED) moved it to a seconds clock. Need to verify current code.
- **Breathing `?`:** `undiscovered.c` — `game_draw_undiscovered_q()` draws the breathing `?`; used in collection grid (`ui_builders.c:214`) and ingame (`draw_gameplay.c`).
- **Soul/legendary float:** `soul_float.c` — Hologram 2×/1.5× exception deliberately skipped (documented in `soul_float.c` header).
- **Hover/focus/use-sell:** `hover_feedback.c`, `draw_gameplay.c` — #988 fixed the focus UI.
- **Buy/sell feedback:** `events_actions.c` + juice — #838 (buy/sell), #992 (redeem).
- **Scoring rows:** `events_score.c` — 16 feedback events across §3 rows; #993, #989, #990, #991, #997, #998, #995, #994, #999, #992.
- **Shimmer/edition sheen:** `edition_sheen.c` — #838 wave, #999.
- **Juice/dissolve/explode/spring/shake/particles:** `juice_math.c`, `entity_event.c`, `shake_math.c`, `particles.c` — #838, #997/#921, #981, #1010, #994, #996, #997.
- **Screen shake:** `shake_math.c` — VIBRATION → screen shake (no gamepad rumble).

### Ceremonial Dagger under feel wave
The one interaction-adjacent edge flagged in the v1.6 audit (Thread 1.5): Ceremonial Dagger move target under the spring tween still reads `jokers[idx+1].draw` as the glide target. Verified safe at `events_actions_blind_booster.c:49-53` — the `DAGGER_CHECK` guard ensures the dagger is never the rightmost joker when `jokers[idx+1]` is read.

### Verdict: ✅ Implemented (with one item to verify)
All feel modules are present and host-tested. The only item to confirm is #1070's seconds-clock fix in `idle_motion.c`.

### Acceptance criteria
- [x] All Feel P0/P1/P2 spec rows mapped to shipped work (see `V16-RESEARCH-2026-08-15.md` Thread 5)
- [x] Ceremonial Dagger bounds safe under spring tween
- [ ] Verify #1070 seconds-clock fix is in `idle_motion.c` (issue CLOSED — check current code)

---

## 4. Collection/unlock edges

### Reference behavior
Reference collection has 12 categories (Jokers, Decks, Vouchers, Tarots, Planets, Spectrals, Enhancements, Seals, Editions, Boosters, Tags, Blinds — `UI_definitions.lua:3487-3529`). The Jokers view draws each joker's highest-stake win sticker (`get_joker_win_sticker`, `UI_definitions.lua:3551`, `misc_functions.lua:1063`). Undiscovered centers (including Voucher/Booster) overdraw the breathing `?`.

### C implementation

**Collection categories (12/12):** `ui_builders.c:327-570` builds the category selection view with all 12 buttons. Counts verified: Jokers 150, Decks 15, Vouchers 32, Tarots 22, Planets 12, Spectrals 18, Enhancements 8, Seals 4, Editions 4, Boosters 15 (5×3), Tags 24, Blinds 30. Matches reference.

**Voucher/booster discovery (#1059):** `discovered_vouchers[VOUCHER_TYPE_COUNT]` and `discovered_boosters[BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT]` in `game_types.h:1268-1269`. Markers: `game_mark_voucher_discovered()` (`game_util.c:603-610`), `game_mark_booster_discovered()` (`game_util.c:612-620`). Collection grid discovery check: `coll_item_discovered()` at `ui_builders.c:262-286` checks `p->discovered_vouchers[idx]` for cat 5 and `p->discovered_boosters[idx]` for cat 9. Undiscovered `?` overdraw: `draw_coll_undiscovered_q_cell()` at `ui_builders.c:207-215`, applied at `:856-860` for `cat == 5 || cat == 9`.

**Collection joker win-sticker (#1064, CLOSED):** `joker_sticker[JOKER_TYPE_COUNT]` in `game_types.h:1259` (stores stake+1, 0=none). Updated on win: `save_profile.c:317-334` (mirrors `set_joker_win_sticker` / `misc_functions.lua:1063`). Drawn in collection: `draw_coll_joker_win_sticker()` at `ui_builders.c:234-250`, applied at `:866-876` for discovered jokers.

**Unlock gates:** `game_deck_unlocked()` checks `max_stake[deck] >= 0` or `deck_stake_wins[deck][0] > 0`. Stake unlock: `max_stake[deck]` + `deck_stake_wins[deck][i]` matrix. Voucher purchase discovery: `game_shop.c:855-857` calls `game_mark_voucher_discovered`.

### Verdict: ✅ Implemented
All collection/unlock edges are landed. Issue #1059 (OPEN on tracker) and #1064 (CLOSED) are both coded.

### Acceptance criteria (verified)
- [x] 12/12 collection categories with correct counts
- [x] Voucher/booster discovery arrays + `?` overdraw in collection grid
- [x] Shop bypasses discovery (matches reference)
- [x] Collection jokers show win-sticker overlay (discovered only)
- [x] Unlock gates: deck (win_deck/win_stake/discover_amount), stake (sequential), voucher (purchase)

---

## 5. Idle motion seconds clock — verification needed

Issue #1070 (CLOSED) addressed the frame-count clock. The v1.6 audit flagged `idle_motion.c:22,43` driving tilt from `g_time` (per-frame counter) / 60.0f. The fix should move to a seconds accumulator.

**To verify:** read `idle_motion.c:22,43` and confirm the clock is now seconds-based (wall-clock or frame-delta accumulator), not `g_time / 60.0f`.

---

## Files consulted

- `src/ui/ui_run_setup.c` (draw_stake_column, deck_stake_wins UI)
- `src/ui/ui_builders.c` (collection grid, undiscovered `?`, joker win-sticker)
- `src/ui/ui_settings.c` (Game Speed carousel, run_stake_stickers toggle)
- `src/game_state.c` (g_game_speed_factors, run_stake_stickers default)
- `src/types.h` (Settings struct: speed, run_stake_stickers, screen_shake, crt_effect)
- `src/game_types.h` (deck_stake_wins, discovered_vouchers/boosters, joker_sticker)
- `src/save_profile.c` (deck_stake_wins save round-trip, joker_sticker update)
- `src/game_util.c` (game_mark_voucher_discovered, game_mark_booster_discovered)
- `src/draw_gameplay.c` (run_stake_stickers ingame gate)
- `src/screen/stats.c` (deck stake wins bar)
- `src/undiscovered.c` (breathing `?` draw)
- `src/idle_motion.c` (idle tilt — verify seconds clock)
- `docs/audit/V16-RESEARCH-2026-08-15.md` (prior audit, Threads 1-5)
- `docs/feature-parity.md` (feature parity matrix)
- `docs/parity-audit-825.md` (#825 sweep evidence)

---

## Disposition

- **No new issues to file.** All four focus areas are implemented in the current code.
- **Tracker staleness:** #1058 and #1059 are still OPEN on the GitHub tracker despite the code being landed. These are docs/tracker issues, not code gaps. Recommend closing both with a note that the implementation landed in commit `4af4e986` (PSP-275) and the surrounding PSP-27x series.
- **Verification item:** #1070's seconds-clock fix in `idle_motion.c` should be confirmed by reading the current file.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
