---
type: change
status: active
area: project
tags: [chg, anim, transition, docs]
created: 2026-09-21
---

# CHG-1724-run-start-cover

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1676 (CHG-1676) made every phase change that goes through the transition state machine slide its
stage UI off-screen and back on, and left the run start as an explicit boundary:
`GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS` plays the shuffle/deal splash
(`src/screen/menu.c:257-311`), so the leg reaches `game_start_run()` (`src/input/input_menu.c:873`)
rather than `game_go_to_stage()`, and `start_run()` writes `GAME_STAGE_BLINDS` **directly**
(`src/game_state.c:462`, `:466`; PSP-297 — it bypasses both `game_go_to_stage()` and
`game_switch_stage()` and therefore carries the stage-entry side-effects by hand).

The question this record answers: **should that leg slide like the rest?** Two things had to be read
before answering, and both say no.

1. **The reference masks this leg, it does not move a pane.** `G.FUNCS.start_run`
   (`Balatro V0.11/game_unpacked/functions/button_callbacks.lua:2901`) is `G.FUNCS.wipe_on()` →
   `G:delete_run()` → `G:start_run()` (which sets `G.STAGE = G.STAGES.RUN` / `STATE = BLIND_SELECT`,
   `game.lua:2006-2014`) → `G.FUNCS.wipe_off()`. The wipe is an opaque full-screen cover built at
   `:3004` — a particle disc plus a card that flips at +0.7s — and `wipe_off` (`:3072`) holds it
   ~0.3s and then eases its colour alpha to 0 over 0.3s, i.e. **the cover outlives the screen change
   and fades out over the arriving screen**. `engine/moveable.lua:405 Moveable:move_xy` — the
   mechanism #1676 cited for the slide — is what carries *in-room* panes (the shop's exit,
   `functions/button_callbacks.lua:2434`); it is not on this path.
2. **The port has no pane here to move.** The #1676 offset (`game_transition_slide_px()`) is applied
   with `sceGuOffset` over the whole stage-UI draw (`src/draw_core.c:1007`, bracket closed at
   `:1061`), and the splash's own full-screen black quad is painted *inside* that bracket
   (`src/screen/menu.c:305`). Routing the leg through the transition would therefore translate a
   **black slab** off the screen — revealing the background field underneath — and then slide the
   blind-select pane in over it: neither the reference's motion (a cover) nor a pane transition.
   There is a second reason not to route it: `game_switch_stage()`'s BLINDS case
   (`src/game_state.c:738-742`) calls `game_go_to_next_blind()` when `previous_stage != BLINDS`, on
   top of `start_run()`'s own blind init (`src/game_state.c:462`) — a second, inconsistent init.

So the leg's *kind* is right (a mask over the screen change) and #1676's boundary note was correct:
the run start stays a cover. What this record lands is that decision plus the documentation
correction — because #1676's docs sweep rewrote **every** page it touched to "Pane slide", and this
leg does not slide.

## Approach

Decision: **no slide — the leg keeps its cover.** No `src/` change follows from it, so this is a
documentation change plus this record, which is what the follow-on card prescribes for this answer
("no change — record why in `docs/design/animation-timing.md`").

Corrected, each against the code that actually implements the leg:

- `docs/design/animation-timing.md` §1 — the mechanism owner. The table's `Notes`/mechanism column is
  now per-leg instead of a blanket "Pane slide", and a new paragraph records the run-start decision
  and the reference evidence. Four of the seven rows were wrong, not one:
  **Menu → Blind Select** (this leg — a cover), **Menu → Run Config** (the `sub_stage` write *is* the
  switch: `ui_menu_enter_run_setup()`, `src/ui/ui_menu.c:22`, second copy `src/input/input_menu.c:592`
  — no mask at all), **In-Game → Cash Out** (a same-stage `sub_stage` switch,
  `src/events_actions.c:411`, where the #844 mask is skipped from inside an event coroutine and the
  cash-out panel's own rise carries the motion, #841) and **In-Game → Game Over** (the loss is
  INGAME + `GAME_SUBSTAGE_INGAME_LOST_END`, `src/events_actions.c:702`, with the panel sliding in over
  0.33s, #842; `GAME_STAGE_GAME_OVER` is reachable only by debug warp, `src/input.c:157`). The prose
  also said "All stage transitions use the same pattern" and that the reference "has no
  fade-to-black between phases" — both now scoped to the legs that go through the machine, with the
  reference's wipe named as the mechanism for the ones that do not.
- `docs/design/specs/run-config.md` §5 — the run-start row claimed "stage transition (0.3s slide-out
  + 0.2s slide-in, #1676)"; it now reads as the cover it is, and the Continue row records that it is
  a bare cut (`src/input/input_menu.c:205-207`; the main-menu copies at `:575-577`, `:737-740`). Two
  more rows in that table cited
  "animation-timing.md section 2 — overlay spring", a mechanism §2 records as deliberately removed
  (`6def387`) — both are cuts and now say so.
- `docs/design/specs/blind-select.md` §5 — the blanket "all use the same pane-slide pattern, #1676"
  is scoped to stage changes, `Run Config → Blind Select` is no longer "Fade-to-black → fade-in" (a
  slide claim's cousin: the fade-in half does not exist — see Follow-ups), and
  `Blind Select → In-Game` now names the slide it is.
- `docs/design/specs/options-popup.md` §5 — "Options → Settings/Stats/Credits: Stage transition —
  0.3s slide-out + 0.2s slide-in" is the same sweep error: the switch is a same-stage `sub_stage`
  write (`src/input/input_menu.c:748`), so nothing translates.

## Tasks

- [x] Read the reference's start-of-run path (`G.FUNCS.start_run` → `wipe_on`/`wipe_off`) and
      `Moveable:move_xy`'s screen offsets before deciding
- [x] Decide: no slide — the cover stays (`docs/design/animation-timing.md` §1)
- [x] Correct every document that claimed a pane slide for this leg
- [x] Change record + INDEX row
- [x] File the follow-ups this decision exposes (cover out-fade; the satellite transition tables)

## Verification

- **Documentation gates** (no `src/` file is touched by this record; the code claims are line-cited
  and each was read at the line given):
  `python3 scripts/check-doc-index.py`, `bash scripts/check-chg-record.sh`, `make check-docs`,
  `python3 scripts/check-conflict-markers.sh --head`.
- **`make test` — green on the merged tree** (`exit 0`, "All suites passed"; 83 suites per
  `check-test-targets`). It was *not* green when this branch was cut: its base (`289eba6a`) was red at
  `check-golden-fixtures` on the `ingame` pair (issue #1719) — a prerequisite of `tests/unit`'s `run:`
  target, so the target aborts **before any suite runs**. This branch measured that (the only red in
  `make test`'s log; every other prerequisite check green) and ran the 83 host suites directly instead
  (`make -j8 all`, then each binary: 83 pass / 0 fail, no unwaived sanitizer findings), plus the check
  targets that sit behind the red one in that Makefile (`check-golden-json-style`,
  `check-golden-fixtures-selftest`, `check-issue-lease`, `check-import-park`, `check-pre-push-hook`,
  `check-ci-parity`) — all green. #1719 was then fixed by another lane (#1725, `d38c36db`, merge
  `6f68e017`) and merged into this branch, and the same target is green here. Nothing is waived.
- **PSP build**: this record touches no `src/` file, so the build is unaffected by it — and it was
  run anyway on the merged tree: `make -j8` compiles the unity TU and **links `pspalatro.elf`**
  (`psp-fixup-imports` + `psp-strip` succeed, `GIT_VERSION v2986_be2f9a56`), then stops at
  `pack-pbp … ERROR: Could not open the file. (ICON0.PNG)` — the fresh-worktree stop the card names
  (the deployed assets are not there). Read as "the tree links", not as a verdict on a docs change.
  The per-file `make profile` build was not run: with no `src/` change there is nothing for it to
  judge, and this record does not claim it.
- **Goldens**: untouched. The change moves no pixels; no re-record was made and none is needed.
- **NOT verified here**: any runtime claim. There is no deployed runtime with the licensed archive in
  this worktree, so nothing in this record asserts what the run start looks like frame by frame on
  the emulator — the mid-transition witness in CHG-1676's Notes still stands unclaimed.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §1 is the canonical owner of the transition mechanism
      and is corrected in place; `docs/design/specs/run-config.md`, `docs/design/specs/blind-select.md`
      and `docs/design/specs/options-popup.md` are the satellite specs that quoted it.

## Notes

- **What this record does NOT change, deliberately.** The splash, the dealing cards and the menu's own
  fade-to-black are untouched: the leg keeps the mask it has, and #1677's ordering fix
  (`e2e28c54` — overlay drawn after the cards) is not revisited. `start_run()` is untouched: no
  routing through `game_go_to_stage()`, so its PSP-297 side-effect list stays exactly as it is.
- **The remaining divergence from the reference on this leg** (filed as a follow-up card, not done
  here, because it is a behaviour change of its own): the port's cover is destroyed with the menu tree
  at the switch (`ui_screen_invalidate(UI_SCREEN_MENU)`, `src/game_state.c:484`), so the reveal is a
  cut out of full black — 0.43s of opaque black (the ramp reaches 1.0 at tick 30, the switch is at
  tick 56) and then the blind-select screen in one frame. The reference holds its cover over the
  switch and fades it out (`wipe_off`). `docs/design/specs/blind-select.md`'s own row already claimed
  the missing half ("Fade-to-black → **fade-in**"). The port already owns a cover that is drawn over
  the stage UI — the #844 mask (`sub_transition_alpha`, drawn at `src/draw_core.c:1137`,
  `game_start_sub_transition()` / `sub_transition_reveal()` at `src/game_state.c:814-833`) — so the
  likeliest implementation is to arm it opaque at the switch and ease it off, once, for every entry
  into BLINDS (New Run, Challenge, and the three Continue writes).
- **A note on the three Continue entries**: they never had a mask (bare stage writes —
  `src/input/input_menu.c:205-207`, `:575-577`, `:737-740`), so they are cuts today and stay cuts
  here. If the follow-up gives the run start a cover out-fade, it belongs on those writes too: the
  reference's `start_run` is one function for New Run, Challenge and Continue alike.
- **Documentation drift this decision exposes but does not fix** (second follow-up card): the
  satellite transition tables still describe the pre-#1676 fade-to-black for legs that now slide —
  `docs/design/specs/shop.md:240-241`, `docs/design/specs/ingame.md:252`,
  `docs/design/specs/game-over.md:216-218`, `docs/design/specs/collection-menu.md:232`. The corpus
  gates check reachability, markers and links, not agreement between a spec's table and §1, so
  nothing goes red on them.
- CHG-1676's "the reference ... has no fade-to-black between the reference's phases at all" is true of
  the in-run phase steps (a pane move) and false as an absolute: the menu-ward and run-start legs are
  covered by `wipe_on`/`wipe_off`. That record is a point-in-time document and is not edited here;
  the corrected statement lives in `animation-timing.md` §1.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1676-phase-transition-slide|CHG-1676 — the phase transition slide]]
- [[docs/design/specs/run-config|Run Config Spec]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
