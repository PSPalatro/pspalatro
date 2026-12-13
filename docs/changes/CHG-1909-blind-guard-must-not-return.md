# CHG-1909-blind-guard-must-not-return

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

#1819 (PR #1902, `91a715e6`) added a guard so CROSS can only start the *current*
blind. It was written as a bare `return`:

```c
if (g_game_state.ui_anim.highlighted_item != g_game_state.run.blind) {
    g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    return;
}
```

That `return` exits `game_input_update_blind()` entirely, not just the CROSS
branch. Every handler after it is skipped for that frame:

- `INPUT_BUTTON_DOWN` zone navigation (`input_game.c:430+`)
- `INPUT_BUTTON_UP` zone navigation
- `INPUT_BUTTON_LEFT` / `RIGHT`

`src/input/input_game.c` never calls `input_clear` — the per-frame drain happens
in the caller — so the early return also skips whatever the caller does after
this function hands back.

## Impact

A refused blind selection discards the rest of that frame's input rather than
costing exactly one selection. The player sees the highlight snap back and the
rest of the press do nothing.

Reachability: PSP-208 closed the navigation path that could leave
`highlighted_item` on a different blind, so the guard should not fire in normal
play. That is the problem, not the mitigation — the failure mode of an unreached
branch whose only job is to refuse something is unbounded input loss, and
`highlighted_item` is a plain field other code writes.

## Fix

Scope the guard: re-assert the current blind, play a HIGHLIGHT cue so the
correction is visible, and fall through. The `SELECT_BLIND` push moves into the
`else`.

## The test harness could not express the failure

The obvious test — hold CROSS and DOWN in one frame and assert DOWN still
navigates — **passed with the `return` still in place.** The mutant control
caught it, and the cause was the shared stub:

```c
/* tests/unit/test_stubs.c:249-255 */
__attribute__((weak)) bool input_was_button_pressed(unsigned int button)
{
    if (g_test_button_pressed && g_test_button_value == button) {
        g_test_button_pressed = false;   /* consume the press */
        return true;
    }
```

It matches with `==`, not a bitmask, and consumes the whole press. So whichever
handler is asked first wins, and every later `input_was_button_pressed()` in the
same frame sees nothing. One frame could only ever exercise one button — the
multi-button case was not expressible, and the suite's own `press_button()` had
the same single-value limit (calling it twice left only the second button live).

`test_input_matrix` now carries a strong override that matches on a **bitmask**
and consumes only the bit that matched, which is how the real edge detector in
`src/input.c` behaves (`g_pad` vs `g_last_pad`). Existing single-press callers
are unaffected: one set bit still matches one query.

## Verification

- `test_blind_select_only_starts_current_blind` now asserts, with the mask stub:
  - CROSS on the current blind starts it;
  - CROSS with a stale highlight starts nothing and re-asserts the current index;
  - **CROSS+DOWN in one frame: the refusal starts nothing AND DOWN still moves
    focus to the skip zone.**
- **Mutant control**: reinstating the bare `return` aborts (RC=134) on
  `input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP` — the assertion that
  names the swallowed navigation. The first attempt at this test did *not* catch
  it; the harness fix above is what made the control real.
- Full unit suite: EXIT=0, zero assertion failures (24 passes in this suite).
- `make EBOOT.PBP`: clean.

## Not the cause of the reported "everything crashes"

Recorded so this is not conflated. The log at
`~/.config/ppsspp/PSP/GAME/PSPalatro/debug_v3211_1d1a16e1.log` is from build
`v3211_1d1a16e1` — commit `1d1a16e1` ("fix(items): refuse a spent pack item"),
which is on `main` and is **not** the #1819 build (based on `64032c99`). That log
contains zero crash markers and ends cleanly mid-frame-loop. The crash report
remains unexplained and needs the player to name the binary and its log path.
