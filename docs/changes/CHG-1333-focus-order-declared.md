---
type: change
status: archived
area: project
tags: [chg, focus,order,declared]
created: |
---

# CHG-1333-focus-order-declared

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

#1333: focus is modelled three times and the models are bridged by hand-written magic
integers (audit `UI-ASSET-PIPELINE-2026-09-10.md` U2, HIGH; U7 and U12 are its consequences).
Measured on this base — `45568b1a`, not quoted from the audit's 2026-09-10 sweep:

- `highlighted_item` 366 references, **130 of them writes**, across 36 files (`input_game.c`
  29, `input_menu.c` 24, `input_shop.c` 18).
- `input_focused_zone` 216 references, **192 writes**, across 30 files.
- `g_focused_node` 77 references. Also live: `g_focus_list` is overwritten by whichever screen
  rebuilds it (U7), and the subpage helper hardcodes main-menu focus with a screen exclusion
  list (U12).

The bridge, concretely: `ui_sync_overlay_focus(int sub_stage)` — a `switch` on magic `0/1/2`
whose run-setup case is the literal `{821, 831, 850, 860, 841}` and whose collection cases are
`COLL_UD_CAT_BASE + idx` / `COLL_UD_ITEM_BASE + idx`. The literal existed **twice** (`ui.c` and
`ui_run_setup.c`), alongside a third hand-written copy in the run-setup draw path.

**This is phase 1 of four, and the size is why.** Deleting two of three models means changing
130 + 192 writer sites, so the work is stacked, phase-labelled, each branch based on the
previous, and left open as a proposal until sign-off:

- **P1 — declare the order (this change).** The bridge stops being literal userdata: the screen
  declares its focus order on its nodes, the selector is typed, and `ui_find_focus_order()`
  resolves it. Small, mechanically checkable, and the prerequisite for P2.
- **P2 — the tree becomes the single writer.** `highlighted_item` derived from the focus list,
  the ~130 write sites become focus moves, and `ui_sync_overlay_focus()` plus the whole
  `sub_stage` switch disappear. Acceptance item 1.
- **P3 — `input_focused_zone`** (192 writers): a per-site decision whether each site is derived
  from tree focus or is genuinely input *routing* and deserves a typed name. Expect a split.
- **P4 — no per-screen registration** (acceptance item 3), which is where U12's hardcoded
  main-menu focus and exclusion list go, plus U7's shared-list overwrite.

## Approach

- `ScreenDef.focus_order` (`src/ui/ui_def.h`) and `UINode.focus_order` (`src/ui.h`):
  **1-based** position in the screen's focus order; **0 = not reached by order** (the node can
  still be focusable through `ui_build_focus_list()`'s walk). Copied in `apply_def()` because
  that is the single path both the fresh build and the incremental diff use — and added to
  `screen_def_equal()`, whose whole job is deciding "this def is unchanged, skip the update";
  without that, a def whose only change is its order would be skipped as identical.
- `ui_find_focus_order(root, order)`: depth-first resolve, `NULL` for `order <= 0` or when no
  node declares it, so a caller leaves focus where it is rather than guessing a node.
- `enum UiOverlayFocus { RUN_SETUP, COLLECTION_CATEGORIES, COLLECTION_GRID }` replaces the
  magic `0/1/2` at all five call sites and in the switch.
- **Run setup declares its order on the nodes**: deck 1, stake 2, PLAY 3, seed 5, and the Back
  button the helper creates gets 4 — reproducing the legacy order *deck, stake, PLAY, Back,
  seed* exactly. That order is deliberately **not** the declaration order (the seed area is
  declared before PLAY and Back but tabs last), which is precisely why it has to be declared
  rather than inherited from a tree walk; the diff pairs each old id with its new order
  one-for-one.
- Both literal copies are deleted; the run-setup draw path walks the declared orders
  (`for order = 1… while a node declares it`), so no `userdata` constant appears in a focus
  path there any more.
- **The collection cases keep their named `COLL_UD_*_BASE + idx` arithmetic in this phase.**
  Those already use named bases rather than literals; converting them to declared orders is
  P2's job, where the switch is deleted outright. Stated so the phase boundary is honest.

## Tasks

- [x] `focus_order` on the declaration and the node, copied on both build and diff
- [x] `ui_find_focus_order()` + typed `enum UiOverlayFocus`
- [x] Run setup declares its order; both literal arrays and the third copy deleted
- [x] Host test pinning the rule (declaration order ≠ nav order; unset/absent → NULL)

## Verification

| what | result |
|---|---|
| the bridge itself | `821, 831, 850, 860, 841` occurrences in `src/`: **0** (was two literal copies plus a third hand-written walk in the run-setup draw path) |
| the magic selector | `ui_sync_overlay_focus(int` declarations and untyped `ui_sync_overlay_focus(<digit>)` call sites: **0** (was 5 sites passing `0`/`1`/`2`) |
| the new host test | `test_ui_tree` case 23: a tree whose declaration order differs from its declared order resolves *by declaration* (`ord_first`/`ord_second`/`ord_third` → userdata 9001/9002/9003), `focus_order` propagates from the def onto the node, an unset order stays 0, and `0` / past-the-end / `NULL` root all return `NULL` rather than a node |
| `make test` | exit 0, 102 suites PASS / 0 FAIL, `All suites passed` |
| `make golden-test` | exit 0, 5/5 screens `within_tolerance: true`, 5 distinct frames |
| `make` (PSP unity build) | exit 0, `EBOOT.PBP` produced |

The golden gate is a **regression** gate here, not proof of the new behaviour: the run-setup
screen is not one of the screened stages, so it shows that the five screened stages are
untouched, and the ordering rule is pinned by the host test instead (see Notes).

## Context sync

- [x] No — internal UI plumbing; no file ownership, key paths or documented commands changed.

## Notes

- **The limit on this phase's evidence, stated rather than implied:** the run-setup screen is
  not in the golden set (menu, blinds, ingame, shop, title), so a cursor regression there has
  no visual gate. What protects it is the host test pinning the ordering rule and the
  declaration diff being checkable one-for-one against the array it replaces.
- The tree already carried half of the intended model before this change —
  `ui_build_focus_list()` assigns `focus_id` in tree order and `input_menu.c:562` already does
  `highlighted_item = focused->focus_id` — which is why P1 declares the order instead of
  inventing a new one, and why P2 is a deletion rather than a rewrite.
- `ui_find_focus_order()` deliberately does **not** fall back to tree order when a declared
  order is missing: a silent fallback is how the "1-frame-late cursor" class of bug returns.
  An absent order leaves focus alone and the caller's own nav code decides.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
