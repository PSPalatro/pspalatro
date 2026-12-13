---
type: change
status: active
area: project
tags: [chg, docs, anim, overlay]
created: 2026-09-21
---
> **Citations are as-of this record's date.** Several `file:line` references below name code
> that has since moved or been removed — that is what the record is about. They are not stale
> references and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-1734-animation-timing-overlay-mechanisms

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`docs/design/animation-timing.md` §2 is the owner of the port's overlay show/hide behaviour, and the
satellite specs cite it for that. It said one thing: **"All overlays (pause, settings, options,
collection, run info, booster, cash out, game over) — Instant (immediate show) / Instant (immediate
hide)"** (`:78`), implemented in `ui_show_overlay()` / `ui_hide_overlay()` `(src/ui/ui.c)` (`:89`).

Read at the call sites, all three parts of that are wrong:

- **The cited file.** `ui_show_overlay()` and `ui_hide_overlay()` live in
  `src/ui/ui_builders.c:192` / `:224`. `src/ui/ui.c` compiles and owns `g_overlay_root` /
  `g_overlay_fading` and carries a compatibility comment at `:1612-1623`, but not the functions. The
  cited file's own comment contradicts the sentence it was cited for: "Immediately hide and clear the
  overlay. No fade-out animation" (`src/ui/ui_builders.c:226-230`).
- **One row, four mechanisms.** Only Collection, Profile and Language reach the frame through the
  shared container. Pause and Run Info are *masked* same-stage switches (#844, 0.15s to black
  `EASE_IN_QUAD` → 0.18s reveal `EASE_OUT_CUBIC`, `src/game_state.c:824-833` / `:814-817`); Settings,
  Options, Pause, Run Info, Booster, Cash Out and the rest of the panels are screens with their own
  root, built by the screen router and drawn with `ui_create_subpage_draw(<root>)`; run setup draws
  itself (#1434, `src/ui/ui_run_setup.c:1099-1113`).
- **The decision note was scoped to nothing.** "Overlay show/hide is instant by design" is true of the
  container and false of everything else; §7's item *"Use spring (`ui_spring_update`) for UI overlay
  show/hide"* still told the next agent to add the mechanism §2 says was removed.

Nothing goes red on this drift. `scripts/check-doc-index.py` cannot bound the basename form — the
overlay cite was a resolvable `src/` path — and no checker compares a §2 claim with its call site.

## Approach

Rule, applied one claim at a time: **reconcile against the call site, cite `file:line`, leave alone
what already matches.** Every code claim below was read at the line given. No `src/` change follows —
the port is the authority; the doc was the thing that had drifted.

What §2 says now:

- A four-row table — **shared container** (Collection/Profile/Language), **the #844 mask** (Pause,
  Run Info, Deck Info), **screens with their own root**, and **run setup, which draws itself** — each
  row naming the screens and the `file:line` that implements it. The old row's eight names are all
  still accounted for; three of them (settings, options, run info) are in the own-root row rather
  than the container row.
- **Pause is not an instantaneous overlay, and leaving it has three mechanisms.** START is a
  same-stage `game_go_to_stage()` (`src/game_input.c:81`) → the mask. Continue replays that same
  switch and the same mask (`src/input/input_pause.c:34`); CIRCLE goes through
  `game_go_back_to_previous_stage()`, which writes stage, `sub_stage` and `screen_layer` directly —
  no mask, no slide (`src/input/input_pause.c:57`; `src/game_state.c:511-516`); Main Menu is a real
  stage change (the pane slide) plus `ui_hide_overlay()` (`src/input/input_pause.c:44-45`). Opening
  Settings from the pause panel is the `g_pause_show_settings` flag, not a screen change
  (`src/screen/pause.c:114-121`), so it plays no mask either.
- **The decision note is scoped to the container**, with the rationale cited where it now lives with
  the code (`src/ui/ui_builders.c:215-219` show side, `:226-230` hide side) instead of at
  `src/ui/ui.c`.
- **Chrome as a second axis**: every path except run setup draws through the shared sub-page helper
  (`src/ui/ui_common.c:226`), which paints the dim and — unless the root declares `supplies_panel`
  (`:249`) — the procedural white-border/charcoal panel; settings declares it and paints its own
  (`src/ui/ui_settings.c:814`, `:829-836`).
- **The dead spring machinery is named as unrealised**, not as a mechanism: `g_overlay_fading` is
  written only as `0` and the fade block that reads it never runs (`src/ui/ui.c:1274`, `:1344-1367`;
  `src/ui/ui_common.c:232`), the `ui_push_overlay()` / `ui_pop_overlay()` pair the old header comment
  documents no longer exists (`src/ui/ui.c:1612-1623`), and the node-spring branch of
  `ui_anim_update()` is unexercised (`src/ui/ui.c:1324-1334` — nothing in `src/` assigns
  `UINode.spring.tension`; `src/ui.h:143` declares the field). The spring that *is* live is the
  card/booster `draw_spring` family (`src/screen/ingame.c:475-476`, `src/screen/shop.c:255`,
  `src/game.c:820`, the booster pop at `src/events_actions_blind_booster.c:315-346`). §7's stale item
  was corrected to say so. Removing the dead machinery is `src/` work, filed as **#1736** — not done
  here.
- **Citations repaired:** §2's `(src/ui/ui.c)` → `src/ui/ui_builders.c:192` / `:224` (and `ui.c`
  kept only where it is genuinely the owner: `g_overlay_root`, `ui_anim_update()`,
  `ui_spring_update()`); §3's bare `(draw_ui.c)` → `src/draw_ui.c:710`. §1's bare `draw_core.c` was
  already qualified by #1676/#1724 in the merged tree, and §4/§5/§6 carry no bare-basename reference.
- **The satellite specs that cite §2 for a spring were repaired in the same pass**, because the new
  §2 makes them false in a way a reader would follow: `stats-modal.md:170`, `settings-modal.md:159`,
  `booster-open.md:227` and `cashout.md:206` all promised a "spring fade-in/out (0.3s/0.2s)" for a
  panel. Each now says what the call site does (a direct `sub_stage` write for stats/settings; the
  mask skipped inside the event coroutine for booster-open and cash out) with the cite.
- **Options is called out, not listed as a container overlay.** `ui_overlay_build_content()` builds
  content for Collection, Profile and Language only (`src/ui/ui_builders.c:175-190`) while
  `ui_show_overlay(OVERLAY_OPTIONS)` is still the push (`src/ui/ui_menu.c:38`,
  `src/input/input_menu.c:276`) and the modal is the Options screen's own root
  (`src/screen/menu.c:217-221`). The doc records the fact; whether the empty container should still
  be pushed is part of #1736.

Deliberately left alone: §1 (already per-leg since #1676/#1724), §4's shop item fly-in row and §6's
`ease_out_back` row (`shop.md`'s "Booster Open" misattribution is card t_78887e5a's lane), §5, and
every §2-adjacent row that already matches its call site (`collection-menu.md:227-232`,
`profile.md:131-132`, `joker-grid.md:219/:225`, `options-popup.md:74`, `run-config.md:241`,
`blind-select.md:356/:362`).

## Tasks

- [x] Read `animation-timing.md` §2 and every doc that cites it for overlay timing
- [x] Reconcile each claim against the call site, citing `file:line`
- [x] Split the one row into the four mechanisms, with the pause entry/exit asymmetry
- [x] Fix the `src/ui/ui.c` → `src/ui/ui_builders.c:192`/`:224` citation and §3's bare `draw_ui.c`
- [x] Correct §2's retained-spring sentence and §7's overlay/spring note
- [x] Name the dead spring machinery as unrealised and file the `src/` issue for it (#1736)
- [x] Repair the four satellite "spring fade-in/out" citations of §2
- [x] Change record + `INDEX.md` row

## Verification

- **Documentation gates**: `python3 scripts/check-doc-index.py` (green), `bash scripts/check-context.sh`
  (green), `make check-docs` (green), `bash scripts/check-chg-record.sh` (green),
  `bash tests/unit/check_doc_index_selftest.sh` (green — the checker is not touched by this branch).
- **`make test`**: green on the branch tree — all suites passed. This branch changes no `src/` file, so
  for it `make test` is a **tree-soundness check**, not a verdict on the change: it asserts that the
  tree this documentation describes still builds its suites and passes its fixture gates. Nothing is
  waived.
- **PSP build**: not run — no `src/` file is touched, so there is nothing for it to judge.
- **NOT verified here**: any runtime claim. No emulator witness was produced for any transition in
  this record; every mechanism is read from the call site named beside it.
- **Reachability**: `git diff --stat github/main HEAD` empty after the merge (the branch is merged
  with a freshly fetched `github/main` before landing).

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §2 is the file this change repairs; §7 is corrected in
  the same file. The satellite specs it touches are
  `docs/design/specs/{stats-modal,settings-modal,booster-open,cashout}.md`; no other context file
  names the overlay show/hide mechanism.

## Notes

- **The card's pause-leave detail was wrong, and the row says what the code does.** The card's body
  parenthesised Continue with "stage branch → pane slide". Continue calls
  `game_go_to_stage(previous_stage, previous_sub_stage)` (`src/input/input_pause.c:34`) and the pause
  overlay never changed the stage, so `stage != g_game_state.stage_state.stage` is false: the call
  takes the **same-stage** branch at `src/game_state.c:874-895`, i.e. the #844 mask, not the slide
  machine. That matches the pause-overlay row #1730 landed (`ingame.md:256`, `pause-overlay.md`).
- **`src/ui/ui.c` cannot be replaced everywhere**, exactly as the card warned: it is the owner of
  `g_overlay_root`, `ui_anim_update()` and `ui_spring_update()`. Only the two function citations
  moved.
- **The card's `(src/draw_ui.c:27, :276, :401)` NULL-chrome cites are the legacy collection fallback,
  not the live path.** Those three `ui_create_subpage_draw(NULL)` calls sit in
  `game_draw_collection_*()`, which `src/screen/menu.c:243-246` only calls when
  `g_active_overlay != OVERLAY_COLLECTION` — the live collection overlay is drawn through the
  container at `src/screen/menu.c:204-208`. §2 records the live path only; the fallback is untouched.
- **Two issues carry this defect, one change record.** Issue #1734 is this branch's issue (filed
  against the card). Issue #1736, filed while writing this record, is the *follow-up* `src/` cleanup
  the §2 paragraph names; it stays open and is not closed by this PR.
- **Hotspot**: `docs/design/specs/booster-open.md` is also in card t_78887e5a's lane (its §5 table row
  claims a 0.3s "pack slides down from top"). This branch edits only line 227 (the §2 citation); a
  merge of both should be a clean keep-both.
- **The `-e ` scaffold artifact is still in `docs/changes/TEMPLATE.md`** (unchanged by this branch;
  see CHG-1730's note).

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1730-satellite-transition-tables|CHG-1730 — the satellite transition tables]]
- [[docs/changes/CHG-1724-run-start-cover|CHG-1724 — the run start keeps its cover]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
