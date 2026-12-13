# Plan: #2554 — the two locks, and the drop

**Current** — the plan being implemented for #2554; once merged it is the record of the decision.
**Issue:** [#2554](https://github.com/scotthawes/PSP-latro/issues/2554)
**Parent:** [#2546](https://github.com/scotthawes/PSP-latro/issues/2546) · **Contract:** `docs/design/specs/panel.md` §3, §5, §6.4

## Goal

Two locks with different lifetimes, and the 18-frame drop that moves the remaining hand into the
dock. The contract is three sentences and each one rules out a tempting shortcut:

| | rule | the shortcut it forbids |
|---|---|---|
| scoring lock | starts when a hand is played, ends when the scoring pass ends | a lock released by a frame count |
| entry lock | starts when an overlay transition starts, ends after **exactly 20 frames** | a lock released by the coroutine ending |
| queue | a press during an entry is **actioned once the lock releases** | dropping the press because the frame was gated |
| drop | remaining hand, table → dock, **18 frames**, ease-out | an instant swap at the scoring boundary |

They are two locks in code, not one flag: releasing one must not release the other.

## What is there today (measured)

- `game_loop.c:15` computes `no_input = automated_event_run()` and `game_input_update(no_input)`
  gates every handler on it. That is a *third* thing — coroutine activity — and it already makes
  input inert during most of the scoring pass. It drops the press: `input_was_button_pressed()`
  is a one-frame edge (`input.c:104`, `g_last_pad` vs `g_pad`), so a frame that does not dispatch
  loses it permanently.
- `hand_score_display.active` is the scoring pass (`events_score.c:76` sets it, `:1468` clears
  it). It is already the one owner of "is a hand scoring" (`ui_panel_table_dock_contents()`).
- Overlay entries are fields, not locks: `g_shop_entry_frame` (20 frames, #2551) and
  `cash_out_panel_y` (24, #2552). Neither gates input, and neither queues a press.
- While a hand scores the remaining hand keeps 53's lower band (`PANEL_HAND_Y_SCORING`); 54
  still holds the action bar it was built with. #2562 named this: "the dock keeps whichever
  occupant the screen was built with … until #2554's drop swaps it".

## Seams under test

| seam | what it catches | what it misses |
|---|---|---|
| **Lock state machine** — pure functions: `panel_lock_tick(kind)`, `panel_lock_active(kind)` | one flag leaking into the other: the scoring lock ending on frame 20, or the entry lock ending with its coroutine | the input layer |
| **Input queue** — `game_input_update()` against a scripted pad (`test_input_matrix`) | a press being dropped: press on frame N of a lock, assert the action fires on the release frame and exactly once | two-button chords (queued as a mask, replayed together) |
| **Occupant swap** — the screen tree (`ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), …)`) | the drop's endpoint: 54 must hold `UI_ID_PANEL_DOCK_HAND` while scoring and `UI_ID_PANEL_DOCK_ACTION` when choosing | the pixels (that is the golden) |
| **Drop curve** — `panel_drop_offset(frame)` | a linear or longer drop: 18 frames, ease-out, monotonic, 0 at the end | how it feels |

## Approach

### Slice 1 — the locks are state, and they are two

A small module beside the panel (`panel_lock.*`, or the lock half of `panel.c`): two independent
records.

```c
typedef enum { PANEL_LOCK_SCORING, PANEL_LOCK_ENTRY, PANEL_LOCK_KIND_COUNT } PanelLockKind;
void panel_lock_arm(PanelLockKind kind);      // entry: 20; scoring: until released
void panel_lock_release(PanelLockKind kind);
void panel_lock_tick(void);                    // one per frame, decrements the entry clock
bool panel_lock_active(PanelLockKind kind);
bool panel_input_locked(void);                 // scoring || entry
```

- **Scoring** is armed when `hand_score_display.active` goes true and released when it goes false.
  It is derived, not counted: `panel_lock_sync_scoring()` runs before input each frame.
- **Entry** is armed by the overlay entry (shop now; cash-out in #2552) and released only by its
  20-frame clock. `panel.md` §5 fixes 20; the cash-out's 24 is #2552's deviation to reconcile,
  not a number to copy here.
- `panel_lock_tick()` is called from `game_loop.c` beside the other per-frame ticks. Separate
  fields, separate release paths — a test arms both, releases one, and asserts the other is still
  active.

### Slice 2 — inert input that does not lose the press

`game_input_update()` asks `panel_input_locked()` first. While locked it does **not** dispatch;
it latches the frame's pressed edges into a mask and returns. On the first frame after the release
it replays that mask exactly once.

Two ways to replay, and the choice matters:

- a parallel `g_forced_press` mask read by `input_was_button_pressed()`, or
- **rewind the queued buttons in `g_last_pad`** for the release frame, so the held button reads
  as a fresh edge through the existing one-frame-edge rule.

The plan takes the second: it is one line at the input seam, it cannot disagree with
`input_was_button_released()`, and the existing handlers all keep reading the same predicate. The
mask is cleared after the replay frame, so a held button does not press twice.

`automated_event_run()`'s `no_input` stays as it is: it is coroutine activity, not a lock, and
conflating them is the failure §3 warns about. A test asserts a press during a coroutine is still
lost (current behaviour, out of scope) while a press during an **entry lock** is actioned.

### Slice 3 — focus keeps its position, and draws unfocused

While locked, `ui_draw_focus_pass()` must not draw a focused node, and `g_focused_node` must not
move. `highlighted_item` is untouched (it is the position), the focus pass is skipped (it is the
affordance). One predicate: `panel_input_locked()` in the draw path, not a second flag.

### Slice 4 — the drop

At the play boundary the remaining hand moves from 53's band into 54 over **18 frames**, ease-out.
One pure function, one clock, like `shop_overlay_entry_offset()`:

```c
float panel_drop_offset(int frame);   // table band at 0, dock band at 18, 0 after (and for < 0)
```

- The clock starts when `hand_score_display.active` goes true, ticks in `game_loop.c`, and parks
  past 18.
- The hand's layout (`hand_layout_hand_area_for_stage`, `game_update_ingame_hand()`) uses the
  offset for the remaining hand's y while the drop is live; the played cards keep the scored row.
- The dock's occupant swaps to `UI_ID_PANEL_DOCK_HAND` for the duration and back to the action bar
  when choosing resumes — the swap `#2562` deferred. The occupancy rule (54 never two) is the
  existing `panel_region_occupant_count` check.
- Reduced motion parks the clock immediately (`g_settings.reduced_motion`), the same rule the shop
  and cash-out entries already use.

### Slice 5 — acceptance and goldens

`panel.md` §6.4's checks in the suite: input inert during scoring and during a 20-frame entry; a
press during entry actioned after; the drop 18 frames ease-out. Goldens that move by construction:
`ingame` (the drop's endpoint is a staying frame — the capture is at frame 120, after it) and any
sequence golden that crosses a play. Re-record in a goldens-only commit.

## The judgement calls

- **The lock lives with the panel, not with input.** The lifetimes are the panel's contract
  (`panel.md` §3); the input layer only asks. The alternative — a countdown in `game_input.c` —
  makes the shop's entry clock and the scoring pass two owners of one word.
- **The queue is a mask, not one button.** A chord pressed during an entry is one press with two
  buttons; replaying only the last would silently drop one.
- **`no_input` is not a lock.** It already covers most of scoring by accident. Leaving it in place
  keeps this ticket's diff about the two named locks instead of rewriting the coroutine gate.
- **The drop ends in the dock, not in a swap of data.** The hand array does not move; what moves is
  where the remaining hand is drawn and which occupant the dock holds.

## Verification

- `make -C tests/unit run` — the new lock/queue/drop suites plus the input matrix and the panel,
  ingame and blind suites.
- `make edit-gate` after each slice; `make landing-gate` once on the final tree.
- Goldens: `ingame` and the sequences that cross a play; named in the change record.

## Out of scope

- **#2552** (the cash-out overlay): it arms the entry lock here, and owns its 24-vs-20 question.
- **#2555**: the harness that proves the five acceptance checks end to end; this ticket implements
  the four it owns and leaves the fifth to that ticket.
- The coroutine gate (`automated_event_run` → `no_input`) and its press-loss behaviour.

## See Also

- [[docs/design/specs/panel|Panel build contract]] · [[docs/design/specs/ingame|In-game]] ·
  [[docs/plans/2550-2553-owned-row-deck-blind-select|The regions these locks sit over]]

## Outcome (2026-10-26)

Slices 1–4 landed on `feat/2554-locks-and-drop`; slice 5's suite half is in
`tests/unit/test_panel.c` and its golden half is blocked (no licensed archive on this machine).

Two additions the plan did not name, both forced by the code it had to cross:

- **`panel_drop_hand_y()`** — the plan gave `panel_drop_offset()` alone, but the offset only makes
  a band if something owns "which band the hand is in". `game_get_hand_y()` is that owner (the
  arrange path and the per-frame update both read it), so the panel answers the y and the caller
  keeps its own band when the answer is `-1`.
- **`panel_drop_travelling()`** — a node's draw hook runs inside its PARENT region's scissor, and
  the hand crosses the 4 px gap between 53 (ends 198) and 54 (starts 202). The travelling frames are
  therefore drawn from `game_draw_ingame()` with the panel's rect; the landed hand is 54's occupant.

The dock swap is non-destructive: `ingame.c` parents the real rail buttons into
`UI_ID_PANEL_DOCK_ACTION` and clears its hook, so the outgoing bar is hidden, never destroyed.
