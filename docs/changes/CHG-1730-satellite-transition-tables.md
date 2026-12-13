---
type: change
status: active
area: project
tags: [chg, docs, transition, anim]
created: 2026-09-21
---

# CHG-1730-satellite-transition-tables

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1676 (CHG-1676) replaced the port's fade-to-black phase transitions with a pane slide and updated
`docs/design/animation-timing.md` §1 — the owner of the mechanism — plus the docs its sweep touched.
#1724 then found that §1's *mechanism* column had been a blanket "Pane slide" and rewrote it per leg,
and corrected the run-start path (`run-config.md` §5, `blind-select.md` §5, `options-popup.md` §5).

That left the satellite transition tables describing the pre-#1676 port. Two distinct errors live in
them, and they are not the same fix:

1. **A leg that now slides is still called a fade-to-black** — `shop.md:240-241`, `ingame.md:252`,
   `game-over.md:216-218`, `collection-menu.md:232` (the rows the follow-up card names, found by
   grepping `fade-to-black`).
2. **A leg that is not a stage change is called a transition it never had** — the pre-#1676 tables
   also describe same-stage switches as "Fade-in/Fade-out overlay" or "Slide-up overlay", which
   `animation-timing.md` §2 says do not exist (overlay show/hide is instant by design; the spring was
   removed in `6def387`) and which `game_go_to_stage()`'s same-stage branch contradicts — it writes
   `sub_stage`, maps the layer and plays the #844 mask, and never enters the slide machine.

No gate can catch either: `scripts/check-doc-index.py` checks reachability, status markers, links and
backticked repo paths, not agreement between a spec's table and §1. Nothing goes red on drift like
this, which is why it takes a card.

## Approach

Rule applied, one row at a time: **reconcile the row against `animation-timing.md` §1 (and §2 for
overlays) *and* the call site that implements the leg, cite the `file:line`, and leave the row alone
when it already matches.** Every code claim below was read at the line given. No `src/` change
follows: the port is the authority and the docs were the ones out of date.

What was wrong, and what the rows say now:

- **`docs/design/specs/shop.md` §5** — `Cash Out → Shop` is a stage change (INGAME → SHOP,
  `automated_event_cash_out()` → `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)`,
  `src/events_actions.c:675`) and slides, 0.3s out / 0.2s in. `Shop → Next Blind` is the same
  (`game_input_update_shop_next_round()`, `src/input/input_shop.c:16`; TRIANGLE shortcut at `:10` —
  SHOP → BLINDS is also the one leg `game_transition_dir()` special-cases as forward,
  `src/game_state.c:590`). `Shop → Booster Open` claimed a "Slide-up overlay": the open is a
  same-stage `sub_stage` switch made **from inside an event coroutine**
  (`automated_event_open_booster()` → `GAME_SUBSTAGE_SHOP_BOOSTER_HAND`,
  `src/events_actions_blind_booster.c:414`), so it is a cut *and* the #844 mask is skipped
  (`src/game_state.c:894`) — the visible motion is §4's shop item fly-in.
- **`docs/design/specs/ingame.md` §5** — `Blind Select → In-Game (PICK_HAND)` slides
  (`automated_event_select_blind()`, `src/events_actions_blind_booster.c:230`, at the tail of the
  blind-start coroutine). `In-Game → Lost (LOST_END)` was "Fade to red → game over panel": the loss
  is INGAME + `GAME_SUBSTAGE_INGAME_LOST_END` (`automated_event_goto_lost_end()`,
  `src/events_actions.c:702`), the red backdrop is a **solid quad** drawn with the layer
  (`game_draw_end_game_info()`, `src/screen/endgame.c:252`) and the panel slides in over it
  (0.33s `EASE_OUT_CUBIC`, `src/events_actions.c:709`) — no fade, no slide. `Pause overlay →
  In-Game` claimed a fade-out overlay; the switch is a same-stage write
  (`src/input/input_pause.c:34`) carried by the #844 mask (0.15s black-out, `src/game_state.c:827`,
  then a 0.18s reveal, `src/game_state.c:817`).
- **`docs/design/specs/game-over.md` §5** — `In-Game (LOST) → Game Over` is not a stage change
  (`src/events_actions.c:702`), and the row now says so. The two menu-ward rows needed splitting:
  **New Run is not a stage change and does not reach run config** — the button calls
  `game_restart_game()` (`src/input/input_game.c:627`; TRIANGLE at `:645`), and `game_init_logic()`
  writes `GAME_STAGE_MENU` + `GAME_SUBSTAGE_MENU_DEFAULT` **directly** (`src/game_state.c:244`,
  `:251`) while clearing the transition state, so the player lands on the main menu and reaches run
  config from there via PLAY. **Main Menu is the stage change** (INGAME → MENU,
  `src/input/input_game.c:666`; CIRCLE at `:671`) and slides backward. Both `To` cells now name the
  main menu they actually land on.
- **`docs/design/specs/collection-menu.md` §5** — its `See` line still promised "spring fade-in/out
  timing" (removed in `6def387`) and all three rows claimed fades. `menu_on_collection()` writes the
  `sub_stage` and calls `ui_show_overlay(OVERLAY_COLLECTION)` (`src/ui/ui_menu.c:155`, `:157`) —
  instant; leaving is `game_return_to_main_menu()` (`src/game_state.c:522`) + `ui_hide_overlay()`
  (`:528`) — instant; and `Collection → Grid view` is a **direct same-stage `sub_stage` write** that
  never calls `game_go_to_stage()` at all (`src/input/input_menu.c:371` from the category view,
  `:336` back from the detail view), so neither the slide nor the #844 mask is involved.
- **`docs/design/specs/blind-select.md` §5** (the pair #1724 flagged but did not fix) — **Tag
  selection (SKIP)** opens no overlay: SKIP queues the tag (`tag_add_tag()`,
  `src/events_actions_blind_booster.c:252`), pops the reward as a *floating text particle*
  (`:286`) and advances with a same-stage write (`game_go_to_next_blind()`, `src/game.c:763`).
  **Run Config (CIRCLE)** is a cut: `game_input_update_blind()` writes `GAME_STAGE_MENU` +
  `GAME_SUBSTAGE_MENU_RUN_SETUP` directly (`src/input/input_game.c:359`).

**The same class in four more tables the card's `fade-to-black` grep could not reach.** These tables
phrase the pre-#1676 claim as "Fade-in overlay" / "Fade-out overlay" / "Slide-up overlay" /
"Instant" and none of them had been touched since #1676, so they read as two-way with the rows above
if left alone. Corrected in the same pass, on the same rule:

- **`docs/design/specs/joker-grid.md` §5** — the grid/detail switch is the collection overlay's own
  `sub_stage` writes (`src/input/input_menu.c:371`, `:318`, `:321`); `ui_coll_build_detail()` builds a
  centred modal in place (`src/ui/ui_builders.c:1062`), so there is no slide-up panel either. The
  stale spring `See` line is gone.
- **`docs/design/specs/pause-overlay.md` §5** — "Instant" for all four rows understated the port in
  two directions: START and resume are same-stage writes *masked by #844*
  (`src/game_input.c:81`; CROSS `src/input/input_pause.c:34`, CIRCLE by the direct restore
  `game_go_back_to_previous_stage()`, `src/game_state.c:511`), while **Main Menu is a stage change
  and slides** (`src/input/input_pause.c:44`). Restart Run also lands on the main menu, not on run
  setup (`game_restart_game()`, `src/input/input_pause.c:40` → `src/game_state.c:244`).
- **`docs/design/specs/main-menu.md` §5** — `Splash (auto) → Main menu` was "Fade-to-black →
  fade-in". The black is the splash's own overlay, drawn only while the splash is current
  (`src/draw_ui.c:785`, §3's 0.25s linear), and the switch is a direct `sub_stage` write
  (`src/input/input_menu.c:844`): a cut out of black, not a fade-in of the menu.
- **`docs/design/specs/options-popup.md` §5** — a stray `-e ` line (the `docs/changes/TEMPLATE.md`
  artifact `chg-new.sh` copies) sat between the last bullet and `## See Also`; removed.

Left alone deliberately, and why: rows that already match the owner (`blind-select.md`'s
`Blind Select → In-Game` pane-slide row, #1724; `joker-grid.md`'s "Instant swap" page row;
`pause-overlay.md`'s settings toggle and app-exit rows), and in-screen effects that §4 owns rather
than §1 (`ingame.md`'s scoring and cash-out rows) — those claims do not contradict their call site.

One exception, found by the follow-up card after this landed: the two `shop.md` `Shimmer + …` rows
were left on the same grounds and that was wrong — neither the reroll (`game_shop_reroll()`,
`src/game_shop.c:855`) nor the voucher redeem (`src/events_actions_shop_buy.c:613-650`) plays a
shimmer, and neither rebuilds the shelf, so both claims did contradict their call site. Corrected in
CHG-1733, together with this note.

## Tasks

- [x] Read `animation-timing.md` §1/§2 and every satellite transition table that described a
      mechanism #1676 replaced
- [x] Reconcile each row against the owner and the call site, citing `file:line`
- [x] Correct the rows the follow-up card names (shop 240-241, ingame 252, game-over 216-218,
      collection-menu 232) and the blind-select pair it flagged
- [x] Extend the same pass to the four further tables carrying the class (joker-grid, pause-overlay,
      main-menu) so the corpus does not read two ways
- [x] Change record + `INDEX.md` row

## Verification

- **Documentation gates**: `python3 scripts/check-doc-index.py` (green — 118 documents, every
  backticked repo path added by this change resolves), `bash tests/unit/check_doc_index_selftest.sh`
  (green, 23 cases), `bash scripts/check-context.sh` (green), `make check-docs` (green),
  `bash scripts/check-chg-record.sh` (green), `python3 scripts/check-conflict-markers.sh --head`
  (green).
- **`make test`**: green on the branch tree — `exit 0`, "All suites passed", 83 suites
  (`check-test-targets: OK — 83 suites, every one wired`). This branch changes no `src/` file, so for
  it `make test` is a **tree-soundness check**, not a verdict on the change: it asserts that the tree
  this documentation describes still builds its suites and passes its fixture/consistency gates.
  Nothing is waived.
- **PSP build**: not run. No `src/` file is touched, so there is nothing for it to judge — this
  record does not claim a build.
- **NOT verified here**: any runtime claim. Nothing in this record asserts what any transition looks
  like frame by frame on the emulator; every mechanism above is read from the call site named beside
  it.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §1/§2 stay the owners of the mechanism and are
      unchanged here (this change brings the satellites into line with them); the satellite specs it
      corrects are `docs/design/specs/{shop,ingame,game-over,collection-menu,blind-select,joker-grid,pause-overlay,main-menu}.md`.

## Notes

- **Why this is one landing and not seven.** The rows are one class — a spec table describing a
  transition mechanism the port does not have — and the fix for each is the same read of the same
  owner. Landing them apart would leave the corpus reading two ways in between, which is the state
  that produced this card.
- **The #844 mask is the mechanism the old tables were reaching for.** `animation-timing.md` §1
  mentions it only where it is *skipped*; it is a real 0.15s black-out + 0.18s reveal
  (`game_start_sub_transition()` / `sub_transition_reveal()`, `src/game_state.c:814-843`, drawn at
  `src/draw_core.c:1137`) and it is what every input-driven same-stage switch plays — pause, run
  info, deck info, per the comment at `src/draw_core.c:1133`. Rows that used to say "Fade-out
  overlay" now name it. If a future landing wants §1 to state the mask's durations as part of the
  rule, that is a §1 edit, not a satellite one.
- **`docs/changes/TEMPLATE.md` carries the `-e ` line.** The stray that was removed from
  `options-popup.md` is not a one-off: `scripts/workflow/chg-new.sh` copies the template, and the
  scaffold it produced for *this* record also carried `-e ` before `## See Also` (alongside the
  known `sed` clobber of line 1). Every future record inherits it. Not fixed here — it is the
  scaffold's lane, and this branch is about transition tables — but it is a one-line fix in the
  template that would stop the artifact spreading.
- **`game-over.md`'s two menu-ward rows were wrong in the destination, not only the mechanism.** Both
  buttons land on the main menu; only "New Run" also resets the run. The table now says which is
  which, because "Run Config (New Run)" was the sentence a reader would have trusted when writing an
  input-matrix row.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1676-phase-transition-slide|CHG-1676 — the phase transition slide]]
- [[docs/changes/CHG-1724-run-start-cover|CHG-1724 — the run start keeps its cover]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
