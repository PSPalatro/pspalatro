---
type: change
status: active
area: project
tags: [chg, anim, transition, ui]
created: 2026-09-21
---

# CHG-1729-run-start-cover-fade

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1724 (CHG-1724) decided the run start (menu → blind select) keeps a **cover** rather than a pane
slide, because the reference masks that screen change instead of moving a pane: `G.FUNCS.start_run`
(`functions/button_callbacks.lua:2901`) wraps the change in `G.FUNCS.wipe_on()` / `wipe_off()`. That
record also named the half of the reference's motion the port was still missing. The port's cover is
the menu's own full-screen black quad (`src/screen/menu.c:305`, `alpha = CLAMP(t/30)`), it is drawn by
the *menu screen*, and `game_start_run()` destroys that screen at the switch
(`ui_screen_invalidate(UI_SCREEN_MENU)`, `src/game_state.c:484`). The sequence before this change:
opaque from tick 30 (0.5s), switch at tick 56 (0.93s), then blind select in one frame out of full black
— ~0.43s of opaque black and a hard pop. `docs/design/specs/blind-select.md` §5's own row had already
claimed the missing half ("Fade-to-black → **fade-in**"); #1724 corrected it to "the reveal is a cut
today" and pointed here.

The reference's cover **outlives** the switch: `wipe_off` (`:3072`) holds it (`delay(0.3)`, particles
off) and only then eases `colours.black[4]` / `colours.white[4]` from 4 → 0 over 0.3s, with the arriving
screen already behind it. `G.FUNCS.start_run` is one function for New Run, Challenge and Continue
(`:1781`, `:1785`, `:1792`) — so the port's three bare Continue writes, which had no cover at all, are
the same leg.

## Approach

Arm the cover the port already owns — the #844 mask, `sub_transition_alpha`, the overlay quad drawn
over the stage UI after the transition step (`src/draw_core.c:1137`) — opaque at the switch, then ease
it off. New `game_start_run_cover()` (`src/game_state.c:883`, declared at `src/game_api.h:133`), called
once per entry into BLINDS that bypasses `game_go_to_stage()`:

- New Run / Challenge: the tail of `game_start_run()` (`src/game_state.c:517`) — after every state write
  and after the Challenge override (which does not touch the stage), so nothing below the arming can
  invalidate the screen it covers.
- Continue: the three bare writes (`src/input/input_menu.c:212`, `:583`, `:747`).

Decisions, and why:

- **Hold 0.3s, then fade 0.3s — the reference's own numbers**, not the #844 sub-stage fade's
  0.15s/0.18s. That pair is a fade *in* plus a fade *out* around a same-stage cut, and its lengths exist
  to keep the mask short; this leg has no fade-in half at all (the screen behind is already black on the
  splash path, and the Continue paths replace the screen outright), so the whole animation is the hold
  and the out-fade — the mechanism's owner sets its length. The hold is also what keeps the Continue
  entries from reading as a flicker: with no splash behind them, a cover with no hold is a blink.
- **The curve is the mask's own `EASE_OUT_CUBIC`** (#844), so one quad keeps one "ease off" curve rather
  than two. Recorded divergence: the reference's ease event is linear (`func = function(t) return t end`).
- **Armed at full alpha, with no fade-in.** There is nothing to fade in over: the menu's quad was
  already opaque, and the Continue paths go from a live screen to the cover in one frame — which is what
  `wipe_on` does too (the cover is a particle disc at full scale).
- **The hold is a track that animates the cover to the value it already has** (1.0 → 1.0, `EASE_LINEAR`)
  whose `on_complete` chains the reveal: the anim pool has no delay primitive, and this rides the same
  `on_complete` chain the #844 reveal already uses. Pool exhaustion is handled explicitly — no hold
  track means no reveal would ever be chained, so the cover is dropped rather than parked over the
  arriving screen (the shape of #1676's pool guards).
- **`reduced_motion` keeps its promise**: no cover is armed, an in-flight track is stopped and alpha is
  forced to 0, so the screen change stays a cut with no extra delay (the #844 / #1676 precedent).
- **A settled frame is untouched**: the cover is armed only at a switch, lands on exactly 0.0f, and
  `draw_core.c`'s overlay branch is skipped at alpha 0 — so no frame outside the reveal moves, and no
  golden is affected. Pinned by the tests below; no re-record was made.

## Tasks

- [x] Arm the #844 mask opaque at every entry into BLINDS (New Run / Challenge + the three Continue writes)
- [x] Decide the hold + fade durations and record them (`docs/design/animation-timing.md` §1)
- [x] Update the rows that describe this leg (`docs/design/specs/blind-select.md` §5,
      `docs/design/specs/run-config.md` §5/§7) and the cites my edit shifted
- [x] Tests: hold/fade, reduced_motion, re-arm, and each Continue entry arming the cover
- [x] Change record + INDEX row

## Verification

- **Suites for every `src/` file touched.** `test_game_state` (game_state.c — three new cases) and
  `test_input_menu` (input_menu.c — one new case covering all three entries): both pass, no unwaived
  sanitizer findings. `tests/unit/Makefile` needed no new link entry: `game_state.c` defines the symbol,
  and `INM_SRCS` — the only target that links `input_menu.c` — carries a local stub for it in the
  suite's own stub block, which is the pattern that file documents for a TU it deliberately excludes.
- **Mutants: six, each killed at a named assertion, sources restored afterwards and both suites re-run
  green from the restored tree** (`git status` clean). M1 hold = 0s → the hold loop's opacity assertion;
  M2 no `reduced_motion` gate → the reduced-motion case's `alpha == 0.0f`; M3 the cover never armed
  opaque, and M5 `game_start_run()` not arming → the arming assertion right after `game_start_run()`;
  M4 a re-arm that does not stop the in-flight track → the stale-track assertion (the re-arm case would
  also catch it; the suite aborts at the first failure); M6 a Continue entry not arming → `g_cover_armed
  == 1` in `test_input_menu`. Each mutant was built from `make -C tests/unit clean` first — the link
  sets list `.c` files only, so a stale binary would otherwise survive a header-level mutant.
- **`make test` — exit 0, "All suites passed"**, 83 suites (`check-test-targets: OK — 83 suites`), zero
  `runtime error:` lines. One earlier run of the same target went red on a single case that is **not
  this change**: `check-pre-push-hook`'s load-sensitive budget (`the hook cost 1218ms … budget 1000ms`)
  while a sibling lane's PPSSPP was on the box — and because that target is a prerequisite of
  `tests/unit`'s `run:`, that run never reached a suite. Standalone in this tree the same case costs
  **234ms** against the 1000ms budget, and the re-run is green. Nothing is waived.
- **PSP build.** `make -j8`: the unity TU compiles and **links `pspalatro.elf`** (`psp-fixup-imports` +
  `psp-strip` succeed; `make version` → `v3000_6308d803`), then stops at
  `pack-pbp … ERROR: Could not open the file. (ICON0.PNG)` — the fresh-worktree stop (the deployed
  assets are not here). `make check-dev-build` (CI's per-file build, `-DDEV_PERFILE_TU`) compiles all
  113 TUs with no errors and links `pspalatro_dev.elf`, then stops at the same `pack-pbp` step. Read as
  "the tree compiles and links in both shapes", not as a `pre-merge-check` pass.
- **Goldens: untouched, no re-record.** `make test`'s golden prerequisite checks are green (fixtures
  verified, anchors judged, no frame compared — several anchors are reported as presumed stale, which is
  their pre-existing state on this base and not a verdict on this change). Nothing in this change moves a
  settled frame: the overlay is armed only at a switch and lands on exactly 0.0f.
- **Style and corpus**: `git clang-format` over the changed lines (src/ and tests/) is clean;
  `check-chg-record.sh`, `check-doc-index.py` (118 documents) and
  `check-conflict-markers.sh --head` are green; `check-test-reachability.py` reports no module lost
  reachability.
- **NOT verified here**: any runtime/emulator claim. There is no PPSSPP runtime carrying the licensed
  archive in this checkout, so nothing in this record asserts what the reveal looks like frame by frame
  on the device — the mid-reveal frames stay unclaimed, exactly as CHG-1724 left them.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §1 is the canonical owner of the transition mechanism and
      is corrected in place; the satellite specs that quoted it (`blind-select.md`, `run-config.md`) are
      corrected with it. No ownership, path or architecture change.

## Notes

- **The splash's own 0.43s of black is untouched** (it is the splash's, #1677, and #1724 left it alone),
  so the run start's black now reads ~0.43s before the switch plus the cover's 0.6s after it. The
  reference spends only its cover's 0.6s because it has no splash; if the total wants trimming, that is
  a splash question, not a cover one.
- **The cover's colour is the port's black** (the quad's `graphics_make_color(0, 0, 0, a)`); the
  reference's wipe disc is `HEX("4f6367FF")`, a slate grey. Not changed here: the leg's cover colour was
  settled with the splash's quad in #1724/#1677, and the same quad carries both.
- **`src/ui/ui_run_setup.c:758` carries the same Continue write for the run-setup *tree* path**
  (`on_activate_start`). It has no dispatcher in `src/input/` — the three `on_activate()` call sites are
  the options modal, settings and stats — so it is dormant and is not armed here. If it is ever wired,
  it needs the same call.
- **The tag-booster returns to BLINDS are not run starts** (`src/input/input_game.c:282`,
  `src/game_items.c:470`, `src/events_actions_blind_booster.c:543`) and are untouched: the reference's
  `start_run` is the run-start function, and those paths close an overlay rather than start a run.
- **Not folded in**: the satellite transition tables that still describe the pre-#1676 fade-to-black for
  legs that now slide are the other follow-up card (#1730), not this one.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1724-run-start-cover|CHG-1724 — the run start keeps its cover]]
- [[docs/changes/CHG-1676-phase-transition-slide|CHG-1676 — the phase transition slide]]
- [[docs/design/specs/blind-select|Blind Select Spec]]
- [[docs/design/specs/run-config|Run Config Spec]]
- [[HOME|Back to Home]]
