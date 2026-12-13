# CHG-1831-shop-focus-zone
type: doc
status: done
area: project
tags: [ui,shop,input]
---

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

Reported from play: buying a joker from a Buffoon pack returns to the shop, where
no action can be performed. A pack purchase could strand a run.

`game_input_update()` dispatches on one field and nothing else
(`src/game_input.c:136-138`):

```c
enum InputFocusedZone z = g_game_state.input_state.input_focused_zone;
if (z >= 0 && z < INPUT_FOCUSED_ZONE_COUNT && g_input_table[z].func)
    g_input_table[z].func(no_input);
```

So the focused zone *is* the input surface. Entering a pack sets
`INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` (`src/game.c:839`), and the pack's own
handler — the one carrying the select and skip bindings — is what makes the pack
usable at all.

Closing the pack (`src/events_actions_blind_booster.c:549`) calls
`game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)`, which consults
`game_default_input_zone()` to pick a stage-entry focus zone. That function
handled `DECK_INFO`, `RUN_INFO` and four `INGAME` substages, and **returned
false for the shop** — so the field was left untouched, still pointing at the
closed pack. The pack handler then ran against a closed pack and no-opped. The
shop rendered and ignored every input.

The asymmetry that proves it is an omission: the tag-booster branch directly
above sets `INPUT_FOCUSED_ZONE_BLIND` explicitly
(`events_actions_blind_booster.c:545`). The shop branch had no equivalent line.

## Approach

Give the shop a stage-entry default in `game_default_input_zone()` — but
**delegate** rather than hardcode a zone.

Two default-focus mechanisms already existed in this codebase:
`game_default_input_zone()` (consulted by `game_go_to_stage`) and
`game_util_get_default_focus_zone()` (`src/util_shop.c`, used by
`game_focus_after_action` and the debug warp). Only the first was wired into
stage transitions, and the second already encoded the shop's answer:

```c
case GAME_STAGE_SHOP:
    switch (sub_stage) {
    case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
    case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
        return INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    default:
        return INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    }
```

Delegating was not a stylistic preference. Setting the zone inline at the close
site would have fixed this one path and left the next pack-closing path free to
repeat the omission — which is precisely how the tag path ended up needing its
own line. Two hand-maintained copies of one default would also be free to drift.

Worth recording: the obvious guess was wrong. `INPUT_FOCUSED_ZONE_SHOP_BOOSTERS`
was the first value considered; reading the existing helper gave
`INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND` for the shop's main sub-stage.

The booster substages keep their existing behaviour — `game_go_to_stage` into
`SHOP_BOOSTER_HAND`/`_NO_HAND` resolves to `BOOSTER_ITEMS` through the same
helper, so the pack remains navigable on entry.

## Tasks

- [x] Add the shop case to `game_default_input_zone()`, delegating to the shared helper
- [x] Add `tests/unit/test_shop_focus_zone.c`, registered in `TEST_TARGETS`
- [x] Add render-test slot 12 — warp to the shop with a Buffoon pack in stock, for play-verification
- [ ] File the `ms0:` QA-harness path defect (blocks scripted playtests in a worktree runtime)

## Verification

- [x] Build passes (`make clean && make`)
- [x] Targeted tests pass (`test_shop_focus_zone`, plus the existing booster/blind-select suites)
- [x] Test proven to bite — reverting the fix turns 0 failures into 5
- [x] Visual verification — playable build, Buffoon pack bought and a joker taken, shop responsive on return

The negative control matters more than the green run. A test that passes on the
broken code proves nothing, so the fix was reverted and the suite re-run: 5
failures without it, 0 with it.

`test_shop_focus_zone` links the **real** `game_go_to_stage`. The existing
booster and blind-select targets stub it out, and the bug lived in exactly that
function — a stubbed harness would have tested nothing.

One assertion was wrong on first run and was corrected rather than worked
around: it claimed returning to blinds should focus the blind zone. It does not
— blinds also has no stage default and relies on an explicit set. The test now
asserts that behaviour is *preserved*.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**Verification was player-driven throughout, and that mattered.** The player
first tested an **Arcana** pack, which routes through `GAME_SUBSTAGE_SHOP_BOOSTER_HAND`
— not the `_NO_HAND` path where the bug was reported. That run could not have
verified the fix, and "no freezing" there was correctly not treated as proof.
Verification came from a **Buffoon** pack via the new slot-12 warp.

**Scope is wider than the report.** `game.c:839` routes Buffoon, Standard and
Celestial all through `_NO_HAND`, so all three were equally dead on return.
Arcana and Spectral take `_HAND` and were not exercised on a playable build. The
delegation covers every sub-stage, and the test asserts the booster substages
keep their `BOOSTER_ITEMS` focus, but only Buffoon was played.

**A scripting attempt failed and is worth recording.** A QA-input build
(`make PSP_LATRO_QA_INPUT=1`) with a scripted buy→take→return produced no
markers. Cause: all three script search paths in `src/input.c:91-95` are
hardcoded to `ms0:/PSP/GAME/PSPalatro/`, so a dedicated worktree runtime cannot
load a script, and `ms0:` resolves to PPSSPP's save-data root rather than the
executable's directory. The QA code was confirmed linked (the binary carries the
`qa_script.txt` and `QA_SCRIPT` strings). Restoring the main install after this
was needed and was verified byte-for-byte — but the underlying defect means the
scripted harness can only ever run against the main install, never a worktree.
That blocks automating playtests and deserves its own issue.

**Related, not fixed here.** #1833 (applying a tarot from consumables while a
pack is open leaves the player stuck; skip does nothing) is the same defect
family and is a different focus-restore site (`USE_TAROT_END`,
`src/events_actions_tarot.c:745-763`). It also surfaced a hand-copied
`booster_total_items - booster_item_count == (mega ? 2 : 1)` test at five sites
— an exact equality standing in for a "have I taken enough?" threshold. Same
argument as the delegation above: five copies is how one ends up wrong.

`src/main.c` carries the slot-12 warp, so the commit needs the
`PSP_LATRO_ALLOW_MAIN_C=1` marker.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
