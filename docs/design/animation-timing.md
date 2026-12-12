---
type: doc
status: done
area: project
tags: [animation,timing]
---

# Animation Timing Spec — PSPalatro

**Current** — Animation timing spec — durations and easings the port uses.
**Purpose:** The port's **canonical** animation durations, easing types and
sequencing — the values the C implements, in frames at 60 Hz. Tune against this
file. `docs/animation-requirements.md` holds the *reference's* numbers with their
Lua line cites: evidence of what Balatro V0.11 does, not of what this port does.
Ownership rule and the audit behind it: `docs/design/animation-coverage-2026-09-15.md` §6.

---

## 1. Screen transitions

| Transition | Duration | Easing | In | Easing | Notes |
|-----------|:--------:|--------|:---:|-------|-------|
| Menu → Run Config | — | — | — | — | Cut — the `sub_stage` write *is* the switch (`ui_menu_enter_run_setup()`, `src/ui/ui_menu.c:22`; the second copy at `src/input/input_menu.c:597`) |
| Menu → Blind Select | 0.3s hold | — | 0.3s | `EASE_OUT_CUBIC` | **Cover, not a slide** — the shuffle/deal splash and the menu's own fade-to-black (`src/screen/menu.c:257-311`), then the cover held opaque across the switch and eased off over the arriving screen (`game_start_run_cover()`, `src/game_state.c:883`). See the run-start note below |
| Blind Select → In-Game | 0.3s | `EASE_IN_QUAD` | 0.2s | `EASE_OUT_CUBIC` | Pane slide |
| In-Game → Cash Out | — | — | — | — | Cut — a same-stage `sub_stage` switch (`src/events_actions.c:411`), and the #844 mask is skipped from inside an event coroutine; the cash-out panel's own rise carries the motion (#841): 24 frames (0.4s), `cash_out_panel_y` 100→160, applied to the panel subtree (#2461) |
| Cash Out → Shop | 0.3s | `EASE_IN_QUAD` | 0.2s | `EASE_OUT_CUBIC` | Pane slide |
| Shop → Blind Select | 0.3s | `EASE_IN_QUAD` | 0.2s | `EASE_OUT_CUBIC` | Pane slide |
| In-Game → Game Over | — | — | — | — | Cut — the loss is INGAME + `GAME_SUBSTAGE_INGAME_LOST_END` (`src/events_actions.c:702`), not a stage change; the game-over panel slides in over 0.33s (#842). `GAME_STAGE_GAME_OVER` is reachable only by debug warp (`src/input/qa_driver.c:124`) |

**Only a stage change slides.** The pane motion is one mechanism with one owner: `game_go_to_stage()`
(`src/game_state.c:836`) defers the switch when the *stage* differs and `src/draw_core.c` translates the
stage-UI draw while it does (`game_transition_slide_px()`, `src/draw_core.c:1007`). A same-stage
`sub_stage` change never enters that machine, so the rows above without a duration are cuts — or, where
the arriving screen has one, that screen's own entrance animation. Durations and easings are Issue
#439's, unchanged by #1676; the **visual** was a fade-to-black until #1676 and is a slide for every leg
that goes through the transition machine.

**The phase's panes translate; the background does not.** The outgoing screen slides one screen width
off — leftward for a forward phase step (menu → blinds → ingame → shop → next blind), rightward when
backing out towards the menu — and the incoming one slides on from the opposite side. The reference
moves screens the same way, by easing a `UIBox`'s offset
(`engine/moveable.lua:405 Moveable:move_xy`; e.g. the shop leaving in
`functions/button_callbacks.lua:2434`), and masks the screen changes it does *not* move with the screen
wipe, not a fade (see the run-start note below). The port applies the
translate with `sceGuOffset` over the stage-UI draw (`src/draw_core.c`), the mechanism the screen
shake uses, so the animated background field, the vignette and the overlays stay put and only the
phase's own UI moves.

**The switch is unchanged.** `game_go_to_stage()` still defers the stage change until the outgoing
pane has cleared the screen (0.3s), and the incoming pane is in place 0.2s after that; settled frames
render the identity transform, so no frame outside a transition moves. Under `reduced_motion` nothing
translates and the switch is a cut — the same promise the sub-stage fade below makes.

**One leg is deliberately masked, not slid: menu → blind select (the run start).** The reference does
not move a pane here — `G.FUNCS.start_run` (`functions/button_callbacks.lua:2901`) wraps the screen
change in `G.FUNCS.wipe_on()` / `wipe_off()`: an opaque cover built at `:3028` and eased back out at
`:3072`, which **outlives the switch** (a ~0.3s hold, then the cover's colour alpha eases to 0 over
0.3s) while the arriving screen is already behind it. `Moveable:move_xy` is what carries in-room panes
such as the shop's exit (`functions/button_callbacks.lua:2434`), not this one. The port's run start is
the same *kind* of thing: `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS` plays the shuffle/deal splash and
the menu's own fade-to-black (`src/screen/menu.c:257-311`) and `game_start_run()` then writes
`GAME_STAGE_BLINDS` directly (`src/game_state.c:466`, PSP-297). Sliding it is not a thing the port can
do: the #1676 offset brackets the whole stage-UI draw and the splash's full-screen black quad
(`src/screen/menu.c:305`) is painted inside it, so the leg would translate a black slab off the screen
rather than a pane; and `game_switch_stage()`'s BLINDS case (`src/game_state.c:738-742`) would call
`game_go_to_next_blind()` on top of `start_run()`'s own blind init. The leg therefore keeps its cover
— decided in issue #1724 / CHG-1724. Issue #1729 gave that cover the other half of the reference's
motion, which #1724 recorded as missing: the port's cover used to die with the menu tree at the switch,
so the reveal was a cut out of full black.

**The run-start cover outlives the switch.** The port's cover for this leg is the #844 mask
(`sub_transition_alpha`, drawn over the stage UI at `src/draw_core.c:1137`), so it can: it is armed
**opaque on the frame of the switch**, held **0.3s**, then eased to 0 over **0.3s** with
`EASE_OUT_CUBIC` (`game_start_run_cover()`, `src/game_state.c:883`). Every entry into BLINDS that
bypasses `game_go_to_stage()` arms it — New Run and Challenge at the tail of `game_start_run()`
(`src/game_state.c:517`) and the three Continue writes (`src/input/input_menu.c:212`, `:583`, `:747`),
which had no cover at all before. Durations are the reference's own (`wipe_off`,
`functions/button_callbacks.lua:3072`: `delay(0.3)` with the cover still opaque, then the cover's
colour alpha eased 4 → 0 over 0.3s), not the #844 sub-stage fade's 0.15s/0.18s — that pair exists to
keep a *cut* it is masking short, and this leg has no fade-*in* half to pair with (the screen behind is
already black on the splash path, and the Continue path replaces the screen outright), so the whole
animation is the hold and the out-fade. The curve is the mask's (#844), so one quad keeps one "ease
off" curve; the reference's own ease is linear. `reduced_motion` keeps its promise: no cover is armed
and the change stays a cut.

---

## 2. Overlay animations

"Overlay" is not one mechanism. The screens the old single row listed reach the frame by four
different paths, and only the first of them is the instant show/hide the decision note is about.

| Screens | Show | Hide | Mechanism |
|---------|:----:|:----:|-----------|
| Collection, Profile, Language — the three `ScreenDef` rows whose `overlay_id` is non-zero (`src/ui/ui_screen.c:100-102`) | Instant | Instant | **Shared container.** `ui_show_overlay()` / `ui_hide_overlay()` (`src/ui/ui_builders.c:192`, `:219`) build the content and flip `g_overlay_root->visible` in the same frame; the container is then drawn as a sub-page over the menu (`src/screen/menu.c:204-208`) |
| Pause (START, `src/game_input.c:81`), Run Info (SELECT, `src/game_input.c:111`; also `src/input/input_game.c:346`, `:851`), Deck Info (`src/input/input_game.c:161`, `:682`) | 0.15s to black, `EASE_IN_QUAD` | 0.18s reveal, `EASE_OUT_CUBIC` | **The #844 mask.** A same-stage `game_go_to_stage()` writes the `sub_stage` synchronously (`src/game_state.c:874`) and then plays the mask over the finished frame (`src/game_state.c:824-833`, `:814-817`; drawn at `src/draw_core.c:1137-1138`). Skipped inside an automated event coroutine and under `reduced_motion` (`src/game_state.c:894-895`) |
| Settings (`src/ui/ui_screen.c:94`), Options (`:93`), Run Info (`:106`), Pause (`:105`), Booster (`:107`), Cash Out (`:108`), High Scores, Challenges, Stats, Credits, Endgame (`src/ui/ui_screen.c:86-99`) | as the screen that opens them | as the screen that closes them | **Screens with their own root.** The router builds the tree when the game state asks for the screen (`src/ui/ui_screen.c:84-110`) and the draw path is `ui_create_subpage_draw(<root>)` — e.g. `src/screen/runinfo.c:226`, `src/ui/ui_settings.c:744`, `src/screen/pause.c:122`. The panel's own alpha is never animated |
| Run setup (`src/ui/ui_run_setup.c:1099-1113`) | Instant | Instant | **Draws itself** — full-screen tree with its own chrome and focus pass, never through the modal helper (#1434) |

**Pause is not an instantaneous overlay, and its exit has three mechanisms.** START enters the
pause overlay by calling `game_go_to_stage()` on the *same* stage (`src/game_input.c:81`), so it
takes the same-stage branch above: the `sub_stage` is written immediately and the #844 mask carries
the switch (`src/game_state.c:874`, `:894-895`). Leaving is not symmetric: Continue replays the
same-stage switch and therefore the same mask (`src/input/input_pause.c:34`), CIRCLE goes through
`game_go_back_to_previous_stage()`, which writes stage, `sub_stage` and `screen_layer` directly with
no mask and no slide (`src/input/input_pause.c:57`; `src/game_state.c:511-516`), and Main Menu is a
real stage change — the pane slide — that also hides the shared container
(`src/input/input_pause.c:44-45`). Opening Settings from the pause panel is a flag, not a screen
change (`g_pause_show_settings`, `src/screen/pause.c:114-121`), so it plays no mask either.

**The decision note below is about the shared container only** (Collection, Profile, Language).
The other three paths were never instant: they are the mask, or a screen whose *own* entrance
animation carries the motion (Cash Out's panel rise, #841 — 24 frames, 0.4s, #2461; the game-over panel, #842).

**Decision note (supersedes the earlier spring proposal):** Overlay show/hide through
`ui_show_overlay()` / `ui_hide_overlay()` is *instant by design*. The spring fade (tension=6,
damp=0.85) originally prescribed here was implemented and then deliberately removed (commit
`6def387`): at ζ≈0.17 the spring is far too underdamped — it takes ~5s to settle, leaving a blank
panel visible for seconds on both open and dismiss. The rationale now lives with the code:
`ui_builders.c:210-211` on the show side and `ui_builders.c:221-223` on the hide side
("Immediately hide and clear the overlay").

**Chrome is a second axis.** Every path above except run setup draws through
`ui_create_subpage_draw(<root>)` (`src/ui/ui_common.c:225`), which paints the shared full-screen dim
and — unless the root declares `supplies_panel` (`src/ui/ui_common.c:237`) — the procedural
white-border/charcoal panel, sized from the tree's own panel node when it has one. Settings sets
`supplies_panel` and paints that chrome from its own tree (`supplies_panel` in `ui_build_settings_screen()`).

**Options is a screen with its own root, and does not push the container either.** The modal is
`ui_build_options_modal()` (`src/ui/ui_menu.c:94`, the 280×220 panel at `:106`), the Options screen's
own root, drawn by `game_draw_menu()` at `src/screen/menu.c:219-220` through the same
`ui_create_subpage_draw()` — which is why Options is not in the container row. It used to *also* push
the shared container (`ui_show_overlay(OVERLAY_OPTIONS)`), which built nothing into it:
`ui_overlay_build_content()` has content cases for Collection, Profile and Language only
(`src/ui/ui_builders.c:175-190`). The container therefore fell through to the helper's procedural
440×250 fallback panel (`src/ui/ui_common.c:238`) and painted it behind the modal, under a second
full-screen dim. The push was removed in #1736; the container is Collection/Profile/Language only.

**The container's fade machinery was removed, not left unrealised.** `g_overlay_fading`, the fade
block in `ui_anim_update()` that read it and the `fade_alpha` it fed are gone (#1736), so
`ui_create_subpage_draw()` paints the dim and the panel at one alpha, and
`ui_show_overlay()` / `ui_hide_overlay()` are what they say. The push/pop pair the old comment above
`ui_draw()` described (`ui_push_overlay()` / `ui_pop_overlay()`) was never defined and the comment
went with it. The per-node spring went the same way: `UINode.spring` had no `src/` assignment to its
`tension`, and the only two behaviours of `ui_anim_update()` were that unexercised branch and the
fade — so the field, the function and its call sites are deleted too.

The spring engine itself (`ui_spring_update()`, `src/ui/ui.c:1303`) is retained and used for card and
booster motion — `src/screen/ingame.c:477-478`, `src/screen/shop.c:255`, `src/game.c:820` — and
**not** for overlay alpha. Focus zoom is a direct `anim_scale` write, not a spring
(`src/screen/menu.c:190`).

---

## 3. Splash sequence

| Phase | Tick range | Duration (60fps) | Easing | Description |
|-------|:----------:|:-----------------:|--------|-------------|
| Cards fly in | 10-140 | 2.17s | `ease_out_cubic` | Cards fly from center, spiral outward |
| Card count limit | 10-140 | — | — | Max 30 cards, 6-frame stagger |
| Logo fade in | 85-155 | 1.17s | `ease_out_cubic` | Balatro logo scales + fades in |
| Subtitle | 105-155 | 0.83s | `ease_out_cubic` | "A Balatro PSP Port" |
| Version + prompt | 155-195 | 0.67s | `ease_out_cubic` | version label (`v<N> - Balatro v0.11`), "Press X" |
| Publisher logos | 180-210 | 0.5s | `ease_out_cubic` | LocalThunk + Playstack |
| Fade to menu | 210-225 | 0.25s | Linear | Black overlay fades in |

Implemented in `game_draw_splash()` (`src/draw_ui.c:710`), migrated to shared easing in Issue #438.

---

## 4. In-game animations

| Animation | Duration | Easing | Details |
|-----------|:--------:|--------|---------|
| Card dealing (run start) | 15 ticks per card | `ease_out_cubic` | 8 cards, one-per-tick stagger, 360° spin |
| Card fan arc | Instant | N/A | Flat fan in the shipped build — `HAND_FAN_ANGLE = 0.0f` (`src/hand_layout.h:26`, the GU_TRANSFORM_3D stretching workaround); the 12° spread this row used to record is not drawn. The base position/angle is `hand_layout_fan_slot()` (#2473) |
| Card focused (hand) | ~3 frames (~50ms) lift; 20 frames (0.33s) white flash on focus entry | Spring (tension 800, damping 0.90) | 14px lift + `scale` 1.2, white 3px outline, white `white_factor` wash 1.0→0.0 on focus entry, popover. The springs tick in `game_update_ingame_hand()` (`src/screen/ingame.c:425-426`, #2473) |
| Card selected (hand) | ~3 frames (~50ms) | Spring (tension 800, damping 0.90) | 20px lift + `scale` 1.15, gold 3px outline |
| Focus + selection on one card | — | — | The cues compose: gold ring at a 4px inset, the white focus ring outside it at a 7px inset (2px thick) |
| Joker activation pulse | 0.5s | Sine decay | 15% bouncy scale, `pulse_timer` decrements — deliberate deviation from §3 row 2 (`0.4s`, `juice_up(0.7)` → 0.28 amp): raw `sinf` chosen over the `juice_up` mechanism on PSP (#2272) |
| Score floater sequence | 0.3s stagger | `ease_out_cubic` | 18 frames between floaters — deliberate deviation from §3 row 1 (`delay·1.25` ≈ 0.94s hold): stagger chosen for 480×272 legibility (#2273) |
| Score floater fade | 0.5s | `ease_out_cubic` | Per-floater fade duration — deliberate deviation from the reference square-decay (same row): fade chosen for 480×272 legibility (#2273) |
| Shop item fly-in | 0.4s | `ease_out_cubic` | 6-frame stagger, 60px slide-up — deliberate deviation from §3 row 8 (0.6s materialize dissolve): slide-up is a different mechanism, deliberately (#2274) |
| Money tween (cashout) | 0.3s | `EASE_OUT_CUBIC` | `anim_to()` track — deliberate deviation from §2.3/§2.4 (Lua counts instantly with a 0.7s popup hold, no tween): the tween is a port affordance (#2275) |
| Money tween (shop) | 0.3s | `EASE_OUT_CUBIC` | `anim_to()` track — deliberate deviation, same as cashout above (#2275) |
| Cash-out panel rise | 24 frames (0.4s) | linear | `EVENT_INTERPOLATE_VALUE` on `cash_out_panel_y`, 100→160, offset `160 - y` slides the sheet up from below the screen edge (#841, #2461). Linear because the shared interpolate event has no easing curve |

### Motion composition — one owner per channel (#2474)

The base transform (position, angle, scale) belongs to **layout** — the hand fan
(`hand_layout_fan_slot()`, #2473) and the arrange paths. Motion never writes it.
Each animation contributes a multiplier or addend of its own, and the draw
composes them in `src/card_motion.h`:

```
painted scale = base scale × spring × (1 + idle breath) × juice_scale
                × pop_scale × flip_scale × burn_scale × exit_scale
painted angle = base angle + idle tilt + juice_angle + flip_angle + shake_angle
```

| Channel | Written by | Unset |
|---------|-----------|:-----:|
| `pop_scale` | `EVENT_POP`; the shop row's arrange pop | `1.0` (or `<= 0` — see below) |
| `flip_scale`, `flip_angle` | `EVENT_POP_UP_CARD` (use/tarot pop), `EVENT_FLIP_CARD` (deal) | `1.0`, `0.0` |
| `burn_scale` | `EVENT_DISSOLVE` (out/in), `EVENT_SHATTER` | `1.0` (or `<= 0`) |
| `shake_angle` | `EVENT_SHAKE` | `0.0` |
| `exit_scale` | the scoring row's terminal shrink (`src/events_score.c`) | `exit_scale_active == false` |

**Unset is not universally "the identity" (#2499).** A scale channel is normally
neutral at `1.0`, and a `struct DrawObject` is routinely zeroed (a test world, a
recycled slot), so a scale channel `<= 0` also reads as neutral — including the
**base** `draw->scale`, which `card_paint_scale_angle()` guards with the same
rule. `exit_scale` is the exception the rule cannot express: its honest terminal
value *is* 0 (the scored card has shrunk to nothing), so 0-means-unset would paint
it at full size for the tail of the shrink — which is exactly what it did before
#2499. It carries an explicit `exit_scale_active` flag instead; while set, 0
paints nothing.

This is the #914 juice rule generalised: juice was already a multiplier/addend
composed at draw and documented as not clobbering `draw->scale`. Before #2474
pop/flip/dissolve wrote `draw->scale`/`draw->angle` absolutely and restored
identity, so they erased the layout's values — the scored row lost its 6°-per-card
fan as each card popped, and the deal/discard/tarot motions could not coexist
with it. Channels are per concern, not shared, so a card can pop and dissolve in
the same frame and both are painted. A scale channel `<= 0` reads as neutral (the
memset/slot-reuse guard the spring and juice channels already use) — `exit_scale`
excepted, per the flag above; `game_init_draw_object()` restores identity on
recycle. The sequence seam
(`tests/unit/test_hand_sequence.c`) records the base and the painted transform
for every card of every drawn frame, so "the motion reached the frame" and "the
motion overwrote the layout" are distinguishable.


### The sequence clock — one clock for waits and motion (#2475)

A sequence runs on one speed, derived once — but waits and motion read it as
**reciprocals**, and one of them is then ramped (#2499):

```
motion clock    card_motion_clock_scale() = GAMESPEED            (g_settings.speed)
count clock     g_current_speedup         = 1 / GAMESPEED        (seeded, then decayed)

sequence wait   AUTO_EVENT_STAGE_WAIT(id, VARIABLE_TIME(n))     n · g_current_speedup frames
                AUTO_EVENT_STAGE_WAIT_MOTION(id, location)      until the motion parks
motion          move_springs_tick(dt)                            dt · GAMESPEED
```

`card_motion_clock_scale()` (`src/entity_event.c`) is the one derivation of a
speed factor: at 4× the spring integrates four 1/60 steps per frame (sub-stepped,
so it is not one `0.05` clamp jump), at 0.5× half a step. It reads
**settings**, not `g_current_speedup` — a distinction #2499 had to make because
`inc_score_count()` (`src/automated_events.c`) multiplies `g_current_speedup` by
0.8 every six scoring increments, down to 0.25. That ramp is a *numbers*
behaviour: it shortens the scoring waits so the count does not drag. Reading it as
the motion clock made the cards accelerate up to 3.9× with it, part-way through a
hand at 1× GAMESPEED.

So: the count clock is seeded from the motion clock's reciprocal when a sequence
starts (`automated_event_push` on an empty stack, `automated_event_set`,
`SCORE_MOVE_TO_PLAYED`) and released to `1.0` when the stack empties; the motion
clock is read from settings every frame and never ramps.
`tests/unit/test_card_clock.c` pins both halves — a 300 px move parks in 63
frames either side of the ramp, while `VARIABLE_TIME(100)` still reads 25 at the
ramp's floor.

**A stage boundary waits for the motion, not for a count.** `MOVE_TIMESPAN`
(10) is a cadence, not a settle time: the movement spring parks a 50–400 px move
after 57–63 frames and a 1000 px warp after 115 (`src/move_math.h`). The scoring
setup used to wait 10–30 frames and then zero `spring_vx/vy` at the next stage
to kill the momentum it had left behind. It now uses
`AUTO_EVENT_STAGE_WAIT_MOTION(_MIN)`, which opens when
`card_motion_idle(location)` says every card there has parked *and* no pop/flip/
juice/dissolve/shake event still owns a painted card there. The velocity
zeroing is gone because there is no leftover velocity to clear. `MOTION_SETTLE_CAP`
(180 scaled frames) is a liveness guard — it cannot elapse before a spring that
is still progressing, and a 1000 px warp parks inside it.

The gates and the counts they replaced, in `events_score.c`:

| Stage | Was | Is |
|-------|-----|----|
| `SCORE_WAIT_MOVE` | 30 frames (`MOVE_TIMESPAN * 3`) | played row **and** hand parked |
| `SCORE_WAIT_SCORING` | 10 frames | played row parked |
| `SCORE_WAIT_SCORED_ROW` | 20 frames | played row parked |
| `SCORE_WAIT_CARD_KICK` | 14 scaled frames | at least 14 scaled frames **and** the kick's pop/juice done |
| `SCORE_WAIT_DISCARD` | 20 frames (of a 42-frame dissolve) | at least 20 scaled frames **and** the sweep's move/dissolve done |
| `SCORE_WAIT_HAND_BACK` | 10 frames | hand parked |

**The same conversion outside scoring (#2499).** `events_score.c` was only half
the tree: `DISCARD_WAIT` (10) and `SWAP_WAIT` (7) still waited fixed counts
against the same ~57–63-frame spring, so a discarded card was removed roughly a
sixth of the way to the screen edge and a swapped row re-targeted while it was
still moving. Both are now `AUTO_EVENT_STAGE_WAIT_MOTION_MIN(id, location,
VARIABLE_TIME(cadence))` — the cadence kept as the gate's **minimum**, so
`reduced_motion` (where no motion is queued) still gets its beat.

`DRAW_CARD_WAIT` deliberately stays a count, and that is a decision rather than an
omission: `DRAW_STAGGER_FRAMES` exists so each dealt card starts before the
previous one lands, and a per-card motion gate would serialise eight cards into
eight ~60-frame spring settles. The deal's motion is carried by the arrange it
queues, not by that boundary.

At 1× the scoring setup is ~157 frames (it was ~60); that difference is the
spring completing instead of being cut off. At 4× it is ~49 — the same motion,
on the sequence's clock.

**Measured** (`tests/unit/test_card_clock.c`, which drives the real coroutine
and the real spring):

```
  WAIT_MOVE -> MOVE_SCORING        wait  62 frames (frame   1 ->  63), played parked / hand parked
  WAIT_SCORING -> SCORED_ROW       wait  51 frames (frame  64 -> 115), played parked / hand parked
  WAIT_SCORED_ROW -> BOSS_EFFECTS  wait  41 frames (frame 116 -> 157), played parked / hand parked
  300px hand move: 63 frames at 1x, 16 frames at 4x
  setup phase: 157 frames at 1x, 49 frames at 4x
```

The same suite against the pre-fix tree:

```
FAIL: WAIT_MOVE -> MOVE_SCORING opened on frame 30 while the played row was still moving
FAIL: WAIT_SCORING -> SCORED_ROW opened on frame 40 while the played row was still moving
FAIL: WAIT_SCORED_ROW -> BOSS_EFFECTS opened on frame 60 while the played row was still moving
  setup phase: 60 frames at 1x, 60 frames at 4x
  300px hand move: 63 frames at 1x, 63 frames at 4x      (motion ignored GAMESPEED)
```


**Decision note — hand focus/selection choreography (#1522).** What the port
deliberately ships for the hand's two states, and which reference behaviours are
*not* ported. Reference evidence with its Lua cites: `docs/animation-requirements.md`
§2.6; the values and tokens themselves: `docs/design/specs/ingame.md` §3.

1. **Neighbours never separate — focus or selection.** The reference's hand
   `align_cards()` has no `card.highlighted` term in X at all
   (`cardarea.lua:456`), so the fan re-spreads only when the card count or the
   area width changes. The port matches the reference here, and at 480x272 it has
   no room to do otherwise: 8 cards at `spacing = 24.0f` (src/screen/ingame.c:441)
   already overlap by ~50% of a card. Adding a focus-dependent neighbour offset
   is therefore **rejected, not deferred** — a future card that proposes it needs
   to bring a different fan spacing, not just the offset.
2. **The lift/scale hierarchy is retained as shipped** — focus 14px / `scale` 1.2,
   selection 20px / `scale` 1.15, both above the fan's base position. This is a
   deliberate deviation from the reference, which lifts **only** the highlighted
   (selected) card — by 20% of card height — and gives focus no lift at all, only
   +5% `zoom` (`moveable.lua:424`) plus the white flash. The port keeps the flash
   *idea* on focus entry (a 20-frame `white_factor` wash, src/input/input_game.c:190,
   :207 → src/card_render_atlas.c:155-163) and adds a lift and a ring on top of it,
   because a flash that has faded says nothing about where focus *currently* is and
   +5% scale on a 41px card is ~2px, which does not read at 480x272. The
   user-supplied examples in #1522 (15–20% height, ~1.1x) are illustrative, not
   replacement constants.
3. **D-pad focus stays rigid.** No pointer-following tilt (`card.lua:4375-4381`
   is mouse-only), and the idle tilt orbit is suppressed for focused *and*
   selected cards (src/idle_motion.c:53) so a focused card is stable rather than
   wobbling under the ring. `reduced_motion` snaps the fan to its target
   (src/screen/ingame.c:432-437) and zeroes the orbit (src/idle_motion.c:44).
4. **The focus and selection cues compose.** The reference draws the focus cue on
   the focused card whatever its highlight state is (`card.lua:4566-4570`), so
   the port draws the white focus ring *outside* the gold selection ring instead
   of letting the gold ring replace it (src/screen/ingame.c:538-559). Cost: one
   extra `graphics_draw_rect_outline` (4 quads) on the single card that is both
   focused and selected — the focused-only rect is unchanged.

---

## 5. Menu animations

| Animation | Duration | Easing | Details |
|-----------|:--------:|--------|---------|
| Title card fade-in | 150 ticks (2.5s) | `ease_out_cubic` | Ace card behind the wordmark (no text overlay), centred on the logo |
| Logo fade-in | 138 ticks (2.3s) | `ease_out_cubic` | `TEX_BALATRO` texture |
| Menu button hover | Per frame | `Ease-out` | 1.03x scale when focused — the menu's own value, declared (#2276) |
| Blind card hover | Per frame | `Ease-out` | 1.05x scale when focused — the reference §2.1 +0.05 zoom (`card.lua:4308-4310`); behaviour (popup/tilt/sound) unclaimed (#2276) |

---

## 6. Easing reference

| Function | Use case | Visual |
|----------|----------|--------|
| `ease_out_cubic` | Primary — most animations, called directly (splash `src/draw_ui.c:734`, menu title/logo `src/screen/menu.c:164`, run-start deal `:287`, blind reveal `src/screen/blinds.c:31`, shop fly-in `src/screen/shop.c:476`) | Fast start, slow end (natural) |
| `EASE_IN_QUAD` | The **outgoing** half of a transition — the pane slide-out kick (`src/game_state.c:940`) and the #844 fade to black (`:836`); not a fade-only curve | Slow start, fast end |
| `EASE_OUT_CUBIC` | The **incoming** half — the pane slide-in (`src/game_state.c:812`) and the mask's reveal (`:826`) — plus the money count-up (`src/ui/sidebar.c:394`) | Fast start, slow end |
| Sine decay | Joker activation pulse — a raw `sinf()` over the decrementing `pulse_timer` (`src/draw_gameplay.c:97`), not a shared easing | Oscillating decay to 0 |
| `ease_out_bounce` | **Unused** — no `anim_to()` / `anim_create_track()` call site passes `EASE_OUT_BOUNCE`. The run-start card deal that reads like a "landing" is `ease_out_cubic` (`src/screen/menu.c:287`) | Small bounce on final position |
| `ease_out_back` | **Unused** — no call site passes `EASE_OUT_BACK`. The shop fly-in (§4) ends on `ease_out_cubic` (`src/screen/shop.c:476`) with no overshoot pass behind it | Slight overshoot past target |

Two rows here are one curve: `ease_out_cubic` is the inline function the draw code calls directly and
`EASE_OUT_CUBIC` the enum member handed to `anim_to()` (`src/anim_track.c:88`).

**Most of the vocabulary is unreachable.** Of the ten `AnimEaseType` members
(`src/anim_track.h:9-12`) only three are ever passed: `EASE_LINEAR` (`src/game_state.c:902`),
`EASE_IN_QUAD` (`:836`, `:940`) and `EASE_OUT_CUBIC` (`:812`, `:826`, `src/ui/sidebar.c:394`).
`EASE_OUT_QUAD`, `EASE_IN_OUT_QUAD`, `EASE_IN_CUBIC`, `EASE_IN_OUT_CUBIC`, `EASE_OUT_EXP`,
`EASE_OUT_BACK` and `EASE_OUT_BOUNCE` are each handled by the easing switch
(`src/anim_track.c:83-92`) and never reached, so the inline functions behind them
(`src/ease.h:15`, `:16`, `:21`, `:26`, `:34`, `:39`, `:47`) never run. The curves this port actually
plays are `ease_linear`, `ease_in_quad` and `ease_out_cubic` — pick one of those three. The two
"Unused" entries stay in the table because `src/anim_track.h` and `src/ease.h` still carry them; the
cell that named a use case the tree never runs was the defect (#1740), not the entry.

---

## 7. Agent notes

- Use `anim_to()` for any one-shot animation (score, money, card move)
- Overlay show/hide is instant by design — do not drive `ui_show_overlay()` / `ui_hide_overlay()`
  with a spring (§2)
- Use spring (`ui_spring_update`) for card and booster motion (§2), never for UI overlay alpha
- Use tick-based timing for splash sequence (legacy, preserved for stability)
- Always check `anim_is_active()` before starting a new track on the same target

## 8. Calibration table — animation constant provenance (R-6 / #2318)

Each numeric constant in the animation/juice/screen-render paths maps to its declared source. Constants are annotated inline with `// REF:` in their owning file; this table is the calibration-table home. No values were retuned by this change (#2283).

| Constant | Value | File | REF |
|----------|------:|------|-----|
| `AMBIENT_TILT` | 0.2 | `src/idle_motion.c` | #2281 idle tilt ambient scalar (card.lua:4385) |
| `TILT_FACTOR` | 0.3 | `src/idle_motion.c` | #2281 idle tilt factor (card.lua:4385) |
| `FREQ_BASE` | 1.56 | `src/idle_motion.c` | #2281 per-card freq base (card.lua:4384) |
| `FREQ_DIV` | 1.14212 | `src/idle_motion.c` | #2281 per-card freq divisor (card.lua:4384) |
| `PHASE_DIV` | 1.35122 | `src/idle_motion.c` | #2281 per-card phase divisor (card.lua:4384) |
| `TWO_PI` | 6.2831853 | `src/soul_float.c` | #2281 math constant (2π) (card.lua:4505-4525) |
| `SHEEN_TAU` | 2π | `src/edition_sheen.c` | #2281 math constant (2π) sheen |
| `DRIFT_AMP` | 0.15 | `src/edition_sheen.c` | #2281 subtle band drift amplitude (card.lua:4454-4474) |
| `DRIFT_PERIOD` | 28.0 | `src/edition_sheen.c` | #2281 REAL/28 band drift period (card.lua:4454-4474) |
| `BLIND_REVEAL_STAGGER` | 8 | `src/screen/blinds.c` | #2281 blind reveal stagger |
| `BLIND_REVEAL_FRAMES` | 24 | `src/screen/blinds.c` | #2281 blind reveal frames |
| `AMBIENT_METEOR_TIMER` | 2.0 | `src/screen/booster.c` | #2281 booster ambient meteor timer |
| `AMBIENT_METEOR_SIZE` | 0.05 | `src/screen/booster.c` | #2281 booster ambient meteor size |
| `AMBIENT_METEOR_LIFE` | 1.5 | `src/screen/booster.c` | #2281 booster ambient meteor life |
| `AMBIENT_METEOR_SPEED` | 4.0 | `src/screen/booster.c` | #2281 booster ambient meteor speed |
| `TAGS_TEX_COUNT` | 30 | `src/screen/ingame.c` | #2281 ingame tag texture count |
| `VISIBLE_HAND_ROWS` | 10 | `src/screen/runinfo.c` | #2281 run info visible hand rows |
| `VOUCHER_REDEEM_NAME_POP_IN_SECS` | 0.6 | `src/screen/shop.c` | #2281 voucher redeem pop-in (shop) |
| `VOUCHER_REDEEM_TAG_POP_IN_SECS` | 1.4 | `src/screen/shop.c` | #2281 voucher redeem pop-in (shop) |
| `VOUCHER_REDEEM_POP_IN_RATE` | 1.5 | `src/screen/shop.c` | #2281 voucher redeem pop-in (shop) |
| `SHOP_BG_COUNT` | sizeof/sizeof | `src/screen/shop.c` | #2281 shop background count |

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
