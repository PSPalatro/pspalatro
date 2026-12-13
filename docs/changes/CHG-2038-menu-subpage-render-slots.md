# CHG-2038-menu-subpage-render-slots

**Nine menu sub-pages get render slots — and, with a runtime, nine goldens**

**Issue:** #2038 (the menu half of #2022) · **Status:** complete · **Date:** 2026-10-02

## What was wrong

Nine menu substages had no `RENDER_TEST_SCREEN` entry in `src/main.c`, so none had a
golden, and a regression on any of them shipped as a fully green gate. #2022's accounting
put the surface at 27 substages; these nine are the menu half, independent of the in-run
substages the other slices took.

| substage | slot | what the player sees |
|---|---|---|
| `GAME_SUBSTAGE_MENU_STATS` | 19 | the run-statistics panel |
| `GAME_SUBSTAGE_MENU_COLLECTION` | 20 | the collection category view |
| `GAME_SUBSTAGE_MENU_COLLECTION_LIST` | 21 | one joker/voucher/tarot group |
| `GAME_SUBSTAGE_MENU_COLLECTION_DETAIL` | 22 | a single entry's detail view |
| `GAME_SUBSTAGE_MENU_CHALLENGES` | 23 | the challenge list |
| `GAME_SUBSTAGE_MENU_PROFILE` | 24 | the profile screen |
| `GAME_SUBSTAGE_MENU_OPTIONS` | 25 | game options |
| `GAME_SUBSTAGE_MENU_LANGUAGE` | 26 | language selection |
| `GAME_SUBSTAGE_MENU_HIGH_SCORES` | 27 | the high-score table |

## What changed

`src/main.c` — nine preset arms, slots 19–27, each placed before the
`#elif RENDER_TEST_SCREEN > 0` fall-through.

**Every arm is the real player route, not a synthetic substage assignment.** The player
entry points (`menu_on_options`, `options_on_stats`, `menu_on_collection`,
`menu_on_profile`, `menu_on_language`) are all `static` in `src/ui/ui_menu.c`, so from
`main.c` each arm reproduces that handler's body using the exported primitives
(`ui_screen_invalidate`, `ui_hide_overlay`, `ui_show_overlay`, `ui_update_collection`).
That is the same shape #1490 established for slot 6, and it matters: an arm that only
assigned `sub_stage` would skip the overlay setup and invalidate calls that are part of
what the player sees.

Four details the arms reproduce because skipping them yields a plausible wrong frame:

- **`MENU_STATS`** invalidates `UI_SCREEN_OPTIONS` and hides the overlay first
  (`ui_menu.c:62-71`). Skipping the invalidate leaves the options panel alive underneath.
- **`MENU_COLLECTION`** calls `ui_update_collection()` for an immediate build so frame 1
  has content — guarded out under `HOST_TEST` in the original. Without it the overlay
  builds on the next update and the dump catches it empty.
- **`MENU_COLLECTION_DETAIL`** sets `collection.selected_item`. The CROSS press sets it
  from the grid highlight (`input_menu.c:318-321`); left at 0 the detail pane draws a
  blank entry — a different screen that still hashes consistently.
- **`MENU_CHALLENGES`** pins `setup.active_tab = 2`, because the run-setup screen reads
  the tab and the route comes from the Challenges tab.

`MENU_COLLECTION_LIST` and `_DETAIL` follow the sequence `src/mem_measure.c:150-157`
walks, which is the canonical way in — those two substages are drawn by
`game_draw_collection()` branching on `sub_stage`, so the overlay must already be up.

## What is pinned

A golden for each of the nine, captured with a real runtime
(`/opt/homebrew/bin/ppsspp` + the provisioned `Balatro.exe`), through
`tests/integration/ppsspp_headless_smoke.sh --update-golden`, which wrote the `.raw`, the
`.png` preview and a `sha256` into `golden.json`. **No sha256 was hand-written.**

Each capture was checked for the failure mode #2045 hit: a frame can hash stably and
still be blank. Slot 19 came back with 2,142 distinct pixel values against the committed
`menu` golden's 16,126, and inspection confirms the STATISTICS panel with its Core/Other
Stats tabs — the right screen, not a plausible neighbour.

`pre-merge-check.sh` does not read frames, so the capture is the evidence and the gate is
not.

## The gate caught two omissions the capture alone would not have

Both were found by `tests/unit/check_golden_fixtures.py`, and both would have shipped a
green gate with the screens still unprotected:

1. **The records declared no `sources`.** Check 8 fails a record without them: with no
   source list, commits since the anchor cannot be attributed to the code that draws the
   screen, so nothing would ever report it going stale. Each record now lists the files
   that actually draw that substage — measured by grepping the substage name across
   `src/`, not guessed. A blanket list would have been worse than none: it would attribute
   unrelated changes to a screen and report it stale for the wrong reason.
2. **The screens were not in `GOLDEN_ALL_SCREENS`.** A golden nothing sweeps is never
   compared, so it cannot go stale visibly — the same "recorded but unverified" state
   #2060 tracks. All nine are now in the sweep list, which is what turns these captures
   into actual protection.

`check_golden_fixtures.py` now reports clean, including the anchor and source-drift
judgements for the nine new records.

## Note on the naming trap

`docs/project/REFERENCES.md` maps these nine to `G_SCREEN_*` builder names and the mapping
is wrong; `src/ui/ui_screen.c` is table-driven, so `ui_screen_get()` resolves each screen
by table entry and a search for `= UI_SCREEN_*` returns nothing while all nine are live.
Per the issue's warning, no time was spent looking for assignment statements that do not
exist by design: each arm was written from the player's route in `ui_menu.c` /
`input_menu.c`, which is where the behaviour actually lives.

## What remains unpinned

Nothing in this issue's scope. The one thing worth flagging for whoever reads
`golden.json` next: `MENU_COLLECTION_LIST`/`_DETAIL` depend on collection state that a
real profile would have populated — a fresh profile draws an empty grid, which is a true
screen but a less informative one. Populating it needs save data this rig does not have.

**Corrected 2026-10-03 (#2147).** This section previously claimed that "these nine
`game_build` labels are recorded from the commit that produced the bytes". **They were
not.** All nine carried `v0.14.2-1487-g981e58ba`, a build whose tree predates the
`src/main.c` routing this very commit added to draw them, so for five of the nine
(`challenges`, `high_scores`, `options`, `profile`, `stats`) the named build *could not*
have produced the pixels beside it — check 8 (#1997) failed on `github/main` because of
it, and `check_golden_fixtures.py` exited 1 for every agent that touched the tree.

Those five are now anchored at `8821d8e3`, which both contains the drawing code and wrote
the bytes, so no runtime was needed to justify the correction and no frame was re-recorded.
The other four (`collection`, `collection_list`, `collection_detail`, `language`) were
already honest — nothing drawing them changed in the window — and were left alone.

The lesson worth carrying: the claim was about *provenance*, which is precisely the thing
`git log` on `golden.json` cannot answer, and the sha256 check passes independently of the
label. A stale label yields a frame that is byte-identical to its record and still wrong.
