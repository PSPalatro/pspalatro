---
type: change
status: active
area: project
tags: [chg, anim, transition, uianim]
created: 2026-09-21
---

# CHG-1676-phase-transition-slide

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Every phase change (menu → blinds → ingame → shop → next blind) was a **fade to black** over a hard
cut: `game_go_to_stage()` deferred the switch, set `transition_alpha` 0→1 over 0.3s
(`EASE_IN_QUAD`), `draw_core.c` painted a full-screen black quad scaled by that alpha, and the stage
swap ran when the alpha reached 0.99. Nothing on screen ever moved — `#1676`'s symptom ("transitions
are abrupt or missing") is that: the pane you are leaving and the pane you are arriving at are both
still, and the only motion in the whole transition is the darkening.

The reference moves panes instead. A screen in Balatro is a `UIBox`, and a box's drawn transform
eases toward its aligned offset — `engine/moveable.lua:405 Moveable:move_xy` integrates
`velocity += (T.x - VT.x)·35·dt` with `VT` easing to `T` — which is the mechanism behind every
screen-level move, e.g. the shop leaving on the way out
(`functions/button_callbacks.lua:2434` sets `G.shop.alignment.offset.y = G.ROOM.T.y + 29`, i.e.
below the room, and the box slides there). There is no fade-to-black between the reference's phases
at all: `docs/design/animation-timing.md` §1's "Fade-to-black" notes were the port's own invention,
recorded from this implementation rather than from the reference.

## Approach

Keep the timing contract and change the visual: the outgoing pane translates off-screen and the
incoming one translates on from the opposite side. Durations and easings are untouched
(0.3s `EASE_IN_QUAD` out, 0.2s `EASE_OUT_CUBIC` in), so nothing about *when* the switch happens
changes — only what is on screen while it does.

- **The translate is `sceGuOffset`.** The port has no per-screen root transform: screens draw at
  absolute coordinates and the sidebars/cards are not all in one tree, so there is nothing to move
  the way the reference moves a `UIBox`. What the port does have is a whole-draw pixel translate —
  the one the screen shake already uses for the background (`draw_core.c` §5.6, PSP-86). The stage-UI
  block in `game_draw()` is bracketed by an offset apply/restore, so the panes move as a group and
  the background field, the vignette, the CRT pass and the overlays (all drawn outside the bracket)
  stay put.
- **Offset = ±SCREEN_WIDTH × progress.** `game_transition_slide_px()` is a pure read of the state:
  `−W·alpha` while sliding out, `+W·alpha` while sliding in, 0 when settled. At alpha 1.0 the pane is
  exactly one screen width away — fully cleared, and the unit test asserts that exact value.
- **Direction.** `+1` (incoming pane from the right) for the forward path — menu → blinds → ingame →
  shop, plus shop → next blind, the loop's forward step — and `−1` for a return towards the menu.
  So playing forward reads as panes travelling leftwards, and backing out reads as the reverse.
- **The switch stays where it was: after the frame is drawn.** `game_transition_advance()` runs
  after the stage-UI draw, in the place the black overlay's `>= 0.99` trigger used to occupy. Moving
  it *before* the draw would run the new stage's draw function against a tree the router has not
  rebuilt yet (`ui_screen_route()` builds in the update phase) — that ordering is load-bearing.
- **reduced_motion** keeps the same promise the same-stage sub-transition makes: no motion at all.
  The switch still happens on the first advance, so the change of screen is a cut with no extra
  delay — the progress track is not what triggers the switch under reduced motion.
- **Two pool-exhaustion guards added on the lines this change already touches.** Both failure modes
  predate #1676 and both are now cheap to close because the progress drives something visible: a
  failed slide-out `anim_to()` would leave `alpha` at 0 and the requested stage change would never
  happen (silently dropped), and a failed slide-in `anim_to()` would park the new pane off-screen
  forever. Each alloc site now falls back to the terminal value.
- A restart mid-transition stops the in-flight track before creating the new one, so two tracks can
  no longer drive one alpha (the old code created a second track over the first).

## Tasks

- [x] Claim the lease (`scripts/issue-lease.sh claim 1676 <session>`)
- [x] Slide state machine + offset in `src/game_state.c`, fields in `src/game_types.h`
- [x] Apply the offset to the stage-UI draw and step the machine in `src/draw_core.c`
- [x] Weak stubs for the two new symbols in `tests/unit/test_stubs.c` (suites that link `draw_core.c`
      without `game_state.c`)
- [x] Unit tests: slide out/in, direction table, reduced_motion (three mutants killed)
- [x] `animation-timing.md` §1 and the satellite docs that named the fade-to-black mechanism
- [x] Change record + INDEX row

## Verification

- **Unit (three new cases in `test_game_state`; see the gate note below for how the suites were run)**:
  the suite drives the real anim pool in the
  order `draw_core.c` runs it — `anim_update(1/60)` → read the offset → advance — and prints
  `PASS: slid out to -480px (switch@f18) → in from 370px → landed@f30`. That is 0.3s out (frame 18),
  the pane clearing the screen exactly (`out_min == -480.0f`), then 0.2s in (12 frames) landing with
  `transition_active == false` and the offset back to 0.
- **Gate note — `make test` was RED on `main` before this branch, so it is not the verdict here.**
  `check-golden-fixtures` fails on the `ingame` pair (`golden.json` names `56a4b03…`, the committed
  raw hashes to `aa290330…`; `d069af97` reverted the record — GitHub issue #1719), and because
  `make run` lists that check as a prerequisite the failure aborts the target **before any suite
  runs**. The 83 suites were therefore run directly from `tests/unit` (`make -j8 all`, then each
  binary): all green, no unwaived sanitizer findings, and every other check target in that Makefile
  green in the same pass (`check-color-constants`, `check-conflict-markers`, `check-doc-index-selftest`,
  `check-test-targets(-selftest)`, `check-hook-fast-lane`, `check-pre-push-hook`, `check-ci-parity`,
  `check-chg-record-merge`, `check-mainline-ref`, `check-mainline-checkout`, `check-main-c-protection`,
  `check-golden-json-style`, `check-golden-fixtures-selftest`, `check-issue-lease`, `check-import-park`).
  `make pre-merge-check` additionally fails step 0d on `main` (`2ee3f2ac` moved doc screenshots into
  `assets/` and dropped `docs/texture_pipeline.md`) and stops at `pack-pbp` in a fresh worktree for
  want of deployed assets — but both the unity build and the per-file `dev`/`profile` build compile
  this change and link their ELFs.
- **Teeth — three mutants, each killed by the assertion that should own it** (`make -C tests/unit
  clean` before every mutant build, per the stale-binary trap):
  1. drop the sign on the slide-out offset → `test_stage_transition_slide` fails on `px <= 0.0f`;
  2. remove the `reduced_motion` gate from `game_transition_slide_px()` → `test_stage_transition_reduced_motion`
     fails. This one **survived the first version of the test** — the offset is 0 at alpha 0, so the
     assertion held for the wrong reason; the test now advances the track five frames first and
     asserts `transition_alpha > 0` before reading the offset, which is what gives the zero-offset
     assertion its teeth;
  3. force `game_transition_dir()` to return 1 → `test_stage_transition_direction` fails on the three
     backward cases.
- **Settled frames are unchanged by construction**: the offset is applied only when non-zero and is
  exactly 0 outside a transition, so a steady-state frame renders the identity transform it always
  did. The goldens are recorded on steady-state frames (dump at frame 120, transitions settle by
  frame 30), so no golden re-record is needed.
- NOT verified here: a PPSSPP capture of a mid-slide frame. The unit tests pin the offset values and
  the exact `sceGuOffset` call shape is the one the screen shake already ships, but "the panes are
  visibly translated on the emulator" is a runtime claim this record does not make — see Notes.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §1 (the canonical owner of the transition's mechanism)
      and the satellite docs that quoted its "fade-to-black" notes.

## Notes

- **The background field stays steady, deliberately.** `draw_stage_bg.c` records that the whole-field
  slide (A2) was deleted because it read as the plasma accelerating on every screen change. This
  change slides the *stage UI*, not the field: the field is drawn before the offset bracket, and its
  own 0.8s tune morph across the switch (`bg_tune_set_target`) is what covers the background change —
  there is no pop to mask now that the black overlay is gone.
- **What a mid-transition frame would have to show** (the witness this record does not carry): with
  the shop entered at frame 0, frame 4 of the slide-out is the pre-switch screen translated left by
  `round(−480 · (4/18)²)` = 23px, and frame 19 is the incoming pane 370px to the right. A capture at
  those frames from a branch build vs a pristine `github/main` build, best-shift matched by
  cross-correlation, is the measurement to make; it needs a deployed runtime and a temporary
  frame-index change in `main.c` (the dump is at frame 120, well past the transition).
- The sub-stage fade (`sub_transition_alpha`, #844) is untouched: it is a same-stage cosmetic mask
  over an already-switched screen, not a phase transition, and #1677's overlay-ordering fix lives in
  the menu's own run-start fade — neither is on this path.
- **One leg of the issue's sequence is deliberately NOT on this path: menu → blind select.** That
  transition never reaches `game_go_to_stage()`: `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS`
  (`src/screen/menu.c:257`, `src/input/input_menu.c:863`) plays the 0.9s shuffle/deal splash and then
  calls `game_start_run()`, which sets `GAME_STAGE_BLINDS` directly (PSP-297 — it bypasses both
  `game_go_to_stage()` and `game_switch_stage()`). Its black overlay is the menu's own, and #1677
  reordered it one merge ago (`e2e28c54`). So the phase changes that go through the transition state
  machine — blind select → ingame, ingame → cash out/shop, shop → blind select, ingame → game over,
  and the back-outs towards the menu — now slide, while the run-start leg still fades. Converting it
  means moving `start_run()` onto the transition (or sliding the menu tree before the splash) and
  re-deciding what that fade is for: a follow-on, not this fix.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
