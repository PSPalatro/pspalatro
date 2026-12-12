---
type: change
status: archived
area: project
tags: [chg, wells]
created: |
---

# CHG-1501-wells

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1463 made the two carousel plates in run setup paint for the first time — they had
been declared `UI_LABEL`, a type that cannot fill — and re-captured the `run_setup`
golden. That made two geometry relationships visible for the first time and left them
unpinned, so #1453's own rule recorded them as #1501 instead of changing them silently
inside a type fix:

- the deck plate's bottom edge (y 62 + h 72 = **134**) cuts through the 15-dot
  pagination row (y 132, h 8 → 132–140);
- the stake plate (y 140 + h 48 = **188**) leaves 14 of its description badge's 18 px
  (`rs_stake_desc_badge`, y 184 → 202) hanging outside it — while the deck well does
  contain its own badge.

## What landed

The geometry lives in `position_nodes()`, not in the `ScreenDef`: the declarations carry
no rects and the function stamps them after layout, so that is where the change is.

| node | before | after | why |
|------|--------|-------|-----|
| `rs_deck_area` | `h 72` → bottom 134 | `h 70` → bottom **132** | the plate now ends at the dot row's top edge instead of crossing it |
| `rs_stake_area` | `h 48` → bottom 188 | `h 62` → bottom **202** | contains `rs_stake_desc_badge` (184–202), matching the deck well's relationship to its own badge |
| `rs_stake_col` | `h 72` | `h 70` | forced by the deck plate: the column is declared "inside deck area bounds" and `test_run_setup_components` already asserts `col.bottom ≤ area.bottom`, so a column left at 72 bleeds 2 px past the new plate |

`rs_stake_col` is worth naming rather than hiding: `draw_stake_column()` scales its eight
chips to `n->h`, so this shrinks them **7.25 → 7.0 px** — a real content change of
0.25 px per chip that comes with the plate fix, and it moves together with the plate by
construction (the existing assertion is what couples them).

New host invariant, `test_well_containment` in `test_run_setup_components.c`:

- deck plate bottom ≤ pagination top (`132 ≤ 132`);
- stake plate bottom ≥ its badge's bottom (`202 ≥ 202`).

Both printed by the case, so the next layout edit cannot move a plate back over its
content without failing. The pinned `col->h == 72.0f` assertion in `test_stake_column`
moved to 70 for the same reason, with the coupling stated.

## What was measured, not modelled

The re-captured frame's diff against `main`'s golden (the tests skill's
`golden-frame-diff.py`):

- bbox of differing pixels **x 90..389, y 61..201** — the two plates and nothing else;
- busiest rows **y=132 and y=133, 280 px each** — the deck plate's edge, across the
  plate's full width (280 px), which is the dot-row fix; then y=188/197/199 within the
  stake plate's new extent, which is the badge fix;
- mean abs diff 0.2382, max 206, and "content difference — no rigid shift fits better
  than none", so this is a geometry change and not a global shift.

Determinism: the regenerated golden was captured three times in total (once by
`golden-update`, twice by independent `golden-test` runs, each on a cleared
`build/golden-home`) and all three agree; a `menu` control capture is unmoved, so the
change is confined to this screen.

## Not landed — part 2 of #1501 needs #1479

The issue's second half (the cashout screen has no frame, so its #1463 fix is pinned by
nothing) needs a capture path: cashout is `GAME_STAGE_INGAME` + `GAME_SUBSTAGE_INGAME_WON`,
so no `RENDER_TEST_SCREEN` / `DEBUG_WARP_STAGE` value lands on it, and a branch that sets
the substage alone would dump a panel whose rows are hidden (`pb_visible_when_gt0`) — a
state no player sees. That is the same `src/main.c` capture machinery **#1479 is
currently reworking** (that issue is claimed), so a second branch added now would
collide with it. Left open on #1501 with this reason.

## Verification

- [x] `test_run_setup_components` — every case passes; `test_well_containment` prints
  `deck bottom 132 <= dots top 132; stake bottom 202 >= badge bottom 202`
- [x] Assertion has teeth: reverting the stake well to `h 48` aborts at exactly that
  assertion (`test_run_setup_components.c:269`)
- [x] `run_setup` golden re-captured; reproducible across two further captures
- [x] `menu` control unmoved (the change is confined to the run-setup tree)
- [x] Full host suite passes
- [ ] Pre-merge gate passes

## Context sync

- [x] `docs/menu-subpage-guide.md` describes the plate pattern with *illustrative* rects
  (x 70, y 42, w 330, h 114), not run setup's real ones, so it does not go stale — no
  doc states the stamped rects except this screen's own test
- [x] `docs/changes/CHG-1453-deck-area-fills.md` keeps its record of the open question
  (records are evidence at a revision); #1501 carries the answer

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
