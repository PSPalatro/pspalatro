---
type: change
status: archived
area: project
tags: [chg, focus,list,static]
created: |
---

# CHG-1421-focus-list-static

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P4 of the #1333 stack, increment 1** (#1421) — the audit's U7, "a single global that any screen
which rebuilds it overwrites".

Reading before changing made it much smaller than the issue implied: **nothing outside `src/ui/ui.c`
reads `g_focus_list[]` for its contents.** The contact from other files was nine `g_focus_count = 0;`
resets, plus the host tests, which declared their own `extern` for both names and asserted traversal
order through the raw array.

## Approach

- Both definitions become `static` in `ui.c`; the `extern` declarations leave `ui.h`.
- The nine resets become `ui_build_focus_list(NULL)` — what a reset meant: the build resets the count
  as its first action and returns on a NULL root, leaving stale pointers exactly as the old code did.
- **Read access is now an API**: `ui_focus_count()` and `ui_focus_at(int)`. The tests assert the
  traversal order through those instead of through the storage — which is the better assertion
  regardless, and is the same rule the acceptance applies to screens.

The first attempt failed to link, and the failure was informative rather than annoying: `test_ui_tree`
had been reaching past the API. That is exactly what making the storage private is meant to surface.

## Tasks

- [x] The list and its count are private to `ui.c`; the externs are gone
- [x] All nine external resets go through the API
- [x] The host tests read the order through `ui_focus_count()` / `ui_focus_at()`
- [ ] Increment 2: the subpage helper stops naming screens (`ui_common.c:244-245`, `:281`)
- [ ] Increment 3 proper: `credits.c` declares only its nodes, demonstrated

## Verification

| what | result |
|---|---|
| mentions of the two names outside `ui.c` | 0 files (comments updated too) |
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, all suites passed |
| `git clang-format --diff` (22.1.8) | clean |

## Context sync

- [x] No — internal plumbing.

## Notes

- **The measurement changed the shape of the change.** The issue described a shared global screens
  overwrite; the code showed a private list that screens only cleared. Implementing the issue as
  written — a per-root list with ownership threaded around — would have added a mechanism for a
  problem that was already absent.
- **I said eight resets and there are nine**, and the assertion caught it: the transform refuses when
  the count disagrees with what it was told to expect, so the mistake surfaced as a stopped script
  rather than as a record claiming nine conversions while performing eight. Same discipline as the
  #1464 fix, now working as intended.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
