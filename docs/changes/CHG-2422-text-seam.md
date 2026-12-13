---
type: doc
status: done
area: project
tags: [change]
---

# CHG-2422-text-seam

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Node text is a fixed 64-byte buffer (`UI_NODE_TEXT_LEN`) written through
`ui_set_text`, with truncation counted and a special-cased ref-buffer alias. All
three concerns were reachable only through `ui_set_text` in `src/ui/ui.c`, with no
interface a test could target and no header that owned the contract — so the
boundary and overflow semantics were observed indirectly through builders, and a
truncation or aliasing change could drift while the suites stayed green.

## Approach

Extract the seam as `ui_text_set()` and declare it in a new `src/ui/ui_text.h`,
which is the map of the contract: the bounded copy, the ref-buffer alias rule, and
truncation reporting. `src/ui.h` includes the seam header (so every existing
`ui_set_text` caller keeps working); `ui_set_text` becomes a one-line forwarder,
deleted in #2423 with the last caller. The bound gets one owner,
`ui_text_capacity()`, so a caller that must stage a string asks the seam instead of
knowing "64". Node text stays node-owned (#1335) and direct reads of `node->text`
are untouched. The implementation stays in `ui.c` — seams before moves — so this
change carries no build wiring and no behaviour change.

New suite `tests/unit/test_text_seam.c` links the real `ui.c` and exercises the
seam's observable outcomes: source-clobber ownership, a string of capacity-1 fitting
whole, an over-long string truncating to the prefix and counting, reusability after
truncation, NULL node/text, and the alias re-point. It never names `text_buf`.

## Tasks

- [x] `src/ui/ui_text.h`: the seam interface + contract, including the bound owner
- [x] `src/ui/ui.c`: `ui_text_set()` owns the copy/alias/report; `ui_text_capacity()`;
      `ui_set_text()` forwarder
- [x] `src/ui.h`: include the seam header, drop the duplicated declarations
- [x] `tests/unit/test_text_seam.c` + Makefile block + regenerated `targets.mk`

## Verification

- [x] Tests pass — `make -C tests/unit run` green (incl. the new `test_text_seam`)
- [x] PSP build — `make` (unity build picks up the header; no new source file)
- [x] `git clang-format --diff --commit github/main -- src/ tests/` clean
- [x] `make check-docs` green
- [x] Behavior unchanged: same limit, same truncation policy, same `LOG_WARN`;
      goldens deliberately not re-recorded

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed (the seam header carries
      the contract; no key path, skill, or architecture doc changed)

## Notes

- The alias case (`s == n->text_buf`) is a guard, not a behaviour: it makes the
  ref-based refill a re-point instead of a self-copy. The test pins the outcome
  (content and count unchanged); the Linux ASan lane is the detector for the
  self-copy UB class the guard avoids.
- `ui_text_capacity()` is deliberately a call and not a macro: it is the only place
  a caller can learn the bound, and it moves with the storage if the storage moves.
- Staged migration matches ADR-0002: one scheme (the seam) plus a documented
  forwarder; #2423 removes the forwarder when the last builder moves.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
