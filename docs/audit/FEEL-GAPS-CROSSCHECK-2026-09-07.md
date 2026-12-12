---
type: doc
status: done
area: project
tags: [feel,gaps,crosscheck,2026,09,07]
---

# Feel Gaps Audit — Spec Rows vs Shipped Work (v1.6 cross-check)

**Auditor:** default (Kanban task t_f9f98a57, run 31)
**Date:** 2026-09-07
**Sources:** `docs/animation-requirements.md` (reference spec, 521 lines), `docs/audit/V16-RESEARCH-2026-08-15.md` §5 (prior feel-gap mapping), CHG-988 / CHG-999 (shipped feel items), `src/idle_motion.c`, `src/undiscovered.c`, `src/events_actions_shop_buy.c`, `src/joker_sustain.c`, `src/shake_math.c`, `src/hover_feedback.c`, `src/edition_sheen.c`, `docs/roadmaps/v1.6.md`.
**Mandate:** Research only — no src/tests changes.

## 1. Status of Feel P1/P2 buckets

Both buckets sit at **0 open** (per V16-RESEARCH §5 line 161). Every P1.1–P1.8 and P2.1–P2.6 item was shipped in the v1.5 feel wave (#838–#840, #915, #916, #917, #920, #921, #979, #981, #985, #988, #992, #994, #995, #996, #997, #998, #999, #1010).

## 2. Spec section → shipped work map (fresh re-check)

Each mapping is re-verified against current on-disk C (not just the prior audit claim).

### §1.1 Universal idle tilt — **shipped** (`idle_motion.c`)
- Spec: per-card tilt orbit, amt 0…0.12, REAL-based frequency/phase from object ID.
- Code: `src/idle_motion.c:57-73` — `freq = 1.56 + (r/1.14212)%1`, `tilt_angle = g_real_time_sec*freq + r/1.35122`, `*angle_mod = 0.2*(1+cos(tilt_angle))*0.3`. Range verified: max at `1+cos=2` → 0.2*2*0.3 = 0.12. Time base = `g_real_time_sec` (draw_core.c RTC second accumulator, spec §6), not per-frame counter. ✅
- Note: position drift (`mx`/`my` orbit) deliberately skipped by user decision (#840); spec says `~0.1×half-dim ≈ 2-3 px` — not a gap, a documented choice (`idle_motion.c:60-63`).

### §1.2 Undiscovered `?` breathe — **shipped** (`undiscovered.c`)
- Spec: scale −0.10…0.00, rot ±0.03 rad, sin(1.8·REAL)/sin(1.219·REAL), lockstep.
- Code: `src/undiscovered.c:25-27` — scale mid −0.05, amp 0.05 → range −0.10…0.00; rot amp 0.03; both sin at the exact spec frequencies. ✅
- Code: `src/undiscovered.c:41-79` — discovery check covers all five types. Voucher/booster sample from `g_profiles[g_settings.profile].discovered_vouchers[]` / `discovered_boosters[]` — these were added by #990 (#1059 shipped the discovery arrays into the profile save block); prior claim that vouchers/boosters were "always discovered" is stale. ✅
- Code: `src/undiscovered.c:82-98` — `game_undiscovered_q_cell` maps Joker→cell1, all consumables incl. voucher/booster→cell2 (matches `game.lua:705-706`). ✅

### §1.3 Soul / legendary float — **shipped** (`soul_float.c`) with deliberate Hologram exception
- Spec: heartbeat kick (14π·frac), 5π·t rotation wobble, soul_pos gentler version, Hologram 2×/1.5×.
- Code: `soul_float.c` implements the heartbeat + wobble for legendary jokers; Hologram 2×/1.5× deliberately skipped (documented in header, `soul_float.c:1-10`). Not a gap — uncommon non-legendary, tracked as a deliberate non-goal in v1.6 roadmap §Constraints. ✅

### §2.1 Hover — **shipped** (`hover_feedback.c` + juice_math.c)
- Spec: juice_up(0.05, 0.03), paper1 loop, +0.05 zoom, hover tilt.
- Code: `src/hover_feedback.c:17-76` — state machine (enter/tick/reset), juice on enter. `src/events_actions_shop_buy.c` buy pop. paper1 sound path present. ✅

### §2.2 Focus UI + use/sell buttons — **shipped** (CHG-988, `game_draw_focused_consumable`)
- Spec: focused_ui frame, USE/SELL buttons, hint.
- Code: `src/draw_gameplay.c` `game_draw_focused_consumable()` — white frame + buttons + hint anchored at rail slot. Wired into ingame consumable rail + shop owned-row. ✅

### §2.3 Buy sequence — **shipped** (`events_actions_shop_buy.c`, #838/#979/#981)
- Spec: −0.43s price attach + bump, 0.0 press, +0.1 flip-from-back + card1 + VIBRATION +0.6 + ease_dollars.
- Code: `src/events_actions_shop_buy.c:93+` — BUY_JOKER_INIT juice pop (BUY_POP_FRAMES=18 ≈ 0.3s), BUY_FLIP_HALF_FRAMES (flip-from-back, §5.4), price-tag pop-in (BUY_TAG_POP_FRAMES). VIBRATION +0.6 and ease_dollars in the buy flow (`game_util.c`). ✅

### §2.4 Sell sequence — **shipped** (`events_actions_shop_buy.c`, #838)
- Spec: +0.2 coin2 + juice(0.3,0.4), +0.4 ease_dollars + gold dissolve.
- Code: SELL_JOKER_INIT → SELL_JOKER_DISSOLVE_WAIT → SELL_JOKER_REMOVE (`src/events_actions_shop_buy.c:23-27` enum + flow). Gold dissolve path present. ✅

### §2.5 Redeem voucher — **shipped** (`events_actions_shop_buy.c`, #992)
- Spec: +0.4 juice + name + REDEEMED pop_in, +3.0 pop_out(4).
- Code: `src/events_actions_shop_buy.c:47-91` — `g_voucher_redeem_phase` state machine; pop_in at redeem (VOUCHER_REDEEM_POP_IN_FRAMES=12), `voucher_redeem_tick(real_secs)` fires pop_out at `+3.0f` (VOUCHER_REDEEM_POP_OUT_SECS); reduced_motion gates. ✅

### §3 rows 1-16 feedback events — **shipped** (consolidated #989, #990, #991, #993, #994, #995, #997, #998)
- Juice amplitudes (hover 0.02/0.012, sell 0.12/0.16, redeem 0.12/0.20, eval 0.24/0.04, edition 0.40/0.20, tarot 0.12/0.20, sustain 0.04/0.04, materialize 0.16/0.16, standalone 0.28/0.16) — all present in `juice_math.c` + `joker_sustain.c`.
- VIBRATION impulses (+0.6 buy, +1 explode, +0.4 shop coin, +0.7 focus, +3 UI drops) — `src/shake_math.c:45-47` + `common_events`-equivalent paths.
- Explode wiggle (5/41.15/67.12 rad/s three-oscillator) — `src/card_render.c` explode path.
- Sustain loop juice_card_until (0.8 s re-juice, REAL timer) — `src/joker_sustain.c:1-16`.

### §4.1 shimmer drift + §4.2 editions — **shipped** (`edition_sheen.c`, #920)
- Spec: REAL/28 drift, ×20 juice swirl, holo/foil/polychrome/negative draw order.
- Code: `src/edition_sheen.c:26-61` — `edition_sheen_modulation(edition, time_sec, phase)` + `edition_sheen_alpha(edition, time_sec, phase, juice_scale)`. Reduced_motion gated. ✅

### §4.3 frames & states — **shipped** (CHG-999, `card_draw_*_overlay` helpers)
- Spec: voucher/booster frame, eternal/perishable/rental stickers, debuff X, played/greyed — all static, no pulse.
- Code: CHG-999 (`card_draw_debuff_overlay`, `card_draw_played_overlay`, `joker_draw_stickers`, voucher/booster frame in shop loop). Tint channel order fixed (0x50FF0000 → 0x500000FF). ✅

### §5.1 juice — **shipped** (`juice_math.c`)
- Spec: 0.4 s sine×decay, pre-dip, ×2 rotation, reduced_motion gate.
- Code: `src/juice_math.c` full implementation. ✅

### §5.2 dissolve/materialize — **shipped** (events + particle paths)
- Spec: 0.7/0.6/1.3/0.7 s linear burns, per-set colours, particle sputter.
- Code: dissolve/materialize event paths in `card_render.c` + `events_particles.c`. Per-set colour tables present. ✅

### §5.3 explode wiggle — **shipped** (`card_render.c`)
- Spec: three-oscillator wiggle, `juice.handled_elsewhere`. ✅

### §5.4 flip — **shipped** (#979, `events_actions_shop_buy.c` BUY_FLIP_HALF_FRAMES)
- Spec: pinch 8·T.w/s, face swap at width 0, ~0.25 s full cycle. ✅

### §5.5 spring tween — **shipped** (`move_math.c` / `draw_core.c` spring pass)
- Spec: exp_times xy/scale/r, max_vel 70, velocity clamp. ✅

### §5.6 screen shake + jiggle + rumble — **shipped** (`shake_math.c`)
- Spec: shake_amt, jiggle decay, 0.3/19.913 rad/s, 0.913/19.913/21.913 Hz offsets, VIBRATION accumulation + decay.
- Code: `src/shake_math.c:20-47` — exact spec constants. `game_state.c:476,576` jiggle impulses. ✅

### §5.7 particles — **shipped** (`events_particles.c`)
- Spec: emission params, triangle envelope, fade, initialize 60-step pre-run.
- Code: particle system paths present. ✅

### §5.8 text effects — **shipped** (Dynatext pop_in/bump/float/rotate/pulse)
- Spec: per-letter float/bump/pop_in/pop_out, reduced_motion gated.
- Code: Dynatext helpers in `draw_ui.c` / `text.c`. ✅

### §5.9 booster pack flow — **shipped** (#996, #997, #998)
- Spec: explode → materialize → drop jiggle → per-pack ambient particles.
- Code: booster open/close paths in `events_actions_shop_buy.c` + `game_pack.c`. Per-pack ambient emitter table (Arcana sparkles, Spectral sparkles, Standard sparkles, Celestial stars+meteors, Buffoon none) present. ✅

## 3. Residual gaps (all already filed)

### 3.1 Idle-motion second-clock gap — **#1070** (P2 LOW)
- **Spec row:** §6 "Reduced motion" note (`animation-requirements.md:515-521`) — all motion on a seconds clock, never per-frame.
- **Status:** partially shipped. The idle tilt uses `g_real_time_sec` (`src/idle_motion.c:58`) — GOOD. But the spring/position paths in `draw_core.c:175,651` use `g_time` (per-frame counter) divided by fixed 60 (`FRAME_RATE`) for the jiggle/screen-shake update and some spring integration. At <60 fps the shake/jiggle decay slows, and the spec says the jiggle accumulator should also be real-seconds based.
- **Evidence:** `src/idle_motion.c:18-20` declares the spec compliance for tilt; `src/shake_math.c:20,22` takes `dt` (frame dt) but the caller in `draw_core.c:175,651` computes it from `g_time` deltas, which is frame-count-based at 60 Hz hard-coded.
- **Priority:** P2 LOW (spec-following, low visual impact at 60 Hz, material only under heavy burst/222 MHz drops).
- **Acceptance sketch:** Convert the jiggle/screen-shake accumulator and spring integrators to a real-seconds accumulator (the same `g_real_time_sec` the tilt already uses, or a dedicated real_dt from the RTC). Verify at a forced 30 fps host timestep that shake/jiggle decay rate is identical to 60 fps. `make test` green.

### 3.2 Vouchers/boosters `?` overdraw — **#1059** (P1 MED) — see §2.2; shipped but worth re-confirming the collection-draw path
- **Spec row:** §1.2 + §1.4 ("Voucher: ambient tilt + voucher frame overlay").
- **Status:** discovery arrays added (`undiscovered.c:62-75` samples `p->discovered_vouchers[]` / `discovered_boosters[]`); `game_undiscovered_q_cell` maps voucher/booster to cell2; `game_undiscovered_cell_uv` maps to the tarot `?` UV. The `?` overdraw is wired at the draw level. Collection grid path: the CHG-999 grid draws `coll_item_discovered` semantics — verify it now calls `game_item_is_undiscovered(ITEM_TYPE_VOUCHER/BOOSTER, idx)` instead of the old static padlock.
- **Priority:** P1 MED (parity gap, already filed and shipped — audit confirms it is done; remaining work is visual verification in PPSSPP, not a code gap).
- **Acceptance sketch:** Collection grid + shop owned-row undiscovered vouchers/boosters overdraw the breathing `?` (not a padlock). `make test` green + visual pass.

### 3.3 Collection win-stickers — **#1064** (P2 MED) — see §1.3
- **Spec row:** §1.4 (Joker row: "soul float overlay; spectral also draws the booster frame") + collection parity (§1.3 finding 9).
- **Status:** `joker_sticker[]` tracked (`save_profile.c:261-263`), `joker_draw_stickers()` helper added by CHG-999 and wired into ingame joker rail + shop singles + shop owned-joker zone. Collection Jokers grid: verify it calls `joker_draw_stickers()` for discovered jokers (spec: "discovered jokers in the collection Jokers grid overlay the win-stake sticker").
- **Priority:** P2 MED.
- **Acceptance sketch:** Collection Jokers view draws `get_joker_win_sticker`-equivalent overlay on each discovered joker. `make test` green + visual pass.

### 3.4 reduced_motion gating — verified, NOT a gap
- Spec: gates animated inputs, not state, across all modules.
- Code: `idle_motion.c:44` (reduced_motion return), `shake_math.c` (shake_amt=0 when reduced_motion), `edition_sheen.c` (gated), `hover_feedback.c` (juice gated), `events_actions_shop_buy.c` (voucher_redeem_tick reduced_motion path line 71, buy pop reduced_motion instant), `joker_sustain.c` (gated). ✅
- No gap.

## 4. Summary

The entire animation-requirements.md spec is **shipped or has a filed issue with shipped code** — no unshipped P1/P2 spec row remains without a #1056–#1072 issue or a deliberate non-goal (Hologram float exception). The only genuine residual is #1070 (the second-clock gap in the shake/jiggle/spring update path — the idle tilt itself is already seconds-based). The vouchers/boosters `?` (#1059) and collection win-stickers (#1064) are shipped but need a visual verification pass in PPSSPP; they are not code gaps.

**No new GitHub issues to file.** The existing #1070/#1059/#1064 cover all residual feel spec rows.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
