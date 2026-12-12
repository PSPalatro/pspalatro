---
type: doc
status: active
area: project
tags: [chg, panel, locks, drop]
---

# CHG-2554-locks-and-drop

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-26 |
| Owner | plan agent |

## Context

The panel contract (`docs/design/specs/panel.md` §3/§5/§6.4) names two locks with different
lifetimes and one transition. None of the three is in the code yet:

- input is gated only by `automated_event_run()` (`game_loop.c`), which is coroutine activity, and
  it **drops** a press because `input_was_button_pressed()` is a one-frame edge;
- the overlay entries are fields (`g_shop_entry_frame`, `cash_out_panel_y`), not locks, and do not
  gate input;
- while a hand scores the remaining hand keeps 53's lower band and 54 still holds the action bar;
  `#2562` deferred the dock's occupant swap to this ticket.

## Approach

The plan (`docs/plans/2554-locks-and-drop.md`) is the record: two independent lock records owned
by the panel (`panel_lock_*`), an input queue that latches pressed edges during either lock and
replays them once on release, a focus pass skipped while locked, and an 18-frame ease-out drop
(`panel_drop_offset`) that moves the remaining hand from 53's band into 54 and swaps the dock's
occupant.

## Tasks

- [x] Slice 1: two lock records with separate lifetimes; scoring derived from the pass, entry from its 20-frame clock
- [x] Slice 2: input inert while locked, press latched and replayed once on release
- [x] Slice 3: focus keeps `highlighted_item`, draws unfocused while locked
- [x] Slice 4: the drop — 18 frames, ease-out, remaining hand into 54, occupant swap
- [ ] Slice 5: the §6.4 acceptance checks in the suite; goldens re-recorded in a goldens-only commit

Slices 1–4 are on this branch. Slice 5's suite half is done (the two-lock case, the queue case, the
unfocused-frame case, the drop's curve/clock/swap); its golden half is blocked, below.

## The drop (slice 4)

`panel_drop_offset(frame)` returns the distance the hand still owes, not a progress ratio: the hand
*stays* in the dock for the rest of the pass, so once it has landed the caller has no second number
to consult. Frame 0 is the table's scoring band (146), the landing frame is 54's docked band
(`PANEL_HAND_Y_DOCKED`, 214), and both are asserted inside the regions they belong to.

- The clock is the **pass's**: `panel_drop_tick()` reads the scoring lock, so there is no drop
  without a pass and no pass that keeps counting after 18 frames. Reduced motion parks it on its
  first frame — an animation there is nothing to watch, so nothing to skip.
- `game_get_hand_y()` is the one owner of where the hand rests, so the arrange path and the
  per-frame update cannot disagree; the panel answers `-1` when no drop applies and the caller
  keeps its own band.
- The occupancy swap is **in place and non-destructive**: `ui_panel_update_table_dock()` hides the
  outgoing dock occupant instead of destroying it, because that occupant is the screen's — `ingame.c`
  parents the real rail buttons into it and clears its draw hook, and nothing would rebuild them.
  The screen then re-applies the draw hooks each frame: whichever region holds the hand gets the
  real hand draw, and 53's played placeholder gives way to the frame path's real cards.

### Judgement calls

- **Hide, never destroy, the action bar.** §2 says 54 never *draws* two occupants; a hidden node
  paints nothing and `panel_region_occupant_count` counts only what paints. Destroying it would be
  the cheaper swap and the wrong one.
- **The builder keeps its single-occupant contract.** A tree built while choosing still holds one
  occupant per region — the existing suite pins that — and the second one arrives only when the
  state changes, which is the moment the drop exists.
- **The panel owns the band, the screen owns the paint.** Adding the hand's draw hook here would
  make the panel draw cards, which is the renderer's job and the seam #2562 drew.
- **The travelling hand is drawn at the frame level.** A node's hook runs inside its parent
  region's scissor, and the hand crosses the 4 px gap between the regions (53 ends at 198, 54
  starts at 202). Held by either region, half the travel would be clipped — so the 18 travelling
  frames are drawn from `game_draw_ingame()` with the panel's rect, and the landed hand is 54's
  occupant again. `panel_drop_travelling()` is what tells the two cases apart.

## Verification

- [x] `make edit-gate` — build ok; 59 suites green (the selection for this diff, up from 43 when
      only slices 1–3 were here). It took three runs to get a clean one and the reason is #2600: a
      host test deletes `highscores.dat`, so the run after it reports the pair as a coverage gap
      until the file is restored.
- [ ] `make -C tests/unit run` — not run in full. The gate's 59 suites are the ones this diff links;
      the whole suite belongs to the landing gate, which needs the runtime below.
- [x] Goldens: **verified — there was nothing to re-record.** The licensed archive is on this
      machine at `~/.balatro-ref/game.love`; it is not in the checkout and `ppsspp` is not on `PATH`,
      which is why the first reading of this ticket said "no runtime" — that reading was wrong, and
      the deploy/`GOLDEN_RUNTIME` fallbacks in `tests/integration/golden/README.md` are the answer.
      `ingame` compares byte-identical, as do the other five screens that read `panel_rects.h`
      (`blinds`, `shop`, `cashout`, `deck_info`, `pause`, `runinfo`); 25/25 remain pairwise distinct.
      **What this does not prove:** the capture is frame 120 and no scoring pass runs there, so it
      shows the drop did not move a captured frame — not that the drop's own pixels are right. That
      is #2555's harness (out of scope here, as the plan says).

## Context sync

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

The plan is committed before any code, per the repo's plan-artefact rule.

Slices 1–3 landed on `feat/2554-locks-and-drop` on 2026-10-23; this record was still the scaffold
until 2026-10-26, so its `status` read `done` over an empty Task list — a record that lied in the
one field a reader checks first.

The edit gate surfaced two defects the day it was first run against this branch:

1. `ui_draw_focus_pass()` asks `panel_input_locked()` every frame, but the host suites that link
   `ui.c` without `panel.c` had no definition — four targets failed to *link*. Fixed with the weak
   stub beside the existing `panel_lock_tick()` / `panel_lock_sync_scoring()` pair.
2. `test_blinds_builder` had not compiled on `github/main` since `e0d1abb1` (#2553) added a
   `PANEL_BLIND_W` assertion without including `ui/panel_rects.h`. Nothing caught it because there
   is no CI (#2577). That fix is on this branch and is not #2554's work.

`highscores.dat` and `profile1.dat` are tracked on `main` (added by `c4494fc8`) although they are
save files a test run writes into the CWD; a run that removes them makes the edit gate report them
as a coverage gap. They are left as they are here — pruning them is its own ticket.

## See Also

- [[docs/plans/2554-locks-and-drop|Plan]]
- [[docs/design/specs/panel|Panel build contract]]
- [[docs/README|Documentation Map]]
