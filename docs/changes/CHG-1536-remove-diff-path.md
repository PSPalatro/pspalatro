# CHG-1536-remove-diff-path

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`ui_tree_apply_diff` + the `ui_build_or_update` wrapper (with its `g_diff_*` cache statics) had no
production caller — reachable only from `tests/unit/test_ui_tree_diff.c` and one section of
`test_ui_tree.c`. Re-verified on the tip before acting: no caller outside `ui_def.c` itself, and
the stale `in-progress` label carried no assignee and no update since 2026-09-18 (claimed with an
explicit stale-override note on the issue; no owner came forward).

Picked REMOVE over WIRE for the reason the issue itself frames: wiring needs a screen that rebuilds
content on data change, and none exists — inventing one would be scope-creating, while the
`ui_build_from_def` full-rebuild path demonstrably serves every screen (cashout, run setup).

## Approach

- `src/ui/ui_def.c`: deleted lines 330–728 (`is_ancestor_of`, `screen_def_equal`, `old_def_find`,
  `ui_tree_apply_diff`, statics, `ui_build_or_update`, `ui_clear_diff_cache`); repaired the two
  comments that named the removed sharing.
- `src/ui/ui_def.h`: removed the Incremental tree diff declaration block.
- Deleted `tests/unit/test_ui_tree_diff.c` (256 lines); Makefile: removed `UIDIFF_SRCS`/`UIDIFF_TARGET`,
  the rule, and the `TEST_TARGETS` entry.
- `tests/unit/test_ui_tree.c`: removed sections 23–24 diff coverage, keeping the `ui_remove_child`
  case (a generic tree op, still live) with a retitled header.
- Deliberately NOT removed: `ui_tree_destroy` (now callerless, but a 10-line generic utility in
  `ui.c` — different class from a 400-line engine; noted for a future pass) and `ui_build_from_def`
  (live in cashout/run setup).

## Verification

- `git grep` for all four removed symbols across `src/` + `tests/`: zero hits.
- `test_ui_tree`: all pass. `test_ui_layout`: all pass. `check-test-targets`: OK (wiring guard green
  after the Makefile surgery).
- Full `make -C tests/unit run`: red ONLY at `check-golden-fixtures` (shop preview drift),
  reproduced byte-identically on a clean main worktree — pre-existing, not this lane.
- `make -C tests/unit all`: every suite builds (exit 0), so no TU depended on the removed code.
- No golden impact possible: the removed code never executes outside its own deleted tests
  (no production caller by construction), so no screen can change pixels.
