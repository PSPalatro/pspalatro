---
type: doc
status: done
area: animation
tags: [animation, spec]
---

# PSPalatro — Item Animation Requirements (Balatro V0.11 reference spec)

**Current** — The motion spec, §1-§5.8, each line cited against the reference Lua.
> **Purpose:** Reference spec for item animation — jokers, consumables, vouchers,
> boosters, shop cards. What the real game does, exactly, with the Lua line for
> each number: **evidence** of the reference's behaviour, not the port's
> contract. Read it to learn the behaviour and where it comes from; tune against
> `docs/design/animation-timing.md`, which owns the port's values (rule:
> `docs/design/animation-coverage-2026-09-15.md` §6). Update this file when the
> *reference reading* changes.
>
> **Source of truth:** the real Balatro V0.11 Lua in `<local>/tmp/opencode/balatro_ref`
> (Balatro is a LÖVE app — the Lua *is* the game; there is no engine behind it
> to be faithful to beyond this). All evidence below cites `file:line` in that
> tree. The C-port counterpart is the entity-event queue + anim pool
> (see `docs/archive/visual-animation-audit.md`, issues #838–#842).
>
> **Time bases:** all timings are in **seconds at GAMESPEED = 1**.
> - **`G.TIMERS.REAL`** (wall clock, `game.lua:2455`) — everything that is
>   *motion*: idle tilt, juice, hover, shake, text float/bump/pulse.
> - **`G.TIMERS.TOTAL`** (scaled by `SPEEDFACTOR` = GAMESPEED, `game.lua:2463`)
>   — the event queue default and the dissolve/explode/shatter particles
>   (`engine/event.lua:23` default timer; `engine/particles.lua:35-36` defaults
>   to `REAL`, but every burn op passes `timer_type = 'TOTAL'` explicitly).
>
> **Scope:** jokers, consumables (tarot / planet / spectral), vouchers, boosters,
> shop cards. Playing cards are out of scope **except** the shared primitives they
> use (§5) and the hand's focus/selection choreography (§2.6, added by #1522 —
> the hand *layout* and the play/discard areas are still owned elsewhere).

---

## 1. Ambient idle

### 1.1 Universal card tilt (ALL item types)

Every item card gets the same idle tilt: a slow per-card circular orbit of the
shader's "cursor" point plus a breathing tilt amount. Nothing is static.

- `ambient_tilt = 0.2` set at init (`card.lua:16`).
- **Per-card tilt orbit** (`card.lua:4381-4386`), computed every draw when the
  card is neither focused nor hovered:
  ```
  tilt_angle = REAL * (1.56 + (ID / 1.14212) % 1) + ID / 1.35122
  mx = ((0.5 + 0.5 * ambient_tilt * cos(tilt_angle)) * VT.w + VT.x + ROOM.T.x) * TILESIZE * TILESCALE
  my = ((0.5 + 0.5 * ambient_tilt * sin(tilt_angle)) * VT.h + VT.y + ROOM.T.y) * TILESIZE * TILESCALE
  amt = ambient_tilt * (0.5 + cos(tilt_angle)) * 0.3        -- tilt_factor = 0.3, card.lua:4374
  ```
  - `mx`/`my` trace a **circle of radius 0.1 × (half-w, half-h)** around the
    card center (0.5 · 0.2 · `VT.w` = 0.1 · half-width).
  - `amt` ∈ **0…0.12** (0.2 · (0.5+cos) · 0.3) — the shimmer/sheen strength.
- **Per-card angular frequency** `1.56 + (ID/1.14212)%1` rad/s → period
  **2.5–4.0 s**, unique per card because it comes from the object `ID`. Phase
  offset `ID/1.35122`.
- `mx`/`my`/`amt` feed the per-card shader uniforms `mouse_screen_pos`,
  `screen_scale`, `hovering` (`engine/sprite.lua:117-122`); `reduced_motion`
  forces `_no_tilt` → `hovering = 0` (`engine/sprite.lua:98`).
- **Per-card shader de-phase** so all cards do not shimmer in lockstep:
  - `unique_val = 1 − ID/1603301` (`card.lua:40`) — per-card value in the
    shader (foil/holo band phase).
  - shader `time` uniform: `123.33412 * (ID/1.14212) % 3000`
    (`engine/sprite.lua:124`) — a huge per-card time multiplier so bands move
    at slightly different rates.

### 1.2 Undiscovered items

An undiscovered item is overdrawn with the shared `?` sprite instead of its
art. The `?` **breathes** — scale and rotation wobble — and every undiscovered
card of a type moves **in lockstep** (no ID phase):

- `card.lua:4432-4439` (undiscovered joker/tarot/planet/spectral):
  ```
  scale_mod  = -0.05 + 0.05 * sin(1.8  * REAL)      -- range −0.10 … 0.00
  rotate_mod =  0.03 * sin(1.219 * REAL)            -- range ±0.03 rad
  ```
- Drawn via the shared sprite (`G.shared_undiscovered_joker` /
  `G.shared_undiscovered_tarot`) with `draw_shader('dissolve', …, scale_mod, rotate_mod)`.
- **Shop bypasses discovery** — shop/pack/voucher cards pass
  `bypass_discovery_center = true` (`common_events.lua:2127`), so shop items
  always show their art and the `?` only appears in owned areas.

### 1.3 Soul / legendary float

**The Soul** (legendary-collectible overlay) is the most animated idle in the
game (`card.lua:4505-4511`), drawn over the joker sprite:

```
scale  = 0.05 + 0.05*sin(1.8t) + 0.07*sin(14π * frac(t)) * (1 − frac(t))³
rotate = 0.10*sin(1.219t)      + 0.07*sin(5π  * t)       * (1 − frac(t))²
my     = 0.1  + 0.03*sin(1.8t)
```

- The `14π·frac(t)` term is a **1 Hz heartbeat kick**: 7 sine cycles per
  second multiplied by a `(1−frac)³` envelope that restarts at each whole
  second — a kick that slams in at t=0 and decays within the second.
- The `5π·t` rotation term is a continuous 2.5 Hz wobble on top.

**Legendary jokers with `soul_pos`** (`card.lua:4514-4525`) get a gentler
version — same sin frequencies but the heartbeat/rotate-kick amplitudes are
**×0.00** (terms literally multiplied by zero, left in for readability):

```
scale  = 0.07 + 0.02*sin(1.8t) + 0.00*sin(14π * frac(t)) * (1 − frac(t))³
rotate = 0.05*sin(1.219t)      + 0.00*sin(5π  * t)       * (1 − frac(t))²
my     = 0.1  + 0.03*sin(1.8t)
```

- **Hologram** is special: `2×` both mods (`2*scale_mod, 2*rotate_mod`) and
  `hover_tilt × 1.5` while drawing, drawn with the `'hologram'` shader instead
  of `'dissolve'` (`card.lua:4519-4524`).

### 1.4 Per-type differences

| Type | Idle signature | Notes |
|------|----------------|-------|
| Joker | ambient tilt + `?` breathe + soul float | debuff X is a static overlay (§4.3) |
| Tarot / Planet / Spectral | ambient tilt + `?` breathe | Soul float overlay; spectral also draws the `booster` frame (§4.3) |
| Voucher | ambient tilt + `voucher` frame overlay | frame static (§4.3) |
| Booster | ambient tilt + `booster` frame overlay, **1.27× size** (`card.lua:4684-4686`, `T.h/T.w = H/W*1.27`) | frame static (§4.3) |
| Shop cards | standard (or 1.27× for boosters) + **price + buy UI attached at −0.43 s** (§2.3) | discovery bypassed (§1.2) |

---

## 2. Interactivity

### 2.1 Hover (`card.lua:4308-4329`)

On hover, every frame:

- `juice_up(0.05, 0.03)` → via the ×0.4 wrapper (`card.lua:4335-4340`):
  scale amplitude **0.02**, rotation **±0.012**.
- `play_sound('paper1', pitch 0.9–1.1, vol 0.35)` — pitch is
  `math.random()*0.2 + 0.9` every frame (a soft papery loop, not a one-shot).
- Hover **zoom +0.05** in the scale spring (`engine/moveable.lua:424`:
  `des_scale = T.scale + zoom·(drag 0.1 | hover 0.05) + juice.scale`).
- Hover **tilt**: `amt = |hover_offset.y + hover_offset.x − 1| · 0.3`
  (`card.lua:4380-4381`, tilt_factor 0.3) — the tilt follows the cursor.
- Ability **tooltip** popup: `generate_UIBox_ability_table()` +
  `G.UIDEF.card_h_popup(self)` + `align_h_popup()`.

### 2.2 Focus

- **Focused tilt branch** (`card.lua:4375-4377`): cursor position plus a stored
  drag offset, `amt = |hover_offset.y + hover_offset.x − 1 + dx + dy − 1| · 0.3`
  — the shader cursor pins to the pointer, not the ambient orbit.
- `focused_ui` frame attached on focus (`card.lua:4313-4315`), removed when
  focus is lost (`card.lua:4152-4155`).
- **Use / Sell button UI** on highlight (`card.lua:4584-4610`):
  `G.UIDEF.use_and_sell_buttons(self)` attached at `"cr"` (jokers/consumeables)
  or `"bmi"` (pack cards), offset `{x=−0.4 or −0.1, y=0}` / `{x=0, y=0.65}`.

### 2.3 Buy sequence timeline

Evidence: `button_callbacks.lua:2347-2422` (`buy_from_shop`),
`UI_definitions.lua:792-870` (`create_shop_card_ui`).

| t (s) | Event |
|-------|-------|
| **−0.43** | Price + buy UI attach (`delay = 0.43`, `UI_definitions.lua:795`). Price DynaText `pop_in = 0` (immediate), `bump = true` — bump wobble at **2.666 rad/s** (`engine/text.lua:11`). |
| **0.0** | Press: `can_buy` check, `save_with_action`. |
| **+0.1** | `area:remove_card`, emplace into deck/jokers/consumeables, remove price/buy UI, **flip-from-back** via `draw_card(..., 'up', ...)` (`draw_card`, `common_events.lua:389`), `play_sound('card1')`, **`G.VIBRATION += 0.6`** (`common_events.lua:414`), `ease_dollars(−cost)` (non-zero cost). |
| settle | `buying_card` joker hooks, focus restore to jokers area, inflation re-cost. |

### 2.4 Sell sequence (`card.lua:1592-1640`)

| t (s) | Event |
|-------|-------|
| **0.0** | Buttons removed (`use_button`/`sell_button` removed), `selling_card` lock, `calculate_joker{selling_self}`. |
| **+0.2** | `play_sound('coin2')` + `juice_up(0.3, 0.4)` (scale 0.12 / rot ±0.16). |
| **+0.4** | `ease_dollars(sell_cost)` + `start_dissolve({G.C.GOLD})` — **gold dissolve burn**, 0.7 s linear dissolve, card removed at `1.05×` (0.735 s). |
| **+0.4…1.14** | Burn completes; sell stats, Verdant Leaf blind disable hook; lock released after burn. |

### 2.5 Redeem voucher (`card.lua:1815-1880`)

| t (s) | Event |
|-------|-------|
| **+0.4** | `juice_up(0.3, 0.5)` + `play_sound('card1')` + `play_sound('coin1')`; **name DynaText** (`pop_in = 0.6/SPEEDFACTOR`, `pop_in_rate 1.5×`, bump, float, shadow, rotate 1) attached top; **"REDEEMED" DynaText** (`pop_in = 1.4/SPEEDFACTOR`, rotate 2, `pitch_shift 0.25`) attached bottom. |
| 0.0+ | `ease_dollars(−cost)`, voucher usage + stats, `apply_to_run()`, buying_card joker hooks. |
| **+3.0** | `top_dynatext:pop_out(4)` + `bot_dynatext:pop_out(4)` (`delay 2.6` after the +0.4 attach), UI removed at +0.5 later. |

### 2.6 Hand card focus and selection (#1522)

`cardarea.lua:450-464` (hand branch of `CardArea:align_cards()`),
`card.lua:4308-4330` (`Card:hover`), `engine/moveable.lua:423-432`
(`Moveable:move_scale`). The hand is a `CardArea` with `config.type == 'hand'`.
Two states exist and the reference keeps them **separate but composable**.

**Selection** — "highlighted", the cards committed to the hand you are about to
play (`CardArea.highlighted`, capped at `config.highlight_limit` (stored as
`config.highlighted_limit`, `cardarea.lua:18`) = 5):

- **The highlighted card is lifted; its neighbours are not.** The Y term in the
  hand branch carries `- highlight_height`, and
  `highlight_height = G.HIGHLIGHT_H` when `card.highlighted`, else `0`
  (`cardarea.lua:458-460`).
- `G.HIGHLIGHT_H = 0.2*G.CARD_H` (`globals.lua:214`) with
  `G.CARD_H = 2.4*47/41` (`globals.lua:213`) → the lift is **20% of the card's
  own height**, in the area's units.
- **X does not depend on the highlight at all** — every card gets the same
  expression, `card.T.x = self.T.x + (self.T.w - self.card_w)*((k-1) /
  max(max_cards-1, 1) - 0.5*(#self.cards - max_cards)/…) + 0.5*(self.card_w -
  card.T.w)` (`cardarea.lua:456`). **The reference has no focused-card neighbour
  separation** — not for focus, not for selection. The fan re-spreads only when
  the card count or the area width changes (that is what the `max_cards`/
  `temp_limit` terms are for).
- **Selection changes neither scale nor rotation:** the rotation term
  (`card.T.r = 0.2*(-#self.cards/2 - 0.5 + k)/#self.cards`) has no highlight
  term either, so a selected card keeps its fan angle. Scale is untouched
  (a drag adds `zoom` +0.1, nothing else).
- Cards are re-sorted by X after each pass (`cardarea.lua:464`), so the draw
  order follows the fan.

**Focus** — the card under the cursor / the controller's `focused.target`:

- **No lift.** `Card:hover()` (`card.lua:4308-4329`) is `juice_up(0.05, 0.03)`
  (through the ×0.4 Card wrapper, `card.lua:4335-4340` → 0.02 scale, ±0.012
  rotation), the per-frame `paper1` loop at vol 0.35 and the ability popup. Y is
  untouched.
- **+5% scale while hovered** — the `zoom` term of `Moveable:move_scale`
  (`moveable.lua:424`): `des_scale = T.scale + zoom*((drag and 0.1 or 0) +
  (hover and 0.05 or 0)) + juice.scale`.
- **Cursor-following tilt** (`card.lua:4375-4381`): the shader cursor is pinned
  to the pointer and `amt = |hover_offset.y + hover_offset.x - 1 (+ the drag
  offsets)| * tilt_factor` (`tilt_factor = 0.3`). `reduced_motion` forces
  `_no_tilt` → `hovering = 0` (`engine/sprite.lua:98`), i.e. the tilt is the
  motion-gated part.
- **The focus cue is a white flash on the card, not a frame.**
  `Card:hover()` attaches `children.focused_ui = G.UIDEF.card_focus_ui(self)`
  once, when focus is acquired (`card.lua:4313-4315`), and removes it when focus
  is lost (`card.lua:4146-4148`). For a **hand** card that UIBox is a
  card-sized white overlay (`functions/UI_definitions.lua:289-310`:
  `colour = playing_card_colour`, alpha eased `1.5 → -1.5` over 0.2s, `'quad'`);
  for every other area it is a dark panel with a lighter outline instead. It is
  drawn **whatever the card's highlight state is** (`card.lua:4566-4570` —
  `focused_ui` is skipped in the child loop and drawn unconditionally after it),
  so **the focus and selection cues compose**: a selected card that is also
  focused shows the lift *and* the white flash.

**Motion.** Both the lift and the fan spread are `T.x`/`T.y` **targets** on the
moveable, eased by the exponential spring in `Moveable:move_xy`
(`moveable.lua:405-421`) — not by a fixed-duration tween, and not by an easing
curve. `reduced_motion` gates only the sinusoidal wobble terms in `align_cards`
and the tilt; the lift itself is still animated.

**Port reading:** `docs/design/animation-timing.md` §4 owns the values the port
ships for these two states; `docs/design/specs/ingame.md` §3 owns the tokens
they draw.

---

## 3. Feedback events (the big table)

The event layer runs on `G.TIMERS.TOTAL` (GAMESPEED-scaled) unless noted.
`juice_up` amplitudes below are *after* the ×0.4 Card wrapper
(`card.lua:4335-4340`).

| # | Event | Trigger | Animation | Duration | Easing | Sound | Evidence |
|---|-------|---------|-----------|----------|--------|-------|----------|
| 1 | **Joker scores** | joker/eval contribution during hand eval (`card_eval_status_text`) | `attention_text` floater (colour-coded by eval type) + `juice_up(0.6, 0.1)` (scale 0.24 / rot ±0.04) + `jiggle += 0.7` | hold `delay·1.25` (default 0.75 → 0.94 s) | square-decay floater (pop_in², text.lua) | eval-type sound at pitch `0.8 + 0.2·percent` | `common_events.lua:779, 892-895` |
| 2 | **Standalone effect** | joker's own activation (e.g. money jokers, per-round triggers) | `juice_card` helper: single `juice_up(0.7)` (0.28 / ±0.16) via immediate event | 0.4 s | juice sine×decay (§5.1) | joker-specific (`coin1` etc.) | `common_events.lua:1122-1124` |
| 3 | **Big hit** | card moved during play/eval (`draw_card`) | emplace + VIBRATION kick | instant | — | `card1` pitch `0.85 + percent·0.2/100`, vol 0.6 | `common_events.lua:414-416`; counters pulse: hand text `pulse(0.2/0.5)` + `chips2` (`common_events.lua:549-553, 62`) — **both wired now**: the text pulse landed as #1544 and the chip popup's `chips2` + `juice_up()` as #1549; the *counter* cues that play `chips2` (`state_events.lua:1041` on the round-score gain, `ease_discards`/`ease_hands_played` at `:137, :176`) remain open. The blind-sprite `juice_up(0.05, 0.02)` this row used to carry is the **boss debuff warning**, not a big hit — see the correction below |
| 4 | **Tarot use** | `use_consumeable` (`mod_conv`/`suit_conv` path) | used tarot `juice_up(0.3, 0.5)` (0.12 / ±0.2); each target card **flips**, juices | +0.4 pre-roll, 0.15 s stagger per card | linear events | `tarot1` at start, `card1` (pitch 1.15→0.85 ramp) on first flips, `tarot2` (pitch 0.85→1.15) on re-flips | `card.lua:1104-1150` |
| 5 | **Hand-card conversion** | tarot/spectral that changes cards (Strength/Death/suit/enhance) | target cards: flip → `set_ability`/`set_base`/`change_suit` (0.1 s apart) → re-flip + juice (0.15 s apart) | ~0.9 s per card cycle | linear | as row 4 | `card.lua:1118-1150` |
| 6 | **Edition applied** | `set_edition` on a joker/consumable in hand | `juice_up(1.0, 0.5)` (0.4 / ±0.2) after 0.2 s; sheen shader appears (holo/foil/polychrome/negative) | 0.2 s delay + 0.4 s juice | juice sine×decay | `foil1` (1.2, 0.4) / `holo1` (1.9, 0.4) / `polychrome1` (1.2, 0.7) / `negative` (1.5, 0.4) | `card.lua:430-441` |
| 7 | **Seal applied** | `set_seal` on a card | `juice_up(0.3, 0.3)` (0.12 / ±0.12) after 0.3 s; seal sprite overlays | 0.3 s delay + 0.4 s juice | juice sine×decay | `gold_seal` (1.2, 0.4) | `card.lua:475-486` |
| 8 | **Reveal / materialize** | card created in shop/pack/jokers/consumeables (`create_card` → `start_materialize`) | **dissolve 1 → 0** (reverse burn), `juice_up()`, particle fountain; per-set colours below | 0.6 s (`0.6·timefac`) | **linear** dissolve | `materialize` sound (unless silent); first-of-frame gate `G.last_materialized` | `card.lua:2185-2215` |
| 9 | **Destroy / dissolve** | `start_dissolve` (sell, consumed tarot, removals) | **dissolve 0 → 1** burn mask + particle sputter; remove at 1.05× | 0.7 s (`0.7·dissolve_time_fac`) | **linear** (`ease_to 1` at `1·dt`, remove `1.05·dt`) | `whoosh2` + `crumple1..5` (pitch 0.9–1.1, vol 0.5) | `card.lua:2132-2180` |
| 10 | **Explode** | `Card:explode` (booster open, die/destroy effects) | three-part: wiggle juice (§5.3) 0→1.5×; dissolve → 0.3 at 0.9×; burst particles; dissolve → 1; remove | `1.3·sqrt(GAMESPEED)` = **1.3 s** at GS 1 | linear dissolves | `explosion_buildup1` at start, `explosion_release1` + `VIBRATION += 1` at 0.9× | `card.lua:1975-2069` |
| 11 | **Shatter** | Glass Card / `Card:shatter` | dissolve 0 → 1 at 0.5× (0.35 s) + pale-white particle shards; remove at 0.55× (0.385 s) | 0.7 s total | linear | `glass1..6` + `generic1` (pitch 0.9–1.1, vol 0.5) | `card.lua:2081-2130` |
| 12 | **Consumed** | tarot/planet/spectral used (`use_card` non-booster path) | the used consumable itself `start_dissolve()` after the use events | 0.7 s burn | linear | whoosh2 + crumple | `button_callbacks.lua:2193-2195` |
| 13 | **Debuff** | `set_debuff(true)` | **static** debuff X overlay (`'debuff'` shader) — no pulse; juice only from the applying effect | static | — | none | `card.lua:526-539` (state), `4529-4533` (draw) |
| 14 | **Sustain loop** | long-running per-frame conditions (e.g. repeating jokers) | `juice_card_until`: re-`juice_up(0.1, 0.1)` (0.04 / ±0.04) every **0.8 s** while `eval_func(card)` is true; `REAL` timer so it runs during slow-mo | until condition ends | juice sine×decay | none | `common_events.lua:1156-1163` |
| 15 | **Buy / sell** | `buy_from_shop` / `sell_card` | full sequences §2.3 / §2.4 | 0.1 s flip-in / 1.14 s sell burn | linear + spring | `card1` (buy), `coin2` + dissolve sounds (sell) | `button_callbacks.lua:2347-2422`, `card.lua:1592-1640` |
| 16 | **Voucher redeem** | `Card:redeem` | §2.5 sequence | +0.4 attach → +3.0 pop_out | pop_in² + pop_out² | `card1` + `coin1` | `card.lua:1815-1880` |

**Correction (2026-09-17, #1537): the blind-sprite juice is not a big-hit effect.** Row 3 used to
carry "blind sprite `juice_up(0.05, 0.02)` (`game.lua:2516`)". That line sits inside
`if G.GAME.blind and G.boss_throw_hand and self.STATE == self.STATES.SELECTING_HAND`
(`game.lua:2495-2517`) — the pre-play warning that the boss will reject the hand you are
*highlighting*, armed by `CardArea:parse_highlighted()` → `G.GAME.blind:debuff_hand(...)`
(`cardarea.lua:162-171`). Its feedback is the warning text, the blind-sprite juice and `chips1`
at pitch `math.random()*0.1 + 0.55`, vol 0.12. It is tracked separately in #1537 — do not look for
it in a big-hit pass, and note the port also decides the boss's verdict at *score* time
(`src/events_score.c:1083`) rather than while selecting, which is a behavioural difference.

**Correction (2026-09-19, #1539/#1548): the two halves of that feedback have landed.** The warning
that fires while the hand is still being chosen is `game_util_boss_warning_update()` /
`..._active()` / `..._text()` (`src/util_boss.c`, drawn in `game_draw_ingame`; CHG-1539-boss-warning.md),
so the port now warns before the player commits instead of only refusing at press time. The
blind-sprite juice followed in #1548 (CHG-1548-blind-chip-juice.md): the kick is
`juice_scale_mod(0.05, t)` on the sidebar blind chip's `anim_scale`, driven by the warning's own
entry counter (`game_util_boss_warning_epoch()`), once per transition. Row 3's other secondary, the
counters pulse, landed in #1543 (CHG-1543-counters-pulse.md) as this sidebar's text pulses
(`pulse(0.2)` on the hand name, `pulse(0.5)` on the chip total); its `chips2` sound is still absent
from the port's sound map. **Corrected 2026-09-19 (#1623):** the triggers are #1543's, but the curve
is not — the reference's pulse is per letter (`engine/text.lua:216-225`), so the port arms
`TEXT_EFFECT_PULSE` on those three nodes instead of scaling the whole label
(`CHG-1623-anim-pulse-wavefront.md`).

**Materialize per-set colours** (`card.lua:2187-2196`):

| Set | Colour |
|-----|--------|
| Joker | `G.C.RARITY[rarity]` — rarity colour (§4.4) |
| Planet | `SECONDARY_SET.Planet` |
| Tarot | `SECONDARY_SET.Tarot` |
| Spectral | `SECONDARY_SET.Spectral` |
| Booster | `G.C.BOOSTER` |
| Voucher | `{SECONDARY_SET.Voucher, CLEAR}` |
| Default | `G.C.GREEN` |

**Dissolve default colours** (`card.lua:2136`): `{BLACK, ORANGE, RED, GOLD, JOKER_GREY}`.
Sell passes `{G.C.GOLD}` (`card.lua:1611`); booster contents materialize with
`{WHITE, WHITE}` (`card.lua:1797`).

---

## 4. Editions & states

### 4.1 Shared shimmer vector (`card.lua:4349-4352`)

Every shader pass receives the same two uniforms, computed per card per frame:

```
send_to_shader[1] = min(VT.r * 3, 1) + REAL/28 + (juice ? juice.r * 20 : 0) + tilt_var.amt
send_to_shader[2] = REAL
```

- **All sheens drift continuously** — the `REAL/28` term advances every frame
  regardless of state (this is the base foil/holo band motion).
- **Swirl on juice** — a juice kick is multiplied **×20** into the uniform, so
  holo/foil bands whip when the card is juiced.
- Rotation contributes via `VT.r` (clamped) and tilt via `tilt_var.amt`.
- `send_to_shader[2]` is the shader `time` (in addition to the de-phase
  `123.33412·(ID/1.14212)%3000` of §1.1).

### 4.2 Edition table

| Edition | Look | Motion | Evidence |
|---------|------|--------|----------|
| **Holo** | animated rainbow sheen | animated: driven by `REAL/28` drift + ×20 juice swirl; edition colours themselves animate (`C.EDITION` RGB sin waves at 1.5 Hz, `game.lua:2473-2478`) | draw `'holo'` over center+front, `card.lua:4455-4459` |
| **Foil** | subtle moving bands | animated: `REAL/28` drift + juice swirl; per-card phase from `unique_val = 1−ID/1603301` | draw `'foil'`, `card.lua:4461-4465` |
| **Polychrome** | rainbow shimmer | animated: same uniform drift, heavier volume (0.7) on the apply sound | draw `'polychrome'`, `card.lua:4467-4471` |
| **Negative** | **STATIC inversion** | the base sprite is drawn through `'negative'` (inverted colours) with the same drifting uniforms — the inversion itself is static; the motion is the band/shimmer pass on top | `card.lua:4419-4423` |
| **Negative shine** | animated bands on top | `'negative_shine'` overlay drawn after the inversion (edge glow bands, same uniform drift) | `card.lua:4473` |

Draw order within a card pass (when any of edition/seal/sticker/debuff/etc. is
present, `card.lua:4446`): negative base → voucher/booster frame → holo → foil →
polychrome → negative_shine → seal → stickers → soul → debuff → played.

### 4.3 Frames & states table

All static — **no pulse, no idle motion**; the only animation is the shared
shimmer uniform drift (§4.1). Juice happens **only at apply time** (the event
rows in §3).

| Overlay | Drawn with | Evidence | Animated? |
|---------|-----------|----------|-----------|
| Voucher frame | `'voucher'` shader over center | `card.lua:4449` | static |
| Booster frame | `'booster'` shader over center (also Spectral) | `card.lua:4452` | static |
| Eternal / Perishable / Rental stickers | sticker sprite via `'dissolve'` + `'voucher'` (shimmer) | `card.lua:4479-4500` | static art, shimmer only |
| Debuff X | `'debuff'` shader | `card.lua:4529-4533` | static — no pulse (§3 row 13) |
| Played / greyed | `'played'` shader | `card.lua:4535-4539` | static |
| Invisible Joker | `'voucher'` shader (its "empty" frame) | `card.lua:4442` | static |
| Antimatter | `'negative'` + `'negative_shine'` | `card.lua:4419, 4473` | static inversion + shine |

### 4.4 Rarity

**Not animated in the reference.** Rarity has exactly two visual effects:

1. **Materialize particle colour** — jokers spawn with `G.C.RARITY[rarity]`
   particles (`card.lua:2191`; palette `globals.lua:380-385`:
   `#009dff, #4BC292, #fe5f55, #b26cbb`).
2. **Tooltip badge** — rarity shown in the hover popup, not on the card body.

There is no rarity glow, pulse, or frame animation anywhere in the idle state.

---

## 5. Motion language (shared primitives)

### 5.1 juice_up (`engine/moveable.lua:250-265`, `card.lua:4335-4340`)

The universal "kick". 0.4 s from `start_time` to `end_time = REAL + 0.4`
(`moveable.lua:254`):

```
juice.scale = scale_amt * sin(50.8 * (REAL − start)) * max(0, ((end − REAL) / (end − start)))³   -- moveable.lua:272
juice.r     = r_amt     * sin(40.8 * (REAL − start)) * max(0, ((end − REAL) / (end − start)))²   -- moveable.lua:273
```

- **Pre-dip**: `VT.scale = 1 − 0.6·amount` at start (`moveable.lua:264`) — the
  card shrinks a beat before kicking.
- **Rotation ×2**: juice rotation enters the r spring doubled
  (`moveable.lua:452`: `des_r = T.r + 0.015·vel.x/dt + juice.r*2`).
- **`reduced_motion` gate**: `if G.SETTINGS.reduced_motion then return end`
  (`moveable.lua:251`) — the kick never starts.
- **Card wrapper** (`card.lua:4335-4340`): `scale = scale·0.4` (default 0.11),
  `rot_amt = ±0.4·rot_amount` (random sign), or random ±0.16 if no rotation
  given.

**Amplitude table** (post-wrapper scale / rotation):

| Call site | amount / rot_amt | scale amp | rot amp | Evidence |
|-----------|------------------|-----------|---------|----------|
| Hover | 0.05 / 0.03 | 0.02 | ±0.012 | `card.lua:4309` |
| Sell | 0.3 / 0.4 | 0.12 | ±0.16 | `card.lua:1605` |
| Redeem voucher | 0.3 / 0.5 | 0.12 | ±0.20 | `card.lua:1831` |
| Eval score | 0.6 / 0.1 | 0.24 | ±0.04 | `common_events.lua:894` |
| Edition apply | 1.0 / 0.5 | 0.40 | ±0.20 | `card.lua:434` |
| Tarot use | 0.3 / 0.5 | 0.12 | ±0.20 | `card.lua:1113` |
| Sustain loop | 0.1 / 0.1 | 0.04 | ±0.04 | `common_events.lua:1159` |
| Materialize | () default | 0.16 | ±0.16 | `card.lua:2198` |
| Standalone effect | 0.7 | 0.28 | ±0.16 | `common_events.lua:1123` |

### 5.2 Dissolve / materialize burn

One shared mechanism: a `dissolve` value 0→1 that the `'dissolve'` shader mask
uses (`engine/sprite.lua:123` sends it every pass), with **linear** easing
(`Event` ease `func = (t) → t`).

| Op | `dissolve_time` | dissolve ramp | remove at | particles (timer/scale/speed/lifespan) | sounds | evidence |
|----|-----------------|---------------|-----------|-----------------------------------------|--------|----------|
| `start_dissolve` | 0.7 · fac | 0 → 1 over `1·dt` | `1.05·dt` | 0.01× / 0.1 / 2 / 0.7× | whoosh2 + crumple1..5 | `card.lua:2132-2180` |
| `explode` | 1.3·√GS | → 0.3 at 0.9×, → 1 at 1.0× | `1.5×` | burst: pulse_max 30, 0.003 / 0.6 / 15 / 0.5 | explosion_buildup1 / release1 | `card.lua:1975-2069` |
| `shatter` | 0.7 | 0 → 1 at 0.5× | `0.55×` | 0.007× / 0.3 / 4 / 0.5× | glass1..6 + generic1 | `card.lua:2081-2130` |
| `start_materialize` | 0.6 · fac | **1 → 0** (reverse) | — | 0.025× / 0.25 / 3 / 0.7× | materialize (gated) | `card.lua:2185-2215` |

Particles fade out via `childParts:fade(...)` (eased `fade_alpha`). Colours per
op in §3.

### 5.3 Explode wiggle (`card.lua:1984-2014`)

During the explode the card shakes with a three-oscillator wiggle scaled by
explode progress (`percent = (TOTAL − start) / explode_time`):

```
juice.r     = 0.05 * (sin(5·TOTAL) + cos(0.33 + 41.15332·TOTAL) + cos(67.12·TOTAL)) * percent
juice.scale = 0.15 * percent
```

- `juice.handled_elsewhere = true` — the event drives the values directly
  instead of `move_juice`.
- Three incoherent frequencies (5, 41.15, 67.12 rad/s) make the shake read as
  violent jitter, ramping up as the dissolve progresses.

### 5.4 Flip (`card.lua:4115-4144`, `engine/moveable.lua:434-445`)

- Sets `pinch.x = true`; `move_wh` then drives the width:
  `VT.w += 8·dt·(pinch.x and −1)·T.w` (`moveable.lua:440`) — **horizontal
  pinch at 8·T.w/s, linear**.
- Sprite face swaps when `VT.w <= 0` (`card.lua:4122-4134`), then the pinch
  reverses; full front→back→front is ~0.25 s.
- Sounds per context: `card1` on tarot conversion flips, `tarot2` on re-flips
  (§3 rows 4-5).

### 5.5 Movement tween (`engine/moveable.lua:405-457`)

Frame spring on the visual transform (target `T` → visual `VT`), updated with
`real_dt`:

```
exp_times.xy    = exp(−50 · real_dt)      -- game.lua:2602
exp_times.scale = exp(−60 · real_dt)      -- game.lua:2603
exp_times.r     = exp(−190 · real_dt)     -- game.lua:2604
max_vel         = 70 · move_dt            -- game.lua:2608 (velocity clamp, moveable.lua:410-413)
velocity += (1 − exp) · (T − VT) · 35 · dt   -- moveable.lua:408-409
des_scale = T.scale + zoom·(drag 0.1 | hover 0.05) + juice.scale   -- moveable.lua:424
des_r     = T.r + 0.015 · vel.x/dt + juice.r·2                      -- moveable.lua:452
```

- xy and scale springs are *underdamped-ish* (50/60), rotation is tight (190).
- `max_vel` clamps long-distance warps (deck → hand) so cards glide, not teleport.
- Pinch (5.4) bypasses the spring entirely (linear width drive).

### 5.6 Screen shake (`game.lua` jiggle / VIBRATION, `common_events.lua:1126-1153`)

`update_canvas_juice(dt)` runs every frame and recomputes the room transform:

```
shake_amt = screenshake/100 · 3          -- 0 if reduced_motion; 0 if shake_amt < 0.05
jiggle   *= (1 − 5·dt)                   -- decay; impulse sources add +3 (game.lua:3077+), +0.7 per eval (common_events.lua:895)
T.r = (0.001·sin(0.3·REAL) + 0.002·jiggle·sin(39.913·REAL)) · shake_amt
T.x = ORIG.x + shake_amt·(0.015·sin(0.913·REAL) + 0.01·(jiggle·shake_amt)·sin(19.913·REAL) + cursor term·0.01)
T.y = ORIG.y + shake_amt·(0.015·sin(0.952·REAL) + 0.01·(jiggle·shake_amt)·sin(21.913·REAL) + cursor term·0.01)
```

- Low-freq sway (0.3/0.91/0.95 rad/s) + high-freq jiggle (19.9/21.9/39.9 rad/s)
  scaled by the decaying `jiggle` accumulator.
- **VIBRATION** is a separate rumble accumulator:
  `CURR = min(1, CURR + VIBRATION + JIGGLE·0.2)`, decay `(1−15·dt)`, sent to
  gamepad at 0.4× when rumble enabled (`common_events.lua:1148-1153`).
- Impulse table: buy/draw `+0.6` (`common_events.lua:414`), shop coin `+0.4`
  (`:1058`), round-eval `+1` (`:1090`), explode `+1` (`card.lua:2051`),
  focus change `+0.7` (`engine/controller.lua:1235`), UI drops `+3` (per-pack,
  blind select, round eval), splash `+1…+2` (`game.lua:1421/1609/1622`).
- **Cursor-follow term deliberately omitted (#1785).** The reference adds
  `(eased_cursor_pos − room_center)·0.01` to T.x/T.y — a ≤2.4px parallax
  drift toward the mouse that also vanishes at shake_amt 0 (the eased
  cursor IS center then). The PSP has no pointer, and a D-pad-focus
  substitute would be novel behaviour rather than parity, so the port
  drops the term (`shake_math.c:31-44`). T.r and both sine pairs are exact.

### 5.7 Particles (`engine/particles.lua`)

- **Emission**: `timer` (s between spawns), `lifespan`, `speed`, `scale`,
  `pulse_max` (capped at 20, `:42`), `fill` (spawn offset across the card
  rect), `vel_variation`; spawned at `pulse_max`/`max` or `added_this_frame`
  cap 20 (`:63-92`).
- **Triangle envelope** (`:117-122`):
  ```
  e_curr = min(2·min((age/lifespan)·scale, scale·((lifespan − age)/lifespan)), scale)
  ```
  grow-in, fade-out, peak at half-life; velocity decays 0.07·dt (`:141`).
- **fade()** eases `fade_alpha` to 1 (used by dissolve/explode/skip events),
  alpha multiplies draw colour (`:150-161`).
- **initialize** pre-runs 60 steps of 15/60 s so fields (e.g. booster sparkles)
  are already populated on first draw (`:49-56`).
- Draw is a per-particle quad, colour = `pseudorandom_element(colours)`,
  rotation from `r_vel`.

### 5.8 Text (`engine/text.lua`)

DynaText per-letter effects (all gated by `reduced_motion`, all `REAL`-based):

| Effect | Formula / constants | Evidence |
|--------|--------------------:|----------|
| float | `offset.y = sqrt(scale)·(2 + (FONTSCALE/TILESIZE)·2000·sin(2.666·REAL + 200·k)) + 60·(scale−1)` | `:225` |
| bump | `offset.y = bump_amount·sqrt(scale)·7·max(0, (5+bump_rate)·sin(bump_rate·REAL + 200·k) − 3 − bump_rate)`; `bump_rate = 2.666` | `:11, :226` |
| rotate | `r = ±(0.2·(−len/2 − 0.5 + k)/len + 0.02·sin(2·REAL + k))` | `:214` |
| pulse | `scale += (1/pulse.width)·pulse.amount·max(min((pulse.start − REAL)·speed + k + width, (REAL − pulse.start)·speed − k + width + 2), 0)`; `pulse()` uses `speed 40, width 2.5, amount 0.2` | `:215-222, :242-246` |
| pop_in | `letter.pop_in = min(1, max((REAL − pop_in − created)·#string·pop_in_rate − k + 1, 0))`, squared; `pop_in_rate` default 3 | `:10, :192-194` |
| pop_out | `letter.pop_in = max(min_cycle − (REAL − pop_out_time)·pop_out/min_cycle, 0)`, squared; `pop_out(n)` | `:156-158, :187-189` |

### 5.9 Booster pack flow

Sequence (evidence: `button_callbacks.lua:2114-2122` → `card.lua:1683-1800`
`Card:open` → `game.lua:3329-3580` per-pack updates → `button_callbacks.lua:2501-2527` close):

1. **Shop**: `use_card` on the pack (booster path) — shop pushed down
   (`offset.y = ROOM.T.y + 29`), pack UI removed, card moved to `G.play`
   (`draw_card 'up'`).
2. **Open** (`Card:open`): +0.2 s cost juice (`juice_up()` + ease_dollars);
   **+0.4 s `self:explode()`** (§5.3, 1.3 s).
3. **Contents materialize at pack position**: at +1.3·√GS, each card created
   with `T.x/T.y = pack` position and `start_materialize({WHITE, WHITE}, nil,
   1.5·GAMESPEED)` → 0.9 s materialize; at +1.3·√GS the cards are emplaced into
   `G.pack_cards`.
4. **UI drop**: the pack UIBox attaches `align tmi, offset y = ROOM.T.y + 9`,
   then `alignment.offset.y = −2.2` (drop from above) + **`jiggle += 3`**
   (`game.lua:3353-3355` etc.); background colour eases to the pack state.
5. **Per-pack ambient particles** (all `fill`, `attach ROOM_ATTACH`,
   `initialize`, `fade(1,0)` immediately):

   | Pack | Emitter | Params (timer/scale/lifespan/speed) | Colours | Evidence |
   |------|---------|-------------------------------------|---------|----------|
   | Arcana | sparkles | 0.015 / 0.2 / 1 / 1.1 | WHITE, lighten(PURPLE,0.4/0.2), lighten(GOLD,0.2) | `game.lua:3337` |
   | Spectral | sparkles | 0.015 / 0.1 / 3 / 0.2 | WHITE, lighten(GOLD,0.2) | `game.lua:3388` |
   | Standard | sparkles | 0.015 / 0.3 / 3 / 0.2 | BLACK, RED | `game.lua:3439` |
   | Celestial | **stars** | 0.07 / 0.1 / 15 / 0.1 | WHITE, #a7d6e0, #fddca0 | `game.lua:3525` |
   | Celestial | **meteors** | 2 / 0.05 / 1.5 / 4 | WHITE | `game.lua:3536` |
   | Buffoon | — (none) | — | — | `game.lua:3488` |
6. **Close** (`skip_booster` / consumeable end): particles `fade(1·delayfac)`,
   pack UI `offset.y` slides back to `ROOM.T.y + 9` then removed; focus
   restored.

---

## 6. Priority (C-port tuning targets)

Ordered by "how much of the Balatro look is missing if this is absent".
Reference lines are the tuning spec; the C-port equivalents are the entity-event
queue + anim pool + particles from the audit (#838-#842).

### P0 — the "looks like Balatro" floor (ship first)

1. **Universal idle tilt** (§1.1) — per-card angular freq + phase from ID,
   circle orbit, amt 0…0.12. The single most-watched idle motion.
2. **Hover** (§2.1) — juice_up(0.05, 0.03), `paper1` loop, +0.05 zoom, hover tilt.
3. **juice_up primitive** (§5.1) — 0.4 s sine×decay, pre-dip, ×2 rotation.
4. **Buy sequence** (§2.3) — price attach at −0.43 s, flip-from-back, card1,
   VIBRATION +0.6, ease_dollars.
5. **Sell sequence** (§2.4) — coin2, juice(0.3, 0.4), gold dissolve burn.
6. **Undiscovered `?` breathe** (§1.2) — scale −0.10…0.00 / rot ±0.03.
7. **Materialize / dissolve burn** (§5.2) — 0.6/0.7 s linear mask, per-set
   colours, particle sputter.
8. **Shimmer drift + edition overlays** (§4.1, §4.2) — REAL/28 drift, ×20 juice
   swirl, holo/foil/polychrome/negative draw order.

### P1 — choreography & feedback events

1. **Focus UI + use/sell buttons** (§2.2).
2. **Tarot/planet use** (§3 row 4) — tarot1 + juice(0.3, 0.5), consumed dissolve.
3. **Hand-card conversion choreography** (§3 row 5) — staggered flips,
   card1/tarot2 pitch ramps.
4. **Edition apply** (§3 row 6) — juice(1.0, 0.5) + per-edition sound.
5. **Seal apply** (§3 row 7) — juice(0.3, 0.3) + gold_seal.
6. **Explode + shatter** (§3 rows 10-11) — 1.3 s wiggle, burst particles,
   glass/buildup/release sounds.
7. **Redeem voucher** (§2.5) — name + REDEEMED pop_in, pop_out(4) at +3.0.
8. **Debuff + static state overlays** (§4.3) — debuff X, played/greyed,
   voucher/booster frames, stickers (static, no pulse).

### P2 — polish

1. **Soul / legendary float** (§1.3) — heartbeat kick, soul_pos, Hologram
   2×/1.5×.
2. **Scoring feedback juice** (§3 rows 1-3) — eval juice_up(0.6, 0.1),
   jiggle +0.7, VIBRATION +0.6 per card.
3. **Screen shake + jiggle + rumble** (§5.6) — ROOM.T formulas, decay,
   VIBRATION accumulation.
4. **Sustain-loop juice** (§3 row 14) — `juice_card_until` 0.8 s re-juice.
5. **Particles + text effects** (§5.7, §5.8) — envelope, fade, float/bump/
   pulse/pop_in.
6. **Booster pack flow + ambient particles** (§5.9) — explode → materialize →
   drop jiggle → per-pack emitter table.

**Reduced motion:** the reference gates *animated inputs*, not the state —
`juice_up` never starts (`moveable.lua:251`), shader tilt sends 0
(`sprite.lua:98`), text effects zero out, screenshake 0
(`common_events.lua:1133`). Motion driven by `G.TIMERS.REAL` (wall clock) is
**frame-rate independent by construction** — the C port must keep all idle
motion on a seconds clock, never per-frame counters, or tilt/sheen speed will
track FPS.

## See Also

- [[docs/design/animation-timing|Animation Timing]]
- [[docs/design/animation-coverage-2026-09-15|Animation Coverage]]
- [[docs/architecture/game-systems|Game Systems]]
