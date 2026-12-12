---
type: doc
status: done
area: project
tags: [panel, ui, table, dock, overflow]
---

# CHG-2549-hand-overflow

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

`ingame.md` §8 gives the table (53) and the dock (54) one overflow rule: cards
are a fan when they fit and a straight scrolling row when they do not. #2548
shipped the two zones with a placeholder row that stopped at five cards — every
count above five was clamped, so the sixth card could not exist, let alone be
scrolled to. The zones are 300 px wide with 46 px cards: five fit
(`5×46 + 4×8 = 262`) and six do not (`316`).

The rule has to hold in **both** zones. The table holds the hand while choosing
and the played cards while scoring; the dock holds the remaining hand while
scoring. A played hand is at most five, so it always fans — the remaining hand
is the case that can overflow the dock.

## Approach

- **One pure layout, both zones.** `panel_card_row(count, focus)` returns the
  row's state (`count`, clamped `focus`, leftmost full card `first`,
  `scrolling`); `panel_card_rect(row, zone, index, …)` returns the rect the card
  would paint in whatever registered rect owns it. The draw, the unit suite and
  the screen all ask the same two functions, so 53 and 54 cannot drift into two
  rules.
- **A fan is the hand's fan.** At five or fewer the row is centred on the 8 px
  card grid and arcs with `HAND_FAN_Y_RISE`, the parabola `hand_layout.c`
  already uses (the PSP does not rotate cards, so the shipped fan's visible
  shape is the rise, not the angle). A fan card is never clipped.
- **A scrolling row is straight and uses the container gutter.** Above five the
  pitch is `46 + 4 = 50`: five full cards are 246 wide, centred in 300 they are
  inset 27, and the sixth starts at `27 + 5×50 = 277` — exactly half of it
  visible at the zone's right edge. `_Static_assert`s pin the pitch, the inset
  and that half-card at compile time, so the affordance cannot drift.
- **One card per press, focus moves with it.** The focused card is the last
  fully-visible slot; the press that would take it past the fifth moves the
  window exactly one card (`first = focus - 4`, clamped at both ends, no wrap
  per `panel.md` §4). The row is fed the hand's existing focused card — the
  input path already moves `highlighted_item` one per LEFT/RIGHT press — and
  only while the hand is the zone being driven, because that one cursor also
  indexes jokers, consumables and shop rows.
- **Clipping is the affordance, not a lost card.** `panel_card_rect` clips only
  the card immediately after the window; every other visible card is whole, and
  every card index becomes whole under some focus (asserted for an eight-card
  hand). The clip is done in the geometry rather than left to the zone scissor,
  so the recorded rect is inside 53/54 and the `panel.md` §6.1 overflow check
  still holds.
- **The row is live.** The tree is built once per screen entry, so
  `ui_panel_update_table_dock()` refreshes the two integers the row reads
  (count, focus) from `ui_panel_table_dock_contents()` every frame in
  `ui_update_run_ui()`. Without that call site the panel would only ever show
  the counts it was built with — the #2548 failure mode. Replacing the dock's
  *occupant* when the state flips is still the drop's job (#2554).
- **Counts are no longer clamped.** `TableDockContents` carries the real hand,
  played and remaining counts; the clamp belonged to the placeholder and would
  make the overflow rule unreachable.

## Tasks

- [x] Add `PanelCardRow` + `panel_card_row()` / `panel_card_rect()` — one rule for 53 and 54
- [x] Fan at five or fewer (8 px grid, hand-fan arc), scrolling row above five
- [x] Scroll on the 4 px gutter so the next card is exactly half-visible at the edge
- [x] Window follows the focused card one card per press, clamped, no wrap
- [x] Remove the five-card clamp and carry `hand_focus` in `TableDockContents`
- [x] Refresh count/focus from the real frame path (`ui_update_run_ui`)
- [x] Host tests: fan and scroll rects in both zones, one-card steps, reachability
- [x] Screen test: build the REAL run tree, update it, draw the REAL table zone

## Verification

- [x] Build passes (`make`) — the worktree build (empty object dir, `make -j8`) exited 0, and the
      plain `make` that follows it exited 0
- [x] Tests pass (`make test`) — exit 0; 77 PASS / 0 FAIL, with `test_panel` and
      `test_ingame_screen` both green including the five new overflow cases
- [x] Visual verification (if UI change) — `ingame` moved by **2478 px** (bbox 131,110–411,170:
      exactly the table zone's card row), was re-recorded on its own in `c5fa97c7`, and the sweep's
      own comparison then reported **0 px over tolerance** (`make golden-test GOLDEN_SCREENS="ingame:2"`).
      The final gate run matched all five in-scope screens: `ingame`, `shop`, `blinds` and
      `cashout` at 0 px over tolerance, `menu` at 7 px (within tolerance, PASS).
      `make pre-merge-fast` exited **2** on the final tree; the cause is the capture-harness
      verdict row, not a pixel — see Notes.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

- **Focus source.** The panel's table is not yet the interactive hand; the real
  hand's LEFT/RIGHT input still owns `highlighted_item`. This slice reads that
  focus so the row scrolls on the frame the press lands. When #2554 moves the
  hand into the panel, the focus graph (`panel.md` §4) is the follow-up, not a
  second cursor here.
- **Golden.** The gate named one moved screen, `ingame`; the diff's bounding box
  (131,110–411,170) is the table zone's card row and nothing else, which is what
  makes the move intended rather than a capture artefact. It was re-recorded in
  `c5fa97c7`, a commit that touches goldens only (never the code commit — that is
  what the provenance check catches), and re-running the sweep's comparison gave
  `match: true, 0 px over tolerance`. `golden.json` now records the screen against
  `v0.14.2-2073-g5f5f0152`.
- **Gate run.** `make pre-merge-fast` exits **2** on this base, before and after the
  golden re-record. Two rows are responsible, and neither is this change's pixels:
  1. The first run's pixel mismatch (`ingame`), fixed by the re-record above; every
     run after it matched all five in-scope screens (`menu` 5–7 px, within tolerance;
     the rest 0 px).
  2. Step 0a-3 (capture harness) reports COULD NOT AUDIT **even though the check
     passes alone**: `bash scripts/golden-sweep.sh --check-only` prints
     `CLEAR: no capture in flight — the sweep would run` and exits 0, and the capture
     it guards then ran. The gate still fails the row because `scripts/lib/verdict.sh`
     has no `check-capture-harness` entry — `verdict_state check-capture-harness 0`
     returns `error`, which `verdict_gate_outcome` maps to `fail` for every exit code.
     That is a gate-wiring defect introduced with the step (#2559), not a verdict
     about this branch; the fix is two rows beside `check-golden-gate` (0 → ok,
     2 → could-not-audit). It is left alone here because it is outside this ticket.
  `cashout` is also reported stale (1 declared-source commit since its 18-behind
  anchor) because `src/screen/ingame.c` is one of its declared sources; its pixels
  matched and `stale` is a WARN, not the exit-code cause. Re-recording it changes
  nothing: the frame is byte-identical and the recorder deliberately keeps the
  original provenance for an unchanged frame.
- **Source-map gap (follow-up, not this ticket).** `panel.c` draws in `ingame`,
  `shop` and `cashout`, but none of those screens' declared-source rows in
  `tests/integration/golden/README.md` names it. This branch's pixel comparison
  caught the move only because `src/screen/ingame.c` (the update call site) changed
  too. A panel-only drawing change would currently escape the scoped pixel gate;
  adding `src/ui/panel.c` to those rows is a small, separate fix.
- **Scoring.** A played hand is at most five (`game_move_selected_cards_to_played_cards`
  caps selection at five), so the table keeps its fan while scoring; only the
  dock's remaining hand can scroll, and the scoring lock keeps the window still.
- **Not the drop.** The dock's occupant still changes only when the tree is
  rebuilt; swapping it in place, and the 18-frame hand drop, are #2554.

## See Also

- [[docs/design/specs/ingame|In-game]] §8 · [[docs/design/specs/panel|Panel build contract]] §4/§6
- [[docs/changes/CHG-2548-table-dock|CHG-2548 — the table and the dock]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
