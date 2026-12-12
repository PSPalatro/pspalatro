---
type: change
status: archived
area: project
tags: [chg, sidebar,hud,blind,box]
created: |
---

# CHG-1670-sidebar-hud-blind-box

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1670 |

## Context

The reference's in-game sidebar header is `create_UIBox_HUD_blind()`
(`functions/UI_definitions.lua:1200-1235`), a `UIBox` bonded to the sidebar's `row_blind` row
(`UI_definitions.lua:1395` — `{id = 'row_blind', minw = 1, minh = 3.75}`, an **empty** row the HUD
reserves; `game.lua:2390-2392`). It holds, in the reference's own order:

1. a name row (`minh = 0.7`) — `HUD_blind_name`, a DynaText with `rotate = true, float = true`;
2. a black objectives box (`minh = 2.74`) — the blind's debuff lines (`G.GAME.blind.loc_debuff_lines`,
   `blind.lua:67-68`), then `{n=G.UIT.O, config={object = G.GAME.blind, draw_layer = 1}}` (`:1222`),
   i.e. the blind's own draw, `G.GAME.blind.children.animatedSprite` (`blind.lua:17`, BlindChips.png
   cell `G.P_BLINDS[<blind>].pos`) at `G.GAME.blind:change_dim(1.5, 1.5)` (`:1203`), beside a column
   with `"Score at least"` (`:1225`), the target in red (`:1230`) and the reward line (`:1232`).

This port's zone 1 was a two-line compression of that — the name (ud 3) and a merged
`"Score at least N"` (ud 4) — and `CHG-1666` recorded, with the reference in hand, that the port had
no node for the badge: the draw path that was supposed to draw it (`draw_blind_chip_badge()`, looking
up id 525, which no builder creates) was removed as unreachable, and the `#1548` pre-play boss
warning's `juice_up(0.05, 0.02)` (`game.lua:2516`) — whose target is that very sprite — rode the score
row's stake glyph (ud 2) as the nearest drawn sidebar sprite, recorded as an approximation.

This is that box: the header stops being a text-only compression.

## Approach

**Decision: build the box.** #1666's option 2 (leave it, keep the record) was the right answer *for a
lane scoped to a dead draw path*, and it named this as the other half. The spec itself documents the
box as the in-game header (`docs/design/specs/sidebar.md` §3), the kick has a named target that only
this node gives it, and the sidebar's in-game header is the port's most visible divergence from the
reference. The cost is a header layout change, so the layout is the part of this record that matters.

### The layout, and what is compressed

At the port's own mapping of that atlas — its blind-select card draws the same sprite at 1.4 units in
a 34px slot (`card_slot(chip, 33, 60, 34, 34)`, `src/screen/blinds.c:225-234`) — the reference's
0.7 + 2.74 units are ~17 + ~67px of box, against zone 1's 50px. The header therefore grows into the
empty band above zone 2 (the box is y 8..78; zone 2's panel starts at y 80) and the sprite keeps the
34px its own art dictates here. Everything else follows the reference's own arrangement:

| Element | node | X | Y | W | H |
|---------|------|---|---|---|---|
| Header box (`COLOR_SIDEBAR_OBJECTIVES_BOX`, `#111111`) | 23 | 4 | 8 | 118 | 70 |
| Blind name row (`HUD_blind_name`) | 3 | 6 | 10 | 114 | 14 |
| Debuff line 1 / line 2 (boss blinds only) | 27 / 28 | 6 | 26 / 34 | 114 | 8 |
| Blind chip badge (`object = G.GAME.blind`) | 24 | 8 | 42 (34 without the debuff block) | 34 | 34 |
| "Score at least" (`ph_blind_score_at_least`) | 25 | 46 | 44 (36) | 72 | 8 |
| Target score, red (`blind.chip_text`) | 4 | 46 | 52 (44) | 72 | 14 |
| Reward line (`ph_blind_reward` + the money) | 26 | 46 | 66 (58) | 72 | 10 |

- **Split, not merged.** The reference draws the label and the number as two rows; the port's merged
  line is split into ud 25 + ud 4 (the number only). The debuff rows collapse for a non-boss blind
  exactly as `HUD_blind_debuff` collapses them (`button_callbacks.lua:138-158` — the row's `minh` goes
  to 0.001 when the line is `''`, which is every blind without a description), and the sprite row is
  vertically centred instead of bottom-aligned in that case.
- **The badge is the reference's node, through a scale-honouring path.** Texture, atlas cell
  (`g_blind_chips_tex_coords[run.blind]`), the frame size the loader computed
  (`g_blind_chip_frame_size`) and no tint (the reference passes none; the cells are pre-coloured) are
  written per frame by the update walk, and the node's `anim_scale` is read by `ui_draw_leaf`
  (`ui.c:712-716` — the quad is drawn at `rect x anim_scale`), which is the draw path the kick needs.
- **The `#1548` kick moves onto it.** `sidebar_blind_chip_scale()` now feeds ud 24 and nothing writes
  ud 2's `anim_scale`: the kick rides the sprite `game.lua:2516` names instead of its nearest drawn
  neighbour. The 0.05 amplitude peaks at 1.05x — +1.7px on this 34px sprite, against the +0.4px it
  moved on the 8x8 stake glyph. Reduced motion still gates it (`moveable.lua:251`, the gate every
  other juice in the port uses).
- **The reward line follows its modifier.** `HUD_blind_reward` (`button_callbacks.lua:171-184`) shows
  `localize('k_no_reward')` when the blind's type is in `G.GAME.modifiers.no_blind_reward`; the port
  models that for the small blind only (Red Stake and up, `src/game_state.c:429-432`), the same
  condition the cashout's blind money reads (`src/events_actions.c:428-432`), so the line reads
  `No Reward` there.
- **Not drawn: the name row's coloured band.** `G.C.DYN_UI.MAIN` is the blind's main colour —
  `get_blind_main_colour()` (`misc_functions.lua:387-397`): Small Blind is
  `mix_colours(G.C.BLUE, G.C.BLACK, 0.6)`, Big Blind the same from orange, a boss the boss's own
  `boss_colour`. This port has no per-blind colour table (its blind-select cards paint all three with
  one panel colour, `COLOR_DARK_PANEL2`), so a band colour would be invented; the name keeps the white
  text row it had, inside the black box the reference's root box is. Recorded here rather than
  guessed.
- **The box is drawn only during a run.** `HUD_blind_visible` (`button_callbacks.lua:125-135`) shows
  the box when an active blind is set, which blind select is not: there zone 1 stays the
  "Choose your / next Blind" prompt at its old coordinates, and the box, badge and objectives rows are
  hidden. Cashout runs under `GAME_STAGE_INGAME` and shares the header, as it already did.

## Tasks

- [x] Build the box in zone 1: box, name row, badge, "Score at least", the target, the reward and the
      two debuff rows
- [x] Move the `#1548` kick onto the badge and record it at `SIDEBAR_BLIND_CHIP_JUICE_AMOUNT`
- [x] Assert the box, the badge's atlas/mapping/geometry, the split rows and the reward modifier in
      `tests/unit/test_sidebar.c`; re-point the `#1548` block in `tests/unit/test_ingame_screen.c`
- [x] Update `docs/design/specs/sidebar.md` §3 and `docs/design/specs/ingame.md` §4, and close the
      `TEX_BLIND_CHIPS` sentence in `docs/audit/WIDGETS-1635.md` C2
- [x] Release the tree in every `test_sidebar.c` case that builds one — the fixed 384-node pool the
      suite sat at the ceiling of
- [x] Re-record the goldens the header moves, with a pristine `github/main` control for the rest

## Verification

- [x] Build passes — `make test` (all suites + gates) rc=0 with "All suites passed", and
  `make check-dev-build` rc=0 (every `src/*.c` compiled as its own TU, which is where an unheaded
  dependency would show)
- [x] Tests pass — `test_sidebar` (the new header case), `test_ingame_screen` (the `#1548` block) and
  every other suite in `make test`
- [x] Teeth — nine mutants of the new code, each killed by the assertion that pins it, with a clean
  rebuild (`make -C tests/unit clean`) before every mutant build:

  | mutant | killed by |
  |--------|-----------|
  | badge's atlas cell fixed to cell 0 | `badge->uv[0] == g_blind_chips_tex_coords[GAME_BLIND_BOSS].x` |
  | box visible outside a run | the blind-select hidden assertion |
  | badge row ignores the debuff block | `badge->y == 42.0f` |
  | reward modifier ignored | `strcmp(reward->text, "No Reward")` |
  | empty debuff line still drawn | `!deb1->visible && !deb2->visible` |
  | merged "Score at least 300" line restored | `strcmp(target->text, "300")` |
  | reward value pinned to `$3` | `strcmp(reward->text, "Reward: $5")` |
  | badge does not kick | `test_ingame_screen`'s mid-effect sample |
  | kick back on the stake glyph | `test_ingame_screen`'s stake-at-rest sample |

- [x] Visual verification — the two goldens the header moves are **re-recorded and verified against
  their own anchors** (`make golden-update`, 0 px over tolerance on the re-capture):

  | screen | mainline frame | this branch's frame | anchor |
  |--------|----------------|---------------------|--------|
  | ingame | `94edfe8eb373fb85…` | `56a4b03472646847…` | `v0.14.2-1070-g625e0d2d` |
  | cashout | `e8160e563e477100…` | `332241b67fbb399e…` | `v0.14.2-1070-g625e0d2d` |

  The frames were read with the project's own preview path
  (`Image.frombytes("RGBA", (480, 272), raw).convert("RGB")`): the header shows the black panel with
  the blind chip badge at its left and `"Score at least"` / the red `300` / `Reward: $3` stacked
  beside it, under the blind's name — and on the cashout frame the box's `Reward: $3` agrees with the
  panel's own `Blind: $3` row.

  Recorded twice, and the second time is the one that ships: `#1641` (stop dithering flat fills)
  landed while this branch was in flight and re-recorded *every* golden, because its change moves
  every screen — and the box's own fill is a solid colour. The merge took `#1641`'s frames for the two
  conflicting binaries and the pair above was recorded again on the merged tree, so the committed
  frames carry both changes and the anchors are branch commits that the `--merge` will make ancestors
  of `main`.

- [x] The screens the header does **not** draw in do not move — the same sweep on this branch and in a
  pristine `github/main` worktree, identical numbers screen for screen:

  | screen | branch (`625e0d2d`) | control (`48dd0107`) | verdict |
  |---|---|---|---|
  | blinds | 0 px over tolerance | 0 px | PASS both |
  | shop | 0 px | 0 px | PASS both (main's own re-record cleared the 922 px #1642 had left) |
  | runinfo | 0 px | 0 px | PASS both |

  `blind select` is also byte-identical at the frame level: the two trees' captures are `cmp`-clean,
  sha256 `b8812b142bd074137a2f3bb57eec3972d900306833e2dc1dfa351cc36b43c614` from both — which is the
  committed `blinds` golden itself, so the screen reproduces its anchor byte for byte with this change
  in the tree. The header is hidden outside a run (`HUD_blind_visible`) and the shop builds the
  `SIDEBAR_SHOP` variant, which has no header nodes at all, so nothing is re-recorded for these three:
  folding their (now zero) drift in would only re-anchor frames this change does not draw.

  `tests/unit/check_golden_fixtures.py` reports the two new anchors as *not yet ancestors of*
  `github/main` while this branch is unmerged — that is what recording a golden on a branch does
  (`#1252/#1339`), and it is why the PR is merged with `--merge` (a merge commit makes the branch
  commits ancestors, and the check then reads them as current). Its "commits since the anchor that
  touch the declared sources" line is what names any *other* drift. `make test` was rc=0 on the branch
  before the first re-record; while the new anchors are unmerged that one check is the only red line
  by construction, and it is green on the merged tree.

- [x] Gates — `bash scripts/check-chg-record.sh` and `python3 scripts/check-doc-index.py` (91
  documents, every link resolves), `python3 scripts/check-test-reachability.py` (the four modules it
  reports as newly reachable are newly reachable on `github/main` too — the same run there prints
  them), `bash scripts/check-context.sh` and `git clang-format --diff --commit $(git merge-base
  github/main HEAD)` (clean) all pass.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The `test_sidebar.c` suite was at the pool ceiling: 12 cases each built a 30-node sidebar from the
  384-node `ui_pool.c` and none released one, so the header's six extra nodes exhausted it
  (`UI NODE POOL EXHAUSTED (384/384)`, then a NULL-node crash). Every case now calls
  `ui_tree_destroy()`, which is what the #1642 case already did; the note above `text_effect_node`
  says so.
- `tests/unit/test_stubs.c` gains weak `g_blind_chips_tex_coords`, `g_blind_chip_frame_size` and
  `g_boss_desc` so the suites that link `ui/sidebar.c` without `draw_core.c` / `util_boss.c` still
  link (the real definitions win where they are linked).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
