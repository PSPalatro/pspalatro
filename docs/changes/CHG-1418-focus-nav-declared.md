---
type: change
status: archived
area: project
tags: [chg, focus,nav,declared]
created: |
---

# CHG-1418-focus-nav-declared

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**Phase P2 of the #1333 stack** (issue #1418; P1 landed on `main` as #1415). #1333 is that focus
is modelled three times and the models are bridged by hand-written magic integers; its phases are
filed separately (#1418 P2, #1419 P2b, #1420 P3, #1421 P4) because the change-record gate wants
one record per issue and the issue's acceptance is the end state, not the phases.

P1 made the focus *order* declared data (`ScreenDef.focus_order`) and deleted the literal
`{821, 831, 850, 860, 841}` bridge, leaving the legacy `highlighted_item` as the writer and the
tree as a mirror. This phase inverts that for the run-setup overlay.

## Approach

Reading the input path first turned up something P1 could not have absorbed: run setup already
carried **its own** declarative order —

```c
static const int g_nav_order_rs[] = {0, 1, 4, 2, 3};   /* src/input/input_menu.c */
```

— so the screen had two hand-written orders, one in the draw path and one in the input path. They
are also **different relations**, which is why `focus_order` could not simply absorb the second:

- `focus_order` answers which node legacy index `hl` *means*: deck 1, stake 2, PLAY 3, Back 4,
  seed 5.
- the traversal answers what is *next on DOWN*: deck, stake, **seed, PLAY, Back**.

Both are real, both belong to the screen, and neither derives from the other. Assuming they were
one relation is precisely how this conversion would have silently reordered the cursor, so the
traversal gets its own declared field rather than inheriting one.

- `ScreenDef.nav_index` / `UINode.nav_index` (1-based position in the UP/DOWN traversal;
  0 = not in it), copied in `apply_def()` and compared in `screen_def_equal()` exactly like
  `focus_order`, so the incremental diff cannot drop it silently.
- `ui_focus_step_by_nav(root, delta)` — steps focus along the declared traversal with wrapping at
  both ends through `ui_set_focused_node()`, and returns the new node (NULL when the tree declares
  no traversal). With nothing focused it counts as *before* the first target, so the first press
  lands on a real node; `delta == 0` does nothing.
- `ui_focused_focus_order(root)` — the focused node's declared `focus_order`, i.e. the legacy
  index + 1, and **0 unless that node is actually in `root`**: `g_focused_node` is global and can
  belong to another overlay during teardown, and a stale index is the bug class this stack exists
  to remove.
- Run setup declares the traversal on its nodes (deck 1, stake 2, seed 3, PLAY 4, Back 5); both
  input branches step the tree and derive `*hl`; the draw path derives `hl` from the tree with the
  stored value only as the not-yet-built fallback; `g_nav_order_rs` / `NAV_ORDER_RS_LEN` are
  deleted.

## Tasks

- [x] `nav_index` on the declaration and the node, carried on both build and diff
- [x] `ui_focus_step_by_nav()` + `ui_focused_focus_order()` with host coverage
- [x] Run setup declares its traversal; the duplicate table is deleted
- [x] Input moves focus through the tree; the draw derives the index from it
- [ ] P2b (#1419): the collection overlays, then delete `ui_sync_overlay_focus()` and its switch

## Verification

| what | result |
|---|---|
| `g_nav_order_rs` / `NAV_ORDER_RS_LEN` in `src/` | **0** (was the second hand-written order) |
| `test_ui_tree` case 24 | traversal ≠ highlight-index: deck → stake → **seed** → PLAY → Back, with the derived index coming back 4, 2, 3; wraps in both directions; a tree declaring no traversal returns NULL; no focus → derived 0 |
| `test_input_menu` (`test_run_setup_early_return`) | drives the handler through the tree, and its **original assertion still holds**: DOWN from deck leaves `highlighted_item == 1`, plus a new assertion that the focused node is stake |
| `make test` | exit 0, **102 suites PASS / 0 FAIL** |
| `git clang-format --diff` (pinned 22.1.8, CI's own command) | no differences |
| `make` (PSP unity build) | exit 0 |
| `make golden-test` | exit 0, **5/5 screens within tolerance**, 5 distinct frames |

The `test_input_menu` row matters most: a host suite that pinned the *old* write path now passes on
the same value while asserting the new mechanism, which is what makes this an inversion rather than
a behaviour change. It failed first (101 PASS / 1 FAIL) and the fix was to give the handler the
screen's tree — not to weaken the assertion.

## Context sync

- [x] No — internal UI plumbing; no file ownership, key paths or documented commands changed.

## Notes

- **The finding worth keeping**: a screen can legitimately need two declared orders (identity
  mapping and traversal), and treating them as one relation is what would have made this
  conversion silently reorder the cursor. They are documented as distinct in `ui_def.h` rather
  than left to be rediscovered.
- The run-setup screen is **not** in the golden set, so the goldens are a regression gate for the
  screened stages only; the ordering and traversal rules are pinned by `test_ui_tree` cases 23 and
  24, and `test_input_menu` for the handler path.
- `ui_focus_step_by_nav()` deliberately does not fall back to tree order when a declared traversal
  is missing: a silent fallback is how the 1-frame-late cursor class of bug returns.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
