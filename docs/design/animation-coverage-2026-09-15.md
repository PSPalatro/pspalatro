---
type: doc
status: done
area: project
tags: [animation,coverage,2026,09,15]
---

# Animation coverage audit — 2026-09-15

**Current** — Motion coverage map — every animation requirement probed against src/.
**Issue:** #1478 (child of tracking issue #1482).
**Baseline:** `github/main` at `1423c2e1`. Every `file:line` below is that revision.
**Method:** each row of `docs/animation-requirements.md` (§1–§5) was probed against
`src/` with a named-symbol grep for the reference's own primitive (the spec's symbol
name, the sound id, the event/enum the row would use). A row is **wired** only where
a real call site exists; comments and headers do not count. Where a probe returned
nothing, that is stated as *no call site found*, which is weaker than *absent* — a
differently-named implementation could still exist. Cost figures are marked
**measured** (a cited run) or **inferred** (read off the code); nothing here was
profiled specifically for this audit.

## 1. Verdict

The motion language is essentially all present. Counting the table as it stands:
**37 rows — 31 wired, 5 partial (§2.5, §3.3, §3.8, §3.16, §5.8), 0 unimplemented,
1 not audited (§2.2).**

**Corrected 2026-10-03 (#2120):** this verdict previously read *33 rows, 29 wired, 5
partial*, with the shortfall "concentrated in three places: one dead accumulator
(§5.6 jiggle), one missing granularity (§5.8 per-letter text), and one missing
capability (the audio layer has no pitch parameter, so every pitch nuance in the spec
is unimplementable as written)".

Two of those three are gone. The §5.6 jiggle accumulator was wired by **#1486**
(`c60f2506`, 8 call sites) and the audio pitch parameter by **#1485**, so the shortfall
is now a single place — **§5.8 per-letter text**, the largest *visible* gap and the only
item whose per-frame cost this audit could not bound. Rows §3.1 and §5.6 move *partial →
wired* as a result.

The *row total* is a separate disagreement: 33 vs the 37 rows actually present, tracked
as **#2113** and not settled here. The counts above are derived from the table.

**Re-measured 2026-10-12 (#2236):** four of the five partials and the one not-audited
row no longer describe the tree — the animation front landed twice since September.
§2.5, §3.3, §3.16 and §5.8 move *partial → wired*; §2.2 moves *not audited → partial*
(the frame and use/sell buttons are wired, only the focused tilt branch is not, and
the sibling-lane reason for skipping it is two months old). §3.8 stays partial: the
visual is wired, `SFX_MATERIALIZE` is absent from the enum. New verdict: **37 rows —
35 wired, 2 partial (§2.2 tilt branch, §3.8 materialize sound), 0 not audited.**

**Corrected 2026-10-13 (#2281):** both remaining partials mis-verdicted the tree.
§2.2's tilt branch is the reference's *mouse-only* pointer-follow (`card.lua:4375-4381`,
cursor-pinned) — deliberately not ported (`animation-timing.md:212`); the idle orbit
itself is wired. §3.8's sound was wired all along at `src/entity_event.c:1227`
(whoosh + dedup gate); the audit searched for a literal `SFX_MATERIALIZE` the port
deliberately never added, and the reference's second layer (crumple) is wired by
this same change. New verdict: **37 rows — 37 wired, 0 partial, 0 not audited.**

## 2. Coverage table

| § | Item | Status | Evidence (`src/`, at `1423c2e1`) |
|---|------|--------|----------------------------------|
| 1.1 | Universal card tilt | wired | `idle_motion.c:34` `game_draw_idle_motion`, `:76` oscillating position; gated on `move_cards`/`g_freeze_cards`/`reduced_motion` (`:44`) and on focus (`:53`) |
| 1.2 | Undiscovered `?` breathe | wired | `draw_ui.c:162`, `:227` (#917); `undiscovered.h:7` lockstep note |
| 1.3 | Soul / legendary float | wired | `soul_float.c:30` `game_soul_float`, `:42` `breathe = sinf(1.8t)` |
| 2.1 | Hover | wired | `hover_feedback.c` (`:32` focused-draw selector); reset per screen `game_state.c:476`, `:577` (#915) |
| 2.2 | Focus | **wired** (tilt N/A by design) | `hover_feedback_focused_draw` (`hover_feedback.c:32`) resolves the focused draw; focused_ui frame ✓ `draw_gameplay.c:258`; use/sell buttons ✓ `draw_gameplay.c:275`, `:279` (`game_draw_item_button`). **Re-measured 2026-10-12 (#2236):** was *not audited* because sibling lanes were editing the UI layer — two months old. Only the focused **tilt** branch (`card.lua:4375-4377`) has no call site. **Corrected 2026-10-13 (#2281):** that branch is mouse-only pointer-follow, deliberately not ported (`animation-timing.md:212`) — not a gap. |
| 2.3 | Buy sequence | wired | `events_actions_shop_buy.c` (4 juice sites); flip state `g_shop_buy_flip_w`/`g_shop_buy_flip_phase` (`draw_api.h:250-251`) |
| 2.4 | Sell sequence | wired | `events_actions_shop_buy.c:729` gold dissolve-out burn on sell |
| 2.5 | Redeem voucher | wired | `game_loop.c:29` `voucher_redeem_tick`; `draw_api.h:254-257` — "name + REDEEMED **label** pop carrier" (#992). Per-letter stagger was #1481, landed. **Re-measured 2026-10-12 (#2236):** name + REDEEMED each go through `text_effects_default(TEXT_EFFECT_POP_IN, ...)` with staggered per-string delays (`screen/shop.c:843-869`: name +0.6 s, REDEEMED +1.4 s, rate 1.5), evaluated per glyph by `graphics_draw_text_effects` (`graphics_text.inc:100-142`). |
| 3.1 | Joker scores | wired | floater ✓ `events_score.c:1201`; juice ✓ `events_joker_table.c:63`, `:88` (0.6/0.1); `jiggle += 0.7` ✓ at `events_joker_table.c:40`,`:65`,`:91` (**Corrected 2026-10-03 (#2120):** this read *has no call site* — true on 2026-09-15, wired by #1486); eval-type pitch ✓ `automated_events.c:198`,`:233`,`:275` via `eval_sound_pitch()` (`automated_events.c:169`, pitch rising with the score count) (**Corrected 2026-10-03 (#2120):** this read *eval-type pitch unimplementable (`audio_api.h:110`)* — true on 2026-09-15, when `audio_play_sfx` took no pitch at all; #1485 added the parameter and these sites use it) |
| 3.2 | Standalone effect | wired | `automated_events.c:178`, `joker_independent.c:175`, `:209`, `:236` — all 0.6/0.1 |
| 3.3 | Big hit | wired | `VIBRATION` kick ✓ `events_score.c:1409`, `:1669`; hand-counter pulse **no call site found**; blind sprite `juice_up(0.05,0.02)` **no call site found**. (Joker `pulse_timer` exists — `draw_gameplay.c:93-101`, set at `events_joker_table.c:37`,`:60`,`:85` — but that is §3.2/§3.1 territory, not the hand counter) **Corrected 2026-09-17 (#1537):** the citation is misattributed — `game.lua:2516` is inside `G.boss_throw_hand` while `SELECTING_HAND`, i.e. the boss debuff warning, not the big hit (its feedback is the warning text + the blind-sprite juice + `chips1`). The hand-counter pulse is real and still unwired; both items are now tracked in #1537. **Re-measured 2026-10-12 (#2236):** wired — counter pulses arm `TEXT_EFFECT_PULSE` wavefronts (#1543, `ui/sidebar.c:270-289`: handname 0.2, chips 0.5 on value change) and the chip popup takes its juice kick (#1549, `entity_event.c:857`) |
| 3.4 | Tarot use | wired | `events_actions_tarot.c:136` (0.3/0.5), `:452` (0.3/0.3), `:548` `SFX_TAROT` |
| 3.5 | Hand-card conversion | wired | `events_actions_tarot.c` flip + stagger path (#981) |
| 3.6 | Edition applied | wired | `events_actions_spectral.c:190-195` (1.0/0.5 + `SFX_POLYCHROME`); `SFX_FOIL`/`SFX_HOLO`/`SFX_NEGATIVE` each have 2 play sites |
| 3.7 | Seal applied | wired | `SFX_GOLD_SEAL` 3 play sites; `events_actions_tarot.c:452` (0.3/0.3) |
| 3.8 | Reveal / materialize | **wired** | burn-in ✓ `entity_event.c:917` `event_add_dissolve(draw, 1)`, `src/events_actions_spectral.c:26`, `game_shop.c:406`; materialize sound ✓ `entity_event.c:1227` (whoosh + crumple, dedup gate). **Re-measured 2026-10-12 (#2236):** still absent (0 hits in `src/`); reverse burn via `event_add_dissolve(draw, 1)` (`entity_event.c:1204`) and edition SFX all still wired. Row stays partial. **Corrected 2026-10-13 (#2281):** the "absent" verdict searched for a literal `SFX_MATERIALIZE` the port deliberately never added — the reference-name trap. |
| 3.9 | Destroy / dissolve | wired | `entity_event.c:912-926`; `src/events_actions_shop_buy.c:729`, `src/events_actions_tarot.c:59`,`:301`, `events_actions.c:810`,`:920` |
| 3.10 | Explode | wired | `events_api.h:152-161` (#921); `entity_event.c:1098` `VIBRATION += 1` |
| 3.11 | Shatter | wired | `events_api.h:168-181` (#998); played via the `s_glass_sfx[]` table at `events_score.c:1276` — a direct grep for `audio_play_sfx(SFX_GLASS` finds 0 sites, so count play sites by table, not by name |
| 3.12 | Consumed | wired | `events_actions_tarot.c:53-59` — dissolve runs after the use events, as the spec requires |
| 3.13 | Debuff | wired | `card_render.c:82-97`, `:218-219` — static X, no pulse (§4.3) |
| 3.14 | Sustain loop | wired | `joker_sustain.c`; ticked at `game_loop.c:17` (#995) |
| 3.15 | Buy / sell | wired | as §2.3/§2.4; `SFX_COIN` has 25 play sites |
| 3.16 | Voucher redeem | wired | as §2.5 — same call sites, now per-letter staggered (#2236) |
| 4.1 | Shared shimmer vector | wired | `draw_ui.c:541`, `:585`; `edition_sheen.c`. Deliberate deviations — see §5 |
| 4.2 | Edition table | wired | `draw_core.c:94-97` atlas frames per edition; `edition_sheen.c` |
| 4.3 | Frames & states | wired | `card_render.c:218` (debuff); played / voucher / booster frames + multi-sticker added in CHG-999 |
| 4.4 | Rarity | wired | `game_util.c:670` `game_rarity_color`, `:685` |
| 5.1 | `juice_up` | wired | `juice_math.c`; 13 files carry `event_add_juice` call sites |
| 5.2 | Dissolve / materialize | wired | `entity_event.c:917-926` (#918). PSP has no burn shader, so scale/alpha stands in — documented at `events_api.h:127-129` |
| 5.3 | Explode wiggle | wired | `events_api.h:152-161` — three-oscillator rip, ramp by explode |
| 5.4 | Flip | wired | `g_shop_buy_flip_w`/`_phase` (`draw_api.h:250-251`); `graphics.c:1675` |
| 5.5 | Movement tween | wired | `move_math.c` (cites `moveable.lua:405-457`) |
| 5.6 | Screen shake | wired | offsets/decay/rumble wired (`shake_math.c`, `draw_core.c:530-577`); the jiggle accumulator is now incremented at 8 call sites — 0.7 per joker eval (`events_joker_table.c:40`,`:65`,`:91`; `automated_events.c:192`; `joker_independent.c:176`,`:211`,`:239`) and 3.0 on the booster drop (`screen/booster.c:118`), matching `G.ROOM.jiggle += 3` (`game.lua:3353-3355`). Definition `draw_core.c:554`, declaration `draw_api.h:245`. **Corrected 2026-10-03 (#2120):** this row read *partial — the accumulator is never incremented, zero callers*. It was true on 2026-09-15 and stopped being true when #1486 landed the seven eval sites (`c60f2506`) and the booster drop; the `draw_core.c:545` citation had itself drifted to `:554` |
| 5.7 | Particles | wired | `particles.c`; spawn sites e.g. `events_actions_tarot.c:62`, `:304` |
| 5.8 | Text | wired | no per-letter path anywhere: strings are drawn whole (`graphics.c:358`, `:1272`). Floater kinds exist (`SCORE_NUMBER_MULT_MULT` `game_types.h:754`) and pops are whole-carrier (#992) → #1481, landed. **Re-measured 2026-10-12 (#2236):** per-glyph evaluation is live — `text_effect_evaluate` (`text_effect.h:123`) staggers each letter (`reveal = elapsed·rate·letters − k + 1`, squared ease-in), gated by `graphics_text_per_letter` (`graphics_text.inc:12-19`). |
| 5.9 | Booster pack flow | wired | `screen/booster.c:93-108` — panel drop + the +3 jiggle impulse, expressed as a local spring velocity rather than the (dead) `g_jiggle` accumulator |

## 3. What is actually missing

1. ~~**The jiggle accumulator is dead code.**~~ **RESOLVED — #1486 (`c60f2506`).**
   `g_jiggle` is decayed, snapshotted and consumed by the rotation/X/Y offsets every
   frame (`draw_core.c:551-577`, `shake_math.c:31-42`), and it is now raised at 8 call
   sites — 0.7 per joker eval, 3.0 on the booster drop. The original diagnosis below
   was correct, including the cost reasoning: the per-frame arithmetic was already
   being computed, so wiring the call sites added no per-frame work and bought a kick on
   every scoring joker. **Corrected 2026-10-03 (#2120).**
2. **No per-letter text motion (§5.8).** Whole-string draws only. #1481.
3. ~~**The audio layer cannot vary pitch.**~~ **RESOLVED — #1485.**
   `audio_play_sfx_pitched(int, float, float)` (`audio_api.h:219`) with 14 call sites
   (`events_actions_tarot.c` ×5, `events_actions_spectral.c` ×4, `automated_events.c`
   ×3, `util_boss.c`, `entity_event.c`), covering the eval-type ramp
   (`automated_events.c:198`,`:233`,`:275` via `eval_sound_pitch()`), the `card1` ramp
   (`events_actions_tarot.c:464`), the `tarot1`→`tarot2` ramp (`:561`), `gold_seal`
   (`events_actions_spectral.c:259`,`:390`,`:411`) and the edition sounds (`:146`, and
   `events_actions_tarot.c:274-278`). **Corrected 2026-10-03 (#2120):** this item is not
   named in the issue; it is the same class of drift in the same section, found by
   grepping the document's own claim rather than only the rows the report listed.
   The original reasoning below is kept as the 2026-09-15 record. The mixer already
   resamples
   (`audio_api.h:64`, "sample rate … used for resample ratio in mixer"), so the
   missing piece is a parameter, not a subsystem.
4. **Collapsed sound variants and one absent sound.** The enum carries one
   `SFX_CRUMPLE` (spec: `crumple1..5`), one `SFX_COIN` (spec: `coin1` vs `coin2`),
   one `SFX_WHOOSH` (spec: `whoosh1`/`whoosh2`), one `SFX_EXPLOSION` (spec:
   buildup + release) — and no materialize sound at all (row 8). The glass set did
   make it intact (`SFX_GLASS`..`SFX_GLASS6`).
5. **Two low-value row-3 secondaries** have no call site: the hand-counter pulse
   and the blind sprite's `juice_up(0.05, 0.02)`. Recorded for completeness; not
   worth a lane on their own. **Corrected 2026-09-19 (#1543/#1548):** both are now
   wired — the pulse as the sidebar's text pulses (`CHG-1543-counters-pulse.md`),
   the sprite juice as the blind chip's `anim_scale` kick on the pre-play warning's
   entry (`CHG-1548-blind-chip-juice.md`). The original sentence is kept: this
   document is a dated record of what was missing on 2026-09-15. **Further
   2026-09-19 (#1623):** the pulse's *mechanism* moved from a label-wide `text_size`
   scale to the reference's per-letter wavefront, driven by the same two triggers
   (`CHG-1623-anim-pulse-wavefront.md`).

## 4. Ranked: where the next unit of work buys the most motion per frame

1. ~~**Wire the jiggle increment (§5.6 / §3 row 1, `jiggle += 0.7`).**~~ **DONE —
   #1486 (`c60f2506`), 8 call sites.** The reasoning below was sound and the cost
   estimate held: the decay, snapshot and all three offset terms already run
   unconditionally in the shake path (`draw_core.c:563-577`), so raising a float at the
   scoring site added no GE or draw work. Kept as a record of what was ranked first on
   2026-09-15 and why.
2. ~~**Add the pitch parameter to `audio_play_sfx`.**~~ **DONE — #1485.**
   `audio_play_sfx_pitched(int, float, float)` (`audio_api.h:219`) with 15 call sites,
   the zero-per-frame-cost reasoning holding as predicted.
**Still open in this section, found while correcting the above (#2120):** the §3.3 row
still reads *hand-counter pulse **no call site found**; blind sprite `juice_up(0.05,0.02)`
**no call site found***, which contradicts this document's own §5 note 5 — that note was
corrected on 2026-09-19 to record both as **wired** (#1543 pulse, #1548 blind-chip juice),
and both landed (`934b1fee`, `042fccb4`). Not rewritten here: §3.3's status is #1537's
subject and re-deriving it needs the same call-site grep applied to the row, not to the
section. Filing the row/section contradiction rather than settling it in passing.

**Corrected 2026-10-03 (#2120):** items 1 and 2 were shipped work presented as the
next unit of work — the same failure #2103 describes on `STATUS.md`. **Item 3 is now the
only outstanding item on this list.**

3. **§5.8 per-letter text (#1481).** The biggest *visible* gap and the only item
   whose cost this audit could not bound — per-glyph transforms on score text are
   real work. Gate it behind #1480's worst-frame number rather than guessing.

Everything else in the table is either already wired or a deliberate deviation (§5).
Do not spend a lane on the collapsed sound variants before items 1–3.

## 5. Deliberate deviations (not defects)

These depart from the reference on purpose, and the table's "wired" verdict for
those rows does **not** mean byte-fidelity. Recorded so this audit is not misread as
a to-do list:

- **No idle position drift.** The reference's `mx`/`my` orbit (~2-3 px) is dropped;
  the tilt carries the alive feel. User request (#840), documented at
  `idle_motion.c:58-62`.
- **No idle motion on focused cards.** `idle_motion.c:53` — focused/selected cards
  stay rigid (PSP-92).
- **3-iteration feedback warp, not 5; quantised colour (33k vs 107).** Performance
  cheap-outs, documented at `draw_ui.c:541`, `:585`.
- **Burn by scale/alpha, not shader.** `events_api.h:127-129`.
- **Booster +3 jiggle as a local spring velocity**, not the shared accumulator
  (`screen/booster.c:108`).

## 6. Duration ownership

Two documents currently carry absolute durations:
`docs/animation-requirements.md` (derived, Lua-line-cited) and
`docs/design/animation-timing.md` ("central reference for all animation durations").
They are not rivals if their roles are fixed:

- **`docs/animation-requirements.md` — the fidelity reference.** What the original
  does, with the Lua line for each number. Evidence, dated to Balatro V0.11.
- **`docs/design/animation-timing.md` — the port's contract.** The values the C
  actually implements, in frames at 60 Hz. This is the one to tune against and the
  one code comments should cite.

Both files now say so in their headers. Rule going forward: a *port* duration is
defined once, in the timing doc; the requirements doc may only state the reference's
number **plus** a pointer that the port value lives in the timing doc. Code comments
may keep citing the requirements doc's section numbers for the Lua evidence — that is
what the spec is for — but must not restate a port value; for that they cite the
timing doc. Do not add a third duration table.

## 7. Cost accounting — what is measured, what is inferred, what is unknown

- **Measured:** boot only. `docs/archive/performance_baseline.md` (7-9 fps boot, GE flush
  10-14 ms/frame) and `docs/archive/performance_profile_2026-08.md` (`hal_display_wait_vblank`
  ≈ 40 %; CPU ranked at `-O0`).
- **Inferred (this audit):** the jiggle item's zero per-frame cost, from the fact
  that its terms are already evaluated each frame. No profiling was run for this
  document; a `-O0` profile would not settle it either.
- **Unknown:** the gameplay worst frame and its GE/fill-rate split. That is #1480,
  and it is the gate for #1481.

## 8. Supersession

`docs/archive/visual-animation-audit.md` (2026-08-07) is spent: all twelve of its issues
(#836-#842, #845-#849, #829, #1070) are closed. It now reads as an open plan, so its
header is marked superseded and points here.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
