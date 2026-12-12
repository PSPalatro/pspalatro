---
type: change
status: archived
area: project
tags: [chg, settings,backdrop]
created: |
---

# CHG-1490-settings-backdrop

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

Item 2 of #1453 ("the other substages still draw over the menu chrome"). Item 1 — the dead fills on
`rs_deck_area`, `rs_stake_area` and the cashout backdrop — landed as PR #1463, which left item 2 as a lane
of its own because each substage needs its own golden before the result is verifiable.

Settings is the first of those substages, and what it does is worse than the ~2 px sliver #1453 describes.
`src/ui/ui_settings.c` declares the backdrop twice — in `ui_build_settings()` and in the legacy build
inside `ui_settings_draw()` — as:

```c
struct UINode *bd = ui_create(UI_LABEL);
bd->expand_w = true;
bd->expand_h = true;
bd->color = OVERLAY_BACKDROP_COLOR;
bd->layer = OVERLAY_LAYER_BACKDROP;
```

`ui_create()` never touches `no_fill`, so it holds the pool's zeroed default (false), and `ui_draw_leaf()`'s
`UI_LABEL` branch paints text and nothing else. The node therefore declares a full-screen fill it cannot
paint **and** satisfies `ui_tree_has_backdrop()` (`layer == OVERLAY_LAYER_BACKDROP && !no_fill &&
color != 0`), which is what makes `ui_create_subpage_draw()` skip its shared full-screen dim (M1, "no
double draw"). The dim was suppressed by a node that paints nothing, so nothing behind the 320×189 panel
was dimmed at all.

Measured on the pre-fix source, before any change to this file: **69,499 of the 70,080 pixels outside the
panel rect (99.17%) were byte-identical to `menu_frame_120.raw`**. The screen had no dim, not a thin one.

A sweep of every node assigned `layer = OVERLAY_LAYER_BACKDROP` in `src/` found nine sites, eight already
`ui_hbox(...)` (`ui_overlay_builder()`, `ui_overlay_common_backdrop()`, options, collection, profile,
language, stats, cashout). The two in `ui_settings.c` were the last `UI_LABEL` pair, so this closes the
class rather than fixing one node.

## Approach

- `src/ui/ui_settings.c` — both backdrop nodes become `ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0)`, the type
  `ui_overlay_builder()` and `ui_overlay_common_backdrop()` already use for this job. Declared colour,
  layer and expand flags are unchanged; only the type moves the node onto a path that can fill.
- The screen stays **modal**. `menu_substage_replaces_menu()`'s docstring records that options, collection,
  profile, language and settings keep the menu behind them *by design* and dim it with their own backdrop,
  so the intent here is a dim — the fix makes the declared dim real instead of moving settings into the
  "replaces the menu" set.
- `src/main.c` — new `RENDER_TEST_SCREEN == 6` branch entering settings the way the menu button does
  (`GAME_SUBSTAGE_MENU_SETTINGS`, `highlighted_item = 0`, focus dropped). Without it the substage has no
  capture path, which is why item 2 had no golden; `Makefile` gains `settings:6` in `GOLDEN_SCREENS` and
  the numbering comment is extended.
- `tests/unit/test_settings_components.c` — `test_backdrop_is_painted`: asserts the screen still declares a
  backdrop, that the node `ui_tree_has_backdrop()` keys on can paint a fill, and audits the whole tree for
  nodes matching that predicate with an unpaintable type. `settings_type_can_paint_fill()` mirrors the
  run-setup invariant (#1453) because the settings tree is built imperatively and the `run_setup_def` loop
  cannot see it.
- `tests/unit/Makefile` — `ui_common.c` and `ui_settings.c` added as **prerequisites** (not compile
  inputs) of the settings suite. The test `#include`s both textually, so without them an edit to either
  left a stale binary and the suite kept passing against the old code — which is exactly how this defect
  survived a green `make test`. Verified: `touch src/ui/ui_settings.c` now rebuilds the suite.

Deliberately **not** done:

- **The wells' geometry call stays on #1453.** That record flags two visible consequences of painting the
  deck/stake wells (the pagination dot row straddling the well edge, the stake badge hanging below it) and
  the one-word alternative (`no_fill = true`); neither is mine to decide, and nothing here touches it.
- **The cashout golden stays unverified** for the reason recorded in CHG-1453: reaching that substage in
  the harness needs a win, and `RENDER_TEST_SCREEN` has no branch for it.
- **The other modal substages are not re-goldened.** Settings was the one with a *defect*; options,
  collection, profile, language and stats already declare an `ui_hbox` backdrop, so their dims are real and
  their goldens are a separate, non-bug piece of work.

## Tasks

- [x] Both settings backdrop nodes moved onto a type that can paint a fill
- [x] `RENDER_TEST_SCREEN=6` branch + `settings:6` in `GOLDEN_SCREENS`
- [x] Backdrop invariant for the imperative settings tree, with teeth
- [x] Before/after frames measured pixel-by-pixel
- [x] Settings golden captured; the other six frames unchanged
- [x] `tests/unit/Makefile` dependency so the suite cannot go stale again

## Verification

- [x] Build passes — clean PSP build, 0 error lines; each golden screen rebuilds `EBOOT.PBP` from source
- [x] Host tests — `test_settings_components` RC 0, `test_backdrop_is_painted ... OK`, all suites passed
      (`make test`)
- [x] Teeth (`make test` on the pre-fix source) — `test_backdrop_is_painted` aborts rc 134 at the
      `settings_type_can_paint_fill(bd->type)` assertion
- [x] Before/after, 480×272×4 raw frames — settings sha256 `5035c6226795…` → `69160eaeb5a1…`;
      **outside the panel 70,080/70,080 pixels changed** (0.00% identical to the menu frame, against
      99.17% before), **inside the panel 60,480/60,480 byte-identical**, so the change is confined exactly
      to the surround
- [x] The dim now matches a working reference exactly: px (5,5) `#A93933` (menu) → `#4F1A18`, which is the
      same value `run_setup_frame_120.raw` reads at (5,5) — settings' surround and run setup's are now
      byte-equal where both dim a menu behind them
- [x] Frame is distinct from the other six screens (`check_distinct.py`)
- [x] `make golden-test` — every screen captures and compares green: `menu`, `blinds`, `ingame`, `shop`
      and `run_setup` in one pass each, `title` inside a batch, and `settings` in its own run after
      `rm -rf build/golden-home` (`PASS [settings:6]`, exit 0)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- `golden.json` is rewritten by the capture in its own serialisation; one `clang-format -i` afterwards is
  what keeps the diff to the changed provenance values (CHG-1453).
- The capture needs `Balatro.exe` inside `--runtime`, and a fresh worktree has none —
  `Balatro V0.11/game.love` is gitignored and the runtime dir is created by `make deploy` (which does not
  copy the archive either). Copied from an existing deploy dir in `~/.config/ppsspp/PSP/GAME/`.
- A batch that dies mid-set is the shared `build/golden-home`, not the screen it died on: `make
  golden-test` reuses one home across every boot, so state accumulates and a screen that captures fine
  alone fails with `HARNESS FAIL: emulator exited before frame dump was produced` beside a `can't write
  ini 'build/golden-home/.../ppsspp.ini'`. Seen on this box while sibling worktrees ran their own PPSSPP
  golden runs as well. `rm -rf build/golden-home` for a new screen's first capture, and re-run the screen
  alone as the discriminator — it is not evidence about the frame (`psp-latro-tests` records the same
  signature). The pre-flight `golden provenance OK [...]` line is a self-check on the committed golden,
  printed before the emulator starts; it is not the compare result.
- `RENDER_TEST_SCREEN` is no longer contiguous: this branch takes 6, and the credits lane (#1489) is taking
  10. The numbering comment in `src/main.c` is the list of record.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
