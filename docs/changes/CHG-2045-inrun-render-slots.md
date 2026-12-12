# CHG-2045-inrun-render-slots

**The last 4 in-run substages get render slots — two of which turned out to already have one**

**Issue:** #2045 (third and final slice of #2022) · **Status:** arms + test coverage delivered, **no frames captured** · **Date:** 2026-10-02

## What was wrong

Four in-run substages had no `RENDER_TEST_SCREEN` entry, so a regression on any of them shipped green. Before writing arms, the first job was to check which of the four genuinely lacked one — and **two did not**.

| substage | status found | evidence |
|---|---|---|
| `GAME_SUBSTAGE_BLINDS_DEFAULT` | **already covered** | committed `blinds:1` golden; falls through to `game_go_to_stage(1, 0)` = stage BLINDS + substage 0 |
| `GAME_SUBSTAGE_MENU_RUN_SETUP` | **already covered** | committed `run_setup:5` golden; explicit arm calling `ui_menu_enter_run_setup()` |
| `GAME_SUBSTAGE_DECK_INFO` | **genuinely missing** | substage 10 of INGAME — no stage number reaches it |
| `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS` | **genuinely missing** | substage 4 of MENU — no stage number reaches it |

`BLINDS_DEFAULT` is armed **by coincidence**: the slot number, the stage number and the substage value are all `1`/`0`, so the table's own fall-through lands on it. That is coverage, but it is coverage by accident, and a renumber would end it silently. The suite now pins the coincidence as a relationship rather than leaving it as folklore.

Adding arms for the two already-covered substages would have produced duplicate slots rendering the same two screens — the coverage half of the same trap this suite exists to catch.

## What changed

**`src/main.c`** — two new preset arms, `RENDER_TEST_SCREEN == 17` (`deck_info`) and `== 18` (`transition`).

Both are the **real player route**, not synthetic:

- **Slot 17 (DECK_INFO)** follows the L-press handler at `input_game.c:171-177`: settle into ingame with a dealt hand, then `game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO)`. It must go through `game_go_to_stage` rather than assign the substage, because that call is also what runs `game_draw_offscreen_deck_info()` on entry (`game_state.c:713-718`) — the pass that fills the rank/suit counts the visible panel draws. A bare substage assignment would dump an empty panel. The deal is pumped rather than assumed, and the card cursor is pinned to `-1/-1` (the builder's own "nothing highlighted", `game_state.c:716`) so the frame shows the deck view and not the card detail pane, which is a different screen.
- **Slot 18 (MENU_TRANSITION_TO_BLINDS)** follows the START press in run setup (`ui_run_setup.c:779-784`): reset the run, set the substage, zero `splash_ticks`. This one needed a **per-frame hold** as well, and that is `#2042`'s `endgame_panel_y` trap in a different guise. `game_input_update_menu()` advances `splash_ticks` every frame and calls `game_start_run()` the moment it passes 55 (`input_menu.c:869-880`), so the substage is **gone** long before a frame-120 dump — the frame would show the run already started, a real screen, the wrong one, hashing consistently. The arm sets the counter into the deal, and a new `#elif RENDER_TEST_SCREEN == 18` in the frame loop re-pins it to 54 each frame, the same shape as slot 8's run-info hold.

**`tests/unit/test_render_slots.c`** — extended from 4 rows to 8, and the two search loops were rewritten. New: `test_the_two_already_covered_substages_stay_covered()`, which pins the slot-1 coincidence and asserts the two newly-armed substages are non-zero (which is *why* they needed arms), and a `via_fallthrough` flag so a fall-through-armed slot is asserted to have **no** explicit arm.

## What the strengthened test changed, and why

The first mutation pass produced **three survivors, and every one was a real weakness in the check, not a stubborn mutation.** All three are fixed:

1. **The arms are mostly comment, and each names its substage enum in that prose.** A plain `strstr()` over `src/main.c` was satisfied by the *comment* — so an arm that mentioned the right enum while warping somewhere else passed. That is precisely the wrong-screen case the suite exists to catch. The search now runs over a **comment-stripped** copy.
2. **An unanchored `"== 18"` also matches `"== 118"`**, so deleting an arm could still pass. Directive lines are now matched whole, with the number bounded on both sides.
3. **`src/main.c` carries the same screen number twice** — the preset arm *and* a per-frame hold in the render loop (slot 8's, and slot 18's new one). The search accepted the hold, so a deleted preset arm passed on the strength of a hold that warps nowhere. The scan is now bounded to the preset region, ending at `int _autoexit_frames`.

Two further defects were found and fixed while getting there:

- **Slot 5's arm never names its enum** — it calls `ui_menu_enter_run_setup()`, deliberately, because that call also does the run reset the screen reads. Demanding the enum would have forced a worse arm, so the table row now carries an `arm_token` for arms of that shape.
- **A Bus error, not a test failure.** `src/main.c` grew past the suite's 64K read buffer when these two arms landed; `fread()` truncated silently and the arm scan walked off the end. Raised to 256K with an explicit truncation check, and `strip_comments()` was rewritten with every write bounds-checked (its first version advanced the output cursor by two for a `/*` or `*/` pair and could write one byte past the end).

## Proof each test bites

Eight mutations, each applied, rebuilt from scratch, and run. `main.c` and `game_types.h` restored byte-for-byte afterwards (`cmp`-verified).

| # | Mutation | Result |
|---|---|---|
| M1 | slot 17's arm header renamed (arm deleted) | FAIL — caught |
| M2 | slot 18's arm header renamed (arm deleted) | FAIL — caught |
| M3 | slot 17 warps to `INGAME_WON_END` instead of `DECK_INFO` | FAIL — caught |
| M4 | slot 18 warps to `MENU_SETTINGS` instead of the transition | FAIL — caught |
| M5 | `BLINDS_DEFAULT` renumbered `0 → 3` | FAIL — caught |
| M6 | `DECK_INFO` renumbered `10 → 0` | FAIL — caught |
| M7 | `GAME_STAGE_BLINDS` renumbered `1 → 7` | FAIL — caught |
| M8 | an explicit arm added for slot 1 while the table says fall-through | FAIL — caught |

**8 of 8 caught, zero survivors.** `RESTORE: main.c and game_types.h byte-identical to original`.

M5 initially reported as a survivor and that was **my harness, not the test**: the script called `make` without removing the binary, `make` skipped the link, and the suite ran the previous build. Fixed by `rm -f` before every rebuild, and the table above is from the corrected run.

## Unverified — and the most important line in this record

**No frames were captured, and no `sha256` was written to `golden.json`.**

A runtime *was* available (PPSSPP SDL via `/opt/homebrew/bin/ppsspp`, licensed data present), and both slots were captured. **Both captures are a black frame** — 9 distinct pixel values out of 130,560, against 16,126 for the committed `menu` golden and 1,145 for #2042's own slot 13. Both raws and their PNGs were deleted and `golden.json` restored rather than committed: a blank frame with a real hash is exactly the unarmed-slot trap wearing a better disguise, and `pre-merge-check.sh` does not inspect rendered frames, so a green gate would have said nothing about it.

So the two arms are **unproven at the pixel level**. They are proven to compile, to land on the right substage by source inspection, and to be arming-proof against eight mutations — but not proven to draw the right screen. The likely cause is a missing draw precondition rather than a broken route (the substage/layer wiring is correct on inspection, and the frame logs show 353 quads and 53,760 blended pixels per frame, i.e. the draw path *runs*). Diagnosing that is the first piece of follow-up work.

Also unpinned: nothing for `BLINDS_DEFAULT` / `MENU_RUN_SETUP` beyond what the committed `blinds:1` and `run_setup:5` goldens already cover, and no coverage of DECK_INFO's card-highlighted variant (the detail pane), which is a distinct screen from the one slot 17 targets.
