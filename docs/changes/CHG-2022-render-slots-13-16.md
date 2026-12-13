---
type: doc
status: done
area: src
tags: [golden, render-test, substages, evidence]
---

# CHG-2022-render-slots-13-16

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | <agent> |
## Context

#2022 measured the gap between what the game can reach and what the gates can
witness. `golden.json` pins 11 screens; the render-test table visited 9 of the 27
reachable substages. Eighteen reachable substages had no render slot, therefore no
golden, therefore no evidence at all — and `pre-merge-check.sh` states outright that
it does not compare a frame against a golden. A regression on any of those eighteen
shipped as a fully green gate. This is the evidence half of the gap `docs/STATUS.md`
already names: content parity is done, and the part a player notices has the weakest
evidence.

This record covers the first four of that eighteen, restricted to substages reachable
**during a run**: `PAUSE_OVERLAY`, `SHOP_BOOSTER_HAND`, `INGAME_WON_END` and
`INGAME_LOST_END`. It adds the render slots. It does **not** add goldens — see
"Deliberately not done" below, which is the most important section in this record.

The next free slots were 13-16. Slots 11 and 12 are already claimed by #1769
(mid-scoring) and #1831 (the shop a joker-pack purchase returns to), which corrects
the issue's own framing of "9 of 27" as the set of used slots: the sweep list in
`GOLDEN_ALL_SCREENS` names 9, but the table has 12 slots in use.

## What changed

`src/main.c` — four new `#elif RENDER_TEST_SCREEN == N` arms, each with its own
explicit substage target:

| Slot | Substage | How the warp reaches it |
|------|----------|--------------------------|
| 13 | `GAME_SUBSTAGE_PAUSE_OVERLAY` | `game_go_to_stage(INGAME, PAUSE_OVERLAY)` after a seeded deal |
| 14 | `GAME_SUBSTAGE_SHOP_BOOSTER_HAND` | buy an **arcana** pack, which routes to the hand |
| 15 | `GAME_SUBSTAGE_INGAME_WON_END` | invalidate endgame, warp, replay the panel entrance |
| 16 | `GAME_SUBSTAGE_INGAME_LOST_END` | the mirror of 15 |

Each warp mirrors the game's **own** trigger for that substage rather than inventing
a path, so the slot records the state a player actually produces:

- **13** mirrors the pause trigger at `game_input.c:75`, which keeps the current stage
  and swaps in `PAUSE_OVERLAY` — so the overlay draws over live gameplay, not an empty
  scene. The seeded deal matters: without pumping `automated_event_run` the hand is not
  DEALT at frame 0 (`DRAW_TIMSPAN` is 6 frames per card, #1844), and the pause would
  cover an empty play area.
- **14** buys an **arcana** pack specifically. `events_actions_blind_booster.c:412`
  routes arcana and spectral to `BOOSTER_HAND` and every other pack type to
  `BOOSTER_NO_HAND`, so a standard pack — what slot 9 records — could never reach this
  substage. This is also why the slot is distinct from #1782's area: slot 9 witnesses
  the no-hand variant, slot 12 the shop after a purchase, and this one a pack opened
  *with a hand*.
- **15 / 16** reproduce the trigger at `events_actions.c:735` and `:779`, which
  invalidate the endgame screen, warp, then animate the panel from y=300. The
  animation is the part a warp must not skip: `endgame.c:274` applies
  `endgame_panel_y` as a driver to the modal subtree, so a panel left at 300 is
  off-screen and a golden of it witnesses nothing. Replayed at 0.33s and settled by
  the frame-120 dump. `g_settings.reduced_motion` is honoured, matching the trigger.

**The fall-through is the trap this had to avoid.** The table ends with
`#elif RENDER_TEST_SCREEN > 0 → game_go_to_stage(RENDER_TEST_SCREEN, 0)`, which treats
the slot number as a **stage** number. A new slot with no explicit arm does not fail —
it silently warps to stage 13 and records a byte-stable golden of the wrong screen.
Every one of the four therefore needs its own arm, and the new test pins that fact
directly rather than trusting a comment.

## Deliberately not done

**No golden was recorded, and no `sha256` was written into `golden.json` by hand.**
Recording needs a deployed runtime with the licensed archive, which this environment
does not have: `Balatro V0.11/game.love` is absent (gitignored, never present in a
worktree). A hand-written hash is worse than no golden, because it makes a screen
look covered when nothing was ever captured — it would defeat the exact purpose of
this issue. So the four slots exist and are proven to name their substages, but all
four are still unrecorded, and `golden.json` is untouched.

The remaining half of #2022 — running `bash scripts/golden-update.sh --screens
"<screen>:<slot>"` four times on a machine with the runtime — is what turns these
slots into evidence. Until then `docs/STATUS.md` still understates coverage, and that
is honest rather than fixed.

The nine menu sub-pages are also out of scope here. `MENU_COLLECTION` and
`UI_SCREEN_COLLECTION` are one screen under two names (`ui_screen.c:88-103` keys
`g_screens[]` by the `UI_SCREEN_*` enum; `ui_screen.c:370-382` maps overlay ids back),
so a sub-page slot may need the `UI_SCREEN_*` name rather than `GAME_SUBSTAGE_MENU_*`.
Worth settling when there is a runtime to check the pixels against.

## Verification

Builds, all four, with the runtime preset the harness uses:

```
for n in 13 14 15 16; do make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=$n; done
→ slot 13: BUILD OK   slot 14: BUILD OK   slot 15: BUILD OK   slot 16: BUILD OK
```

The default build (`RENDER_TEST` off) is unchanged and clean, so the arms cost nothing
in the shipping binary — they are inside a `#ifdef RENDER_TEST`.

One real error was caught and fixed en route: slot 16's first draft called
`anim_to(&endgame_panel_y, 0.0f, EASE_OUT_CUBIC)`, missing the duration argument that
`anim_track.c:60` requires. It compiled on slots 13-15 and failed only on 16, which
is why the loop builds all four rather than trusting one.

`tests/unit/test_render_slots.c` — a new host suite. It asserts **which substage each
slot lands on, never pixels**, because the pixel half needs the runtime:

- each slot in the table has an explicit `#elif RENDER_TEST_SCREEN == N` arm naming
  its own substage enum, bounded by the *next* `#elif` so one arm cannot satisfy
  another;
- the four substages still hold the enum values the slot table assumes, and none has
  collapsed onto a sibling (`BOOSTER_HAND != SHOP_MAIN != BOOSTER_NO_HAND`, and the two
  run ends are distinct from each other and from `PICK_HAND`) — otherwise slots 15 and
  16 would record one screen;
- the fall-through is still shaped as `game_go_to_stage(RENDER_TEST_SCREEN, 0)`, so
  "an unarmed slot warps by stage number" remains true.

The suite reads `src/main.c` rather than hardcoding slot numbers, so an arm cannot be
deleted without the test failing — the reason `check_golden_fixtures.py` derives its
sweep list from the Makefile (#1534).

**Control, both arms proven to bite** (rc 134 = SIGABRT from `assert`):

| mutation | result |
|---|---|
| slot 16's arm deleted outright (the original #2022 defect) | rc 134 — `slot 16 (run_lost) has no explicit #elif arm` |
| slot 13's arm redirected to `INGAME_LOST_END` | rc 134 — `slot 13 (pause)'s arm does not name GAME_SUBSTAGE_PAUSE_OVERLAY` |
| restored | rc 0, `OK (4 slots)` |

The second arm is the one that matters: a redirect still produces a *plausible* golden,
and only the assertion catches it.

The first draft of this test had a defect worth recording — it searched a fixed
40-character window after each `#elif`, which is far shorter than these arms (the
substage enums sit 631-1753 chars in, because each arm documents its warp), and its
`assert` message used `%d` inside a bare string literal, so it aborted without saying
which slot. Both are fixed: the window is now bounded by the next `#elif`, and every
failure path prints the slot number, its name, and what was expected.

A second defect was caught by the full gate rather than by a local run, and is the
reason this record lists the gate result. The test read `fopen("src/main.c")` relative
to the working directory, which is right when run by hand from the repo root and wrong
under `make test`, which runs every suite from `tests/unit/` as `./test_render_slots`.
Locally it passed; under the gate it aborted with `src/main.c must be readable from the
repo root`, and `make test` failed with rc 2. The fix searches upward
(`src/`, `../`, `../../`, `../../../`) via a shared `find_main_c()`, so the suite
passes from either directory. Verified from both, and the delete-an-arm control was
re-proven from `tests/unit/` after the fix (rc 134) rather than assumed to still hold.

Worth stating plainly for the next person: a test that passes when you run it by hand
has not been tested. `make test` is what found this.
