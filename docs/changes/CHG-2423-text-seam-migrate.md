---
type: doc
status: done
area: project
tags: [change]
---

# CHG-2423-text-seam-migrate

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

#2422 extracted the node text seam (`ui_text_set` / `ui_text_capacity` /
`ui_text_truncations`) but left `ui_set_text` behind as a one-line forwarder so every
existing caller kept compiling. That forwarder is the last place the old name lives:
while it exists, one rule has two names, a reader cannot tell a migrated caller from an
unmigrated one, and a caller that stages a string still sizes its own buffer from the
raw 64-byte macro. The staged-migration window is only useful if it closes.

## Approach

Rename every builder text assignment from `ui_set_text()` to `ui_text_set()` and delete
the forwarder (`src/ui/ui.c`) plus its declaration (`src/ui/ui_text.h`) — the last caller
moved, so the window closes and `ui_text_set` becomes the only name for assignment.
Callers that derive the bound now ask the seam: the sidebar pulse mirror's `strncpy`
bound and the automatic staging buffers (`hand_buf`, `chips_buf`, `coll_name_buf`) use
`ui_text_capacity()`, and the unit suites read the cap through the seam too. The three
file-scope pulse mirrors keep `UI_NODE_TEXT_LEN`: static storage duration needs a
compile-time size, and the seam deliberately exposes the bound only as a call (CHG-2422),
so a static mirror is the one place a caller must name the storage constant — and it is
change-detection state, not text assignment. Direct reads of `node->text` are untouched;
the limit, the truncation policy, and the `LOG_WARN` are unchanged.

## Tasks

- [x] Rename every `ui_set_text()` assignment to `ui_text_set()` across `src/` and `tests/`
- [x] Delete the `ui_set_text()` forwarder and its declaration; retitle the seam header's migration note
- [x] Derive caller bounds from `ui_text_capacity()` (sidebar pulse mirror, automatic staging buffers, unit assertions)
- [x] Link the seam implementation into `test_ui_builders` so its cap assertion reads the seam, not the macro
- [x] `tests/unit/test_text_seam.c` case (g): a builder-set string is bounded and reported through the seam

## Verification

- [x] Tests pass — `make -C tests/unit run` green (incl. the new `test_text_seam` case)
- [x] `git clang-format --diff --commit github/main -- src/ tests/` clean
- [x] `make check-docs` green
- [x] Behavior unchanged: same limit, same truncation policy, same `LOG_WARN`; goldens deliberately not re-recorded
- [x] No caller assigns node text except through `ui_text_set()`; `ui_set_text` survives only as a historical note in the seam header

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed (the seam header already carries
      the contract; no key path, skill, or architecture doc changed)

## Notes

- `ui_set_text` is gone, not aliased. The ticket's decision point resolved to removal
  because every remaining caller was a builder assignment; the historical name survives
  only in this record and in CHG-2422/CHG-1335.
- The sidebar pulse mirrors are the single documented exception:
  `static char s_pulse_*_last[UI_NODE_TEXT_LEN]` cannot call `ui_text_capacity()` (static
  storage duration needs a compile-time bound) and the seam exposes no compile-time
  constant by design, so those declarations name the storage constant directly. The pulse
  arm runs before `ui_text_set()`, which owns the bound for the node.
- The automatic staging buffers ask the seam instead, so their size moves with
  `ui_text_capacity()`; `coll_name_buf` lost its `static` because a VLA cannot have static
  storage duration.
- `tests/unit/test_ui_builders.c` did not link the seam implementation, so its cap
  assertion read the macro; `UIB_SRCS` now links `../../src/ui/ui.c` and the assertion
  reads `ui_text_capacity()`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
