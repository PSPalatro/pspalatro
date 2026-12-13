---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2062-shop-focus-routing

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2062 named two screen builders — `src/screen/shop.c` (879 lines then, now
1451) and `src/screen/blinds.c` — whose focus routing was unpinned, on the
reasoning that the layer deciding which node gets focus "is invisible in a frame
and unreachable from a coverage number". The layer is where every routing defect
in this project's history shipped: #2040 (a transition focused `SHOP_VOUCHER`
with no voucher on offer — nothing highlighted, no way back out), #1846 ("Next
Round does nothing"), #1783 (vouchers never appeared), #2024
(`game_default_input_zone()` ignoring its own arguments).

**`blinds.c` is already covered, and the issue said to say so rather than pad.**
`test_blinds_builder.c` (BLB, #2032/#2039) links the **real** builder and asserts
all three axes the issue asks for:

| axis | test | asserts |
|---|---|---|
| node identity | `test_id_contract_per_blind`, `test_no_id_collides_across_blinds`, `test_boss_row_omits_the_skip_family` | every id family resolves for every blind; two blind indices never resolve to the same node; the boss row's inverse (1080/1090/1110 absent) |
| focus order + on-screen + non-zero extent | `test_focus_reaches_each_blind_row` | all four rows land focus on a non-NULL, non-zero-sized, on-screen rect (the #2023 style) |
| a fork no golden sees | `test_baked_tex_forks_the_card_shape`, `test_boss_branch_differs_from_non_boss` | `baked_tex` ZSTACK vs VBOX; the boss branch's shadow and border |

**`shop.c` had a real gap, and it was not the one the issue predicted.** The
issue assumed shop.c's builder was uncovered. It is not:
`test_shop_builder.c` (SHTREE, #1933) links the real builder and pins the ids
430/431, the userdata 400/410/150/151, the content margin and rebuild
idempotence. But `grep -c focus tests/unit/test_shop_builder.c` returns **0**.

So the unpinned surface is precisely the focus layer, and it is a layer the
existing suite cannot see: `ui_build_shop()` marks two nodes focusable and calls
`ui_build_focus_list()`, `ui_update_shop()` turns a zone into a focused node by
switching on userdata, and neither the order of that list, its wrap, the
whole-tree id uniqueness, nor the zone→node resolution was asserted by anything.
The buy/sell and reroll/next-round transitions the issue also names live in
`src/input/input_shop.c` and are already pinned by `test_input_matrix.c`
(`test_shop_dpad_repeat_nav`, `test_shop_never_focuses_an_absent_voucher` — the
last of which is the #2040 regression test itself, covering six sites including
the three correct siblings).

## Approach

One new suite, `test_shop_focus` (SHFOCUS), linking the **real** `shop.c` +
`ui.c` over the **same** stub set SHTREE uses (`test_draw_shop_stubs.c`), so the
two suites observe the same tree and neither can pass against a stub.

Three properties, chosen because each is invisible in a frame:

1. **Focus order and traversal.** The builder marks exactly two nodes focusable
   (`shop.c:1240`, `:1268`). The suite asserts the count and the order (Next
   Round at `shop.c:1242` before Reroll at `:1270`), that each stop is
   non-NULL, non-zero-sized and on-screen, and that a full lap of `DOWN` returns
   to the first stop — `ui_navigate()` wraps in the focus list when a node has
   no explicit nav edge (`ui.c:1055-1075`) and neither button sets one, so a
   regression there is a dead end rather than a crash.

2. **Node identity across the whole tree, not one pair.** SHTREE checks only
   that 430 != 431. The new sweep walks every node and proves no id is carried
   twice, then requires all ten assigned ids (150/151 buttons, 200/201 frame,
   203/204 bays, 420/421 slot rows, 430/431 zones) to resolve — those are the
   ids `game_shop_joker_bar_slot()`, `game_shop_cons_bar_slot()` and six sites
   in `game_draw_shop()` look up, and a collision returns the *wrong* node's
   geometry while every golden still matches, because both boxes are drawn from
   the same builder. It also asserts each button's `id` and `userdata` agree:
   the updater switches on userdata while the draw path looks up by id, so a
   split leaves a button drawn and never focused.

3. **Zone resolution in `ui_update_shop()`, both directions.** `SHOP_REROLL`
   and `SHOP_NEXT_ROUND` must each focus their own button, with exactly one node
   lit. And the negative, which is the #2040 shape: the five zones that own no
   focusable node — `SHOP_SINGLES`, `SHOP_VOUCHER`, `SHOP_BOOSTERS`, `JOKERS`,
   `CONSUMABLES` — must leave `g_focused_node` NULL and light nothing. Each is
   entered *from* a button zone, so a highlight surviving the zone change is
   detectable.

The reroll button's affordability is pinned on both sides of its branch
(`COLOR_SHOP_GREEN` at `wealth >= cost`, `COLOR_REROLL_DIM` below) and its label
is asserted against a cost the suite controls, so "the label was rewritten" and
"the label was never rewritten" are distinguishable — see survivor 3.

## Tasks

- [x] Read both files by both cheap methods; report that `blinds.c` is already
      covered on all three axes rather than writing duplicate tests
- [x] Confirm the `shop.c` gap by measurement (`grep -c focus` on SHTREE = 0,
      not by assertion)
- [x] Add SHFOCUS to `tests/unit/Makefile` with its own `_SRCS`/`_TARGET` block
      and its own build rule; regenerate `targets.mk` (#2055); do not touch
      `TEST_TARGETS`
- [x] Pin focus order, per-stop extent, and the traversal wrap
- [x] Pin whole-tree id uniqueness plus presence of all ten assigned ids, and
      id/userdata agreement on the buttons
- [x] Pin `ui_update_shop()` zone→node resolution in both directions, including
      the five zones that own no node
- [x] Pin the reroll button's affordability branch and its cost-driven label
- [x] 19 mutations attempted, 18 killed, 1 crash, **0 survivors**, all
      `cmp`-verified restored

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable, and the reason is the point: every
      property asserted here is invisible in a frame. A golden cannot catch a
      reversed focus order, a collided id, or a zone that lights nothing.

### What is pinned, per file

**`src/screen/shop.c`** — `ui_build_shop()` / `ui_update_shop()`,
suite `test_shop_focus` (SHFOCUS). 6 cases, ~30 assertions.

| test | asserts |
|---|---|
| *(precondition)* | the real builder ran: root non-NULL, ≥2 children, ≥2 focus entries — asserted before anything found inside the tree is trusted (the #1889 honesty pattern) |
| `test_focus_order_is_next_round_then_reroll` | exactly 2 focusable entries; order is (151, 150); they are different nodes; `id == userdata` on each; `ui_find_by_id` agrees with the focus order |
| `test_traversal_wraps_without_skipping` | `ui_focus_first()` lands on entry 0; every `DOWN` stop is on-screen and non-zero-sized and is in the focus list; a full lap returns to the first stop |
| `test_no_id_collides_in_the_tree` | no id is carried by two nodes anywhere in the tree; all ten assigned ids resolve |
| `test_update_shop_resolves_each_button_zone` | `SHOP_REROLL` focuses id 150, `SHOP_NEXT_ROUND` focuses id 151, both usable and `->focused` set, exactly **one** node lit |
| `test_card_and_owned_row_zones_light_nothing` | each of the five node-less zones, entered from a button zone, leaves `g_focused_node` NULL and lights nothing |
| `test_reroll_button_reports_affordability` | green at `wealth == cost`, dim at `cost - 1`; the label carries the **current** cost (asserted whole, and again after the cost rises); the label does **not** change with affordability |

**`src/screen/blinds.c`** — no change, and that is the finding: it is already
pinned on node identity, focus order, on-screen/non-zero extent and the baked
fork by `test_blinds_builder.c` (BLB). Recorded rather than padded.

### Mutation table — 19 attempted, 18 killed, 1 crash, 0 survivors

Script: `tests/unit/mutate_shop_focus.sh`. Each row edits `src/screen/shop.c`,
**fully rebuilds** the suite (shop.c is a static TU — a partial rebuild keeps the
old object, the trap #2077 names), runs it, and requires a failure. A build
failure is reported as its own verdict and a signal death as its own, so neither
can be counted as a kill.

| # | mutation | verdict | caught by |
|---|---|---|---|
| C0 | **control**: the test's own expectation broken | killed | proves the harness reports failures at all; without it no row below means anything |
| 1 | `focusable = false` on Next Round (`shop.c:1240`) | killed | `test_focus_order_is_next_round_then_reroll` |
| 2 | `focusable = false` on Reroll (`shop.c:1268`) | killed | same |
| 3 | the two button blocks swapped, so Reroll is built and added first | killed | same — order became (150, 151) |
| 4 | id 431 not assigned to the consumable zone | killed | `test_no_id_collides_in_the_tree` |
| 5 | id 431 reused on the booster bay (cross-family collision) | killed | same |
| 6 | voucher bay takes the booster bay's id (collision) | killed | same |
| 7 | id 150 reused on the voucher bay | **crashed** (SIGSEGV) | see below — a real failure mode, but not this assertion |
| 8 | id 151 not assigned to the Next Round button | killed | `test_focus_order_is_next_round_then_reroll` |
| 9 | zone 430 not assigned to the joker zone | killed | `test_no_id_collides_in_the_tree` |
| 10 | id/userdata split on the Reroll button (150 vs 152) | killed | `test_focus_order_is_next_round_then_reroll` |
| 11 | buttons built as `UI_LABEL` with no `min_h` — a zero-height focusable node | killed | per-stop extent (48x0) |
| 12 | tree laid out off the bottom-right of the frame | killed | per-stop extent (off-screen at 955,1027) |
| 13 | button column pushed off the bottom of the frame | killed | per-stop extent (off-screen at 55,517) |
| 14 | `SHOP_REROLL` no longer focuses the Reroll node | killed | `test_update_shop_resolves_each_button_zone` |
| 15 | `SHOP_NEXT_ROUND` no longer focuses the Next Round node | killed | same |
| 16 | `SHOP_NEXT_ROUND` routed to the ud-150 branch (both buttons lit) | killed | same |
| 17 | `ui_clear_all_focus` removed — a stale highlight survives the zone change | killed | same (2 nodes lit) |
| 18 | affordability comparison inverted | killed | `test_reroll_button_reports_affordability` |
| 19 | the reroll label no longer rewritten from the current cost | killed | same |

Every mutation was reverted and `src/screen/shop.c` `cmp`-verified against its
pre-mutation state, once per row and again at the end.

### Row 7 is a crash, and that is a finding rather than a pass

Reusing id **150** on the voucher bay kills the suite with SIGSEGV, while
reusing 204 or 431 on the same node reports cleanly. The difference is that 150
is an id `ui_update_shop()` later matches on: the duplicate id corrupts the
`ui_find_by_id` hash chain and the walk dies before it can report. A duplicate
id in this tree is therefore not only a wrong-geometry bug — depending on which
id is duplicated it is a **crash on the way to the shop**. Worth knowing before
the next copy-pasted `ui_set_id`.

### Three survivors in the first pass, and what each one was

Reported rather than hunted down, because all three were defects in the
mutations, not in the assertions:

1. **`min_h = 0` is not a zero-extent mutation here.** `layout_vbox()` hands a
   `min_h`-less child the **full available height** (`ui.c:405-408`), so
   dropping the floor made the button *taller* (48x58 in the probe), not
   zero-sized. `max_h == 0` is likewise "no cap" to the same function. The
   survivor was the layout engine, not the assertion. Retargeted at the node
   type — a `UI_LABEL` takes `min_h` literally — which does produce a 48x0
   focusable node and is caught (row 11).
2. **`ui_layout(..., SCREEN_HEIGHT → 0)` moves nothing.** The buttons sit inside
   fixed-height nested boxes, so the root's height never reaches them: 1, 0 and
   -40 all still lay out at 48x32. Dropped in favour of rows 12-13, which move
   the offsets and do bite.
3. **A prefix check on the reroll label proved nothing.** The builder's initial
   label is the literal `"Reroll $5"` (`shop.c:1263`) and the weak stub in
   `test_stubs.c` returns a constant 5, so "rewritten from the cost" and "never
   rewritten" are the *same string* — row 19 survived it. Fixed by supplying a
   strong `game_util_get_reroll_cost()` the test controls and asserting the whole
   formatted string, then raising the cost and asserting the label follows.

### Two assumptions that were wrong before any of this, and the code was right

- A **one-line swap** of the two `ui_add_child` calls cannot compile (`rb` does
  not exist yet at the point `nb` is added), so the order mutation had to move
  both construction blocks. Recorded as `swap_blocks()` in the script rather
  than reported as a BUILDFAIL.
- The first pass counted a **SIGSEGV as a kill**. It is real breakage and the
  assertion did not bite, so the script now reports signals separately. A table
  that quietly counts crashes is a table that overstates itself.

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

The branch was originally named `fix/2058-shop-blinds-focus` from the issue's
own rules block, which predates the issue text naming #2062 as the ticket; the
work and this record are #2062's. The branch was renamed to
`rescue/2062-shop-focus-routing` so the id in the branch name, the record and the
lease agree.

`test_shop_focus.c` supplies a **strong** `game_util_get_reroll_cost()`. The weak
stub in `test_stubs.c` returns a constant, and the builder's initial label is the
matching literal, so only a value the test controls can distinguish "the label
tracks the cost" from "the label was never touched". The strong definition wins
the link for this target only; no other suite links both.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]