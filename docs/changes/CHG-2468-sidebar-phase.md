---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2468-sidebar-phase

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The sidebar's presence was decided six different ways. Pausing from in-game hid the whole
run HUD — sidebar, jokers, playzone — while pausing from the shop kept them: the same
overlay behaving differently depending only on which screen the player paused from.

The cause was a host-local test: `game_draw_ingame()` gated its tree on
`screen_layer == LAYER_GAME`, so any overlay (pause, run info, deck info) suppressed the
tree underneath it, while the shop drew its tree unconditionally. Nothing owned the
question "which phase is this?", so each host answered it in its own words.

Alongside it, `SidebarSpec` carried five fields nobody read — `show_blind_badge`,
`show_hands`, `show_discards`, `show_poker_hand`, `show_money` — written by some hosts
and consulted by none. A field that is written and never read is a phase claim that
looks implemented.

## Approach

One value, one owner.

- `SidebarPhase` (`NONE`, `BLIND`, `INGAME`, `CASHOUT`, `SHOP`) and
  `ui_sidebar_phase()`, which reads `g_game_state` and is the only place that knows
  which stage/sub-stage means which phase. An unlisted sub-stage falls to the stage's
  default phase, so a new one cannot silently produce "no sidebar".
- **Overlays inherit the phase of the stage they sit on.** That is what makes the two
  pause entry paths agree by construction rather than by two hosts happening to agree.
- `ui_build_sidebar(parent, phase)` derives the variant, the sign (shop only) and the
  subtitle from the phase. `SidebarSpec` is gone, and the five write-only fields with it.
- `game_draw_ingame()` asks the phase instead of the layer: the run HUD is drawn whenever
  the phase is `INGAME`, which includes pause, run info and deck info drawn over it.
- Two stage literals in `ui_update_sidebar_data()` (the header box and the hand line)
  now compare against the phase. The sub-stage test stays where it means sub-stage —
  "the hand is in play rather than the cash-out panel".

## Tasks

- [x] `SidebarPhase` + `ui_sidebar_phase()` + `ui_sidebar_present()` in `ui/sidebar.h`
- [x] `ui_build_sidebar(parent, phase)`; `SidebarSpec` and its five write-only fields removed
- [x] Sign and subtitle derived from the phase (shop) instead of passed in
- [x] Hosts pass a phase: blinds, ingame, cashout, shop
- [x] `game_draw_ingame()` gates on the phase, not on `LAYER_GAME`
- [x] Header/hand-line literals in `ui_update_sidebar_data()` compare the phase
- [x] Phase table + both-pause-paths-agree test in `tests/unit/test_sidebar.c`

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — gate golden step (screens this branch can move)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
