---
type: change
status: archived
area: project
tags: [chg, runinfo,panel]
created: |
---

# CHG-1650-runinfo-panel

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1650 |

## Context

Run info (SELECT, from the shop, blinds or a round) drew the standard sub-page chrome — white rounded
border, dark fill — with **no content at all**: no `Poker Hands` title, no Ante/Round/Money summary,
no column header, no hand rows, no Back button.

The screen is a layer over the stage that opened it (`GAME_SUBSTAGE_RUN_INFO` → `LAYER_RUN_INFO`), and
it was the last of #1334's layer screens to get a golden witness — which is how the defect survived:
nothing rendered it in a gate, so nothing compared it to anything.

Found while verifying #1630 (the layer-screen router, #1649). Pre-existing on `main`: the driven frame
is byte-identical between `main` and #1630's branch, so that change neither caused nor fixed it, and
the finding was carded separately rather than folded into a frame-neutral PR.

**Cause, static.** `ui_build_run_info()` (`src/screen/runinfo.c`) creates
`g_runinfo_root = ui_create_subpage_root()` and a `modal = ui_create_subpage_panel(300, 240)` that
every content node is added to (`ui_add_child(modal, title)`, …) — but never attaches `modal` to the
root. The whole content subtree therefore hangs off a node no tree reaches;
`ui_create_subpage_draw(g_runinfo_root)` finds no panel node (`ui_tree_find_panel()`) and falls back to
its own 440×250 procedural panel. `ui_build_high_scores()` (`src/ui/ui_high_scores.c:116`) does exactly
this on the line after its own panel call, which is the shape run info was missing.
`git log -S "ui_add_child(g_runinfo_root, modal)" -- src/screen/runinfo.c` shows the string existed
and was removed in commits older than #1334.

## Approach

Three parts: the one-line fix, a host-side assertion that fails without it, and the golden the layer
screens did not have.

### The line

`ui_add_child(g_runinfo_root, modal);` after the panel is created, with the invariant written down
where the next reader will look.

### The assertion (`tests/unit/test_subpage_chrome.c`)

That suite already textually includes shipping builders (`ui_common.c`, `screen/pause.c`) and asserts
on the trees they produce, which is the only place on the host that can see this: the router test
stubs every builder, so it observes lifecycle and cannot observe contents.

`test_run_info_panel_attached()` builds run info for real and asserts both halves of the defect is
gone — `ui_tree_find_panel(g_runinfo_root)` resolves and is the screen's own 300×240 (not the 440×250
fallback), and a walk of the root reaches the title, both summary labels, the five column headers,
`VISIBLE_HAND_ROWS × 5` row labels and the Back button.

`screen/runinfo.c` is added to that target's prerequisites in `tests/unit/Makefile`: it is included
textually and not compiled, so without the prerequisite editing it left a stale binary and the suite
kept passing against the old code (the trap #1490 recorded for the same target).

### The golden (`RENDER_TEST_SCREEN = 8`)

Run info had no selector, so `8` is a new `src/main.c` branch plus `runinfo:8` in
`GOLDEN_ALL_SCREENS`.

The warp is **two steps**, because run info's entry is a same-stage sub_stage change, not a stage:
`game_input_run_info_trigger` and the blind screen's SELECT handler both call
`game_go_to_stage(stage, GAME_SUBSTAGE_RUN_INFO)` with whatever stage is current. So the branch enters
the shop first (`game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)` — screen 3's call, so
`game_start_shop()` runs and the shop is the one a player reaches), and the layer opens in the frame
loop once that shop is current and the stage fade has finished:

```c
if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
    g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN &&
    !g_game_state.ui_anim.transition_active)
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_RUN_INFO);
```

Waiting on the state rather than on a frame number keeps the capture independent of how fast the
emulator runs the loop, and the condition is false again the frame after the call (the sub_stage is no
longer `SHOP_MAIN`). Assigning `sub_stage` at the warp instead would have applied it inside
`game_switch_stage()` and pinned the panel over an uninitialized shop.

`runinfo`'s `sources` list is its own module plus the `shop` row's list: the layer's backdrop is drawn
over the shop's *background*, and `game_draw_shop()` draws the shop's own content only for
`GAME_SUBSTAGE_SHOP_MAIN` (`src/screen/shop.c:196`) — so the frame is the stage's background plus the
panel, and the shop's draw code is what moves it.

## Tasks

- [x] Restore the panel link in `ui_build_run_info()`
- [x] Host-side assertion in `test_subpage_chrome.c` (+ the Makefile prerequisite)
- [x] `RENDER_TEST_SCREEN = 8` warp branch, `GOLDEN_SCREENS` entry, `golden.json` record, README row
- [x] Record and verify the golden in a worktree with a runtime
- [x] Drive run info through the shop's SELECT handler and compare with the golden

## Verification

**The assertion has teeth.** Two mutants, each in a clean build (`make -C tests/unit clean` first):

| Mutation | Result |
|---|---|
| `ui_add_child(g_runinfo_root, modal);` deleted | aborts (exit 134) — `ui_tree_find_panel()` is NULL, the panel is unreachable |
| `ui_add_child(modal, title);` deleted | aborts (exit 134) — the walk reaches the panel and does not find the title |
| restored | all 9 checks pass, panel resolves to 300×243 at (90,16) |

**The golden.** Recorded and verified in this worktree (a deployed runtime is required; CI has none):
`runinfo_frame_120.{raw,png}` + `golden.json` (sha256 `67e72c2615f5c2f3…`, anchor `v0.14.2-1010-ge3a364bc`).
The second capture — the verification the update script performs — reports `GOLDEN PASS [runinfo]`,
`mean_abs_channel_diff 0.0`, and `check_distinct.py` finds 10 screens / 10 distinct frames.

The `runinfo` frame and the shop's differ by construction: the drawn panel's near-white bbox is
**x 90..389, y 16..258** — run info's own 300×243 — where the pre-fix frame's is
**x 20..459, y 11..260**, the 440×250 fallback. That bbox is the whole defect in one measurement.

**The driven path.** The shop's SELECT handler was driven with `PSP_LATRO_QA_INPUT=1` +
`RENDER_TEST_SCREEN=3` and `qa_script.txt` = `IDLE 40 / SELECT 1 / IDLE 80`;
`qa_markers.log` shows `[QA_STAGE] stage=3 (SHOP) sub_stage=11 layer=6 prev_stage=3`, i.e. the real
transition and not a hand-set substage. **That frame is byte-identical to the warp golden** — 0 of
130,560 pixels differ (`cmp` clean), which is what makes the warp an honest witness for the screen the
player reaches.

The card's two-press script (`IDLE 40 / SELECT 1 / IDLE 6 / SELECT 1 / IDLE 80`) opens the same screen
(markers identical) and differs from the golden by 70 of 130,560 pixels (0.05%) — a 26×7 red glyph
cluster at x 400..425, y 4..10 that the second SELECT adds. Reported rather than explained: nothing in
this change draws there, and the one-press drive and the warp agree byte for byte without it.

Against #1630's pre-fix capture of the same screen (`<local>/tmp/runinfo_cap.png`, driven the same way on
`main`) the fixed frame moves 83.94% of pixels, with the bbox change above.

**Gates** run on this branch: `make test` (all suites), `make check-dev-build`, and the
doc/CHG corpus gates.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The panel's declared height is 240 and the laid-out box comes out 243: the vbox grows to its content
  (the ten 12-px rows plus margins do not fit in 240). The drawn frame is the 300×243 measured above.
  That is a pre-existing layout fact of the screen, not something this change introduces — recorded
  because the assertion's `>= 240` is what documents it.
- `make golden-update` could not be used as-is from this session: its BUSY probe
  (`pgrep -f '…|[g]olden-update'`) matches the session's own shell command line and refuses to run. The
  two steps it performs internally (`make golden-record`, then `make golden-test` against the anchor it
  just wrote) were run directly — same build, same comparison, same verdict.
- The layer screen had no golden witness for the same reason it had no selector: nothing pinned it.
  Only the shop path is pinned here; a blinds/ingame run-info golden would be more coverage, not
  different coverage of this line.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
