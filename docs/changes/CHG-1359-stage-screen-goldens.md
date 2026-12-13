---
type: change
status: archived
area: ui
tags: [chg, stage,screen,goldens]
created: |
---

# CHG-1359-stage-screen-goldens

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |

## Context

The visual gate is the only thing that catches a rendering regression on this port without a
human looking at the screen, and it verified only two screens: `menu:0` and `title:4`. The
Makefile said so and said why:

    GOLDEN_SCREENS ?= menu:0 title:4
    # GOLDEN_SCREENS=menu:0 title:4 blinds:1 ingame:2 shop:3   # once the stall is fixed

Entering a stage under the render-test boot stalled mid-entry (`#1344`): the frame counter
stopped and no dump was ever written, so enabling the stage screens would have made
`make golden-test` fail to run at all rather than fail to match. `#1350/#1357` removed that
wedge — an unresolvable `runtime_png` (`ShopSignAnimation`) was fatal to the frame instead of
a logged miss.

That precondition is now met, and it is measurable: on the fixed build the blinds warp runs
the full 200-frame loop and writes the frame-120 dump — canonical harness, `harness exit: 0`,
`frame_base.raw` 522,240 bytes, clean shutdown — where the same recipe on the unfixed build
reported `HARNESS FAIL: emulator exited before frame dump was produced`. The three parked
screens are the three most expensive places for an unnoticed regression (blind select, a dealt
board, the shop), and two thirds of the gate's coverage was sitting in a comment.

## Approach

Capture each stage screen through the repo's own path rather than a bespoke recipe:

- `make golden-update GOLDEN_SCREENS="<name>:<n>"` per screen, with `GOLDEN_RUNTIME` pointed at
  a throwaway clone of the known-good runtime (`<local>/tmp/golden-runtime`) and `GOLDEN_PPSSPP` at the
  host emulator, so nothing in the shared runtime directory is mutated.
- `RENDER_TEST_SCREEN` alone selects the screen (`game_go_to_stage(RENDER_TEST_SCREEN, 0)` in
  `src/main.c`); the older `DEBUG_WARP_STAGE` flag is a separate build path and is not needed
  here — the capture needed no change to the build at all.
- The dump is deterministic by construction (fixed RNG seed, fixed emulated frame 120, the game
  writes its own framebuffer), so a capture is reproducible and a mismatch is meaningful. This
  was checked rather than assumed: the five-screen compare run re-rendered every screen on the
  same build and matched every golden it had just written.
- Un-parked the default list once the captures existed, and replaced the comment asserting the
  stall — that assertion is precisely what this change invalidates.
- The gate's own anti-cheat is `check_distinct.py`: five goldens that are secretly the same
  frame are not a gate, so it was run across the full set, not per screen.

Deliberate trade-off: the capture mechanism is untouched. Had a stage screen failed to capture
deterministically it would have stayed parked, with the observed behaviour recorded in the
Makefile comment rather than the copied-down one — a partial expansion that can still fail is
worth more than an aspiration that makes the gate unrunnable.

## Tasks

- [x] Capture `blinds:1`, `ingame:2`, `shop:3` (goldens + previews + `golden.json` provenance)
- [x] Un-park `GOLDEN_SCREENS` and correct its comment
- [x] Remove the orphaned older-convention `ingame_frame_base.*` / `ingame_golden.json` capture
      (referenced by nothing on main; superseded by the standard `<screen>_frame_120.*` name)
- [x] `make golden-test` green across all five screens
- [x] README: the "Screens that do not capture yet" section was no longer true

## Verification

Capture — `make golden-update`, runtime a clone of `<local>/tmp/golden-runtime`, `ppsspp` v1.20.4
(SDL, macOS Apple M1):

| Screen | `RENDER_TEST_SCREEN` | Golden | sha256 | Bytes |
|---|---|---|---|---|
| `blinds` | 1 | `blinds_frame_120.raw` | `dbeb7bf6cc221bb4…` | 522,240 |
| `ingame` | 2 | `ingame_frame_120.raw` | `d029c8ba1800ea34…` | 522,240 |
| `shop` | 3 | `shop_frame_120.raw` | `8fae4f4b145c3c50…` | 522,240 |

each 480×272 RGBA, recorded in `golden.json` as `v0.14.2-576-gc18ae419`.

- [x] Frame-120 dumps written for every newly enabled screen
- [x] `python3 tests/integration/golden/check_distinct.py menu title blinds ingame shop` — "5
      screens, 5 distinct frames". `blinds` differs from the menu golden on 100.0% of its
      130,560 pixels, so the warp is not silently rendering the menu
- [x] `make golden-test` (all five) — `GOLDEN PASS` for menu, title, blinds, ingame, shop;
      exit 0
- [x] Previews reviewed before the goldens were trusted: blinds shows "Choose your next Blind"
      with Small/Big Blind and The Wall and a `Skip Blind` button; ingame shows a dealt board
      ("Small Blind", `Score at least 300`, 8 cards, `PLAY`/`Rank`/`Suit`); shop shows the
      `SHOP — Improve your run!` sign — the very `ShopSignAnimation` asset whose unresolvable
      case used to kill the frame — with two items and three boosters priced and `Reroll $5`
- [x] No stray capture artifacts left in the tree
- [x] `make pre-merge-check` exits 0 — "All pre-merge checks passed": unit suites green incl.
      quantisation parity (2048 px, 4 checks), memory 13,408 KB free against the 11,776 KB
      budget, cppcheck `--enable=all --inconclusive` not skipped, CHG record gate ok. Re-run on
      this commit after the line was filled in, so the gated commit is the pushed commit

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- `make clean` does not touch `build/generated/`; a manifest change leaves stale carrays there
  and the texture generator then reports an orphan. Clear it when the manifest moved under you.
- The harness resets `GOLDEN=""` while parsing options, so an environment `GOLDEN=` override is
  silently ignored and `--update-golden` writes to the repo path. `--golden <path>` as a flag
  does stick — relevant to throwaway capture recipes, not to this change (which wants the
  default path).
- `pre-merge-check.sh` does not run `golden-test` (it needs a deployed runtime and the licensed
  archive), so widening `GOLDEN_SCREENS` cannot turn the merge gate red on a tree without one;
  the golden step stays opt-in and CI keeps skipping it.
- The three goldens record `game_build: v0.14.2-576-gc18ae419` while menu/title still record
  the `570-g6bd0c898` build they were re-anchored on (CHG-023). That is the intended
  provenance model — `game_build` records the build that produced each frame, and the compare
  path pins each screen's `sha256`, so mixed capture builds are not drift.
- The golden README's superseded anchor text (`3e98fde0…`, `v0.14.2-360-g87b1e043`, in the
  "Known limit — resolved" section) is deliberately left alone: that is `#1358`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
