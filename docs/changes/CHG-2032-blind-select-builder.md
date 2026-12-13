# CHG-2032-blind-select-builder

**Blind Select: host coverage for the real builder**

**Issue:** #2032 · **Status:** complete · **Date:** 2026-10-02

## What was wrong

`tests/unit/Makefile` `BL_SRCS` linked `test_blind_select.c` with `ui.c`, `ui_def.c`, `tag.c`, `tag_data.c` and `test_stubs.c`. It did **not** link `../../src/screen/blinds.c`.

That left `src/screen/blinds.c` — 874 lines, the function that builds the blind-select panel — with **zero host coverage**. The five cases in `test_blind_select.c` do not compensate: they call a stubbed `ui_blind_select_draw()` and assert nothing about the tree. A test file with the right name is not coverage; the link line is the only reliable signal.

## What changed

A new target, `BLB_TARGET = test_blinds_builder`, links the real builder:

```
BLB_SRCS = test_blinds_builder.c ../../src/screen/blinds.c ../../src/ui/ui.c \
           ../../src/ui/ui_def.c ../../src/ui/ui_builders.c ../../src/ui/sidebar.c \
           ../../src/tag.c ../../src/tag_data.c ../../src/game_util.c \
           ../../src/game_data.c ../../src/anim_track.c test_stubs.c
```

The existing `BL_SRCS` and its five cases are **unchanged** — the draw tick is a different surface, and rewriting it would have destroyed that coverage.

Three weak stubs supply what a host link cannot (`tests/unit/test_blinds_builder.c`): `ui_tween_to`/`ui_tween_snap` and the file-scoped `sidebar_blind_*` helpers, all inside `#ifndef HOST_TEST` in `sidebar.c`; and `ui_sort_layer_walk`, which is *declared* outside the guard but *defined* inside it (`ui_builders.c:1527`, between `#ifndef` at :170 and `#endif` at :1880). That last one is a verbatim copy of the production insertion sort, not a no-op — the builder calls it to order every row's children by layer, and a stub that did nothing would leave the tree in insertion order and hide ordering bugs. Weak, so a real definition wins if one is ever linked.

## What is pinned

126 checks across six cases.

**1. Node identity.** `ui_set_id()` is the contract input routing depends on: `game_input_update_blind()` resolves `INPUT_FOCUSED_ZONE_BLIND` by looking ids up. A collision sends one blind's input to another, and **the `blinds:1` golden still matches**, because both cards are drawn by the same builder and look identical. Only the ids catch it. Asserted per index: every family base resolves, the found node's `id` equals the id queried, and two indices never resolve to the same node.

**2. The boss branch.** `blind_idx == GAME_BLIND_BOSS` gates the name-node shadow (absent on the boss), the unbaked card's `border = 1` + `COLOR_SHOP_RED`, and the tag colour. A boss drawn with non-boss treatment is still a plausible card, so no golden catches it either.

**3. Focus order**, in the style of `test_hand_scroll_follows_the_highlight` (#2023): the focused node must be on-screen and non-zero-sized, not merely non-NULL.

**4. `baked_tex` present vs absent** — the ZSTACK/VBOX fork at `blinds.c:167`, invisible in a golden because both draw a card.

Two contract details the tests pin that a casual reading would get wrong, both found by the suite failing first:

- **Not every id exists for every blind.** `1080` (SKIP), `1090` (skip reward) and `1110` (tag icon) are created only inside `if (blind_idx != GAME_BLIND_BOSS)` (`blinds.c:317-347`); the boss row offers REROLL instead. A boss missing `1080` is *correct*. The first draft asserted "all ids for all blinds", failed, and the tempting fix — dropping those ids — would have deleted real coverage. They are now asserted against the two rows that own them, plus `test_boss_row_omits_the_skip_family` for the inverse.
- **The boss card border has the opposite polarity to the boss shadow.** On a *baked* card `no_fill` is set for every blind (`blinds.c:174`), so a "boss has border 0" assertion could only ever pass by accident. The real split is in the *unbaked* branch, where the boss is the one that **keeps** `border = 1`.

## Proof each test bites

Nine mutations of `src/screen/blinds.c`, each rebuilt and run, source restored byte-for-byte after every run (`cmp`-verified):

| # | Mutation | Result |
|---|---|---|
| M1 | name id off-by-one `1020`→`1021` | FAIL — caught |
| M2 | desc0 collides with name `1030`→`1020` | FAIL — caught |
| M3 | card id uses wrong index `1000+0` | FAIL — caught |
| M4 | boss takes the non-boss shadow | FAIL — caught |
| M5 | boss loses its border | FAIL — caught |
| M6 | boss border colour changed | FAIL — caught |
| M7 | baked/VBOX fork removed (always ZSTACK) | FAIL — caught |
| M8 | skip family leaks into the boss row | FAIL — caught |
| M9 | blind cards collapsed to zero size | FAIL — caught |

**9 of 9 caught, zero survivors.** `RESTORE: byte-identical to original`.

## Unverified / out of scope

- The four `game_*` data symbols (`game_get_ante_base_score`, `game_mark_tag_discovered`, `game_edition_discovered`, `game_util_get_blind_name`) come from **real** `game_util.c`/`game_data.c`, not stubs, so tag-met and ante-scaling paths are exercised against live data rather than fixtures. That is a strength, but it also means this suite does not cover a blind *state* where a tag is unmet.
- The draw path (`game_draw_blind_select`) is weak-stubbed here; `test_blind_select.c` remains its only coverage, unchanged.
- `make test` on `github/main` is **already red** for an unrelated reason — `tests/unit/Makefile` assigns `TEST_TARGETS` twice and the build races, naming a different suite each run. Filed as #2017, not fixed here. `$(BLB_TARGET)` was added to the **live** (second) assignment, which is the one `all:` expands.
