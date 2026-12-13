---
type: doc
status: done
area: project
tags: [chg, tests]
---

# CHG-2216-ubsan-bool-load

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

`make test` under UBSan on Linux reports a `_Bool` load of a non-0/1 value:

```
../../src/util_shop.c:60:14: runtime error: load of value 211, which is not a
valid value for type '_Bool'
    #0 game_util_get_joker_buy_price ../../src/util_shop.c:60
    #1 test_shop_pricing /tests/unit/test_game_shop.c:232
```

`struct Joker jk;` at `test_game_shop.c:229` is uninitialised stack memory. The test sets `type` and `edition`, then the price path reads `joker->rental` (`util_shop.c:60`) — whatever was on the stack. Reading a `bool` that is neither 0 nor 1 is UB.

Six locals across two functions share the shape: `jk` (229, 537), `tt` (240, 566), `pp` (246, 573).

## Why it was invisible

The Makefile's runner prints FAIL only on a non-zero suite exit code, and this suite exits 0 — the finding is reported separately as "the suite exit codes hid them". UBSan is also disabled on macOS by the Makefile's own comment (ASan broken on Darwin), so it never ran locally.

## Approach

Zero-initialise the six locals (`= {0}`). The test asserts *prices*; a garbage `rental` is not a value it means to exercise, it is noise that happens to be benign on most stack layouts.

## Tasks

- [x] Reproduce under UBSan on Linux
- [x] Zero-initialise the six locals
- [x] Verify on Linux with LeakSanitizer proven working

## Verification

- [x] Debian bookworm + gcc 12, `-fsanitize=address,undefined`
- [x] LeakSanitizer proven working against a deliberate leak first
- [x] Before: `load of value 211` · After: **0 runtime errors, 0 leaks, rc=0**
- [x] `make test` green on macOS

**Second finding from the same run, recorded here rather than fixed:** #2201 and #2202 (the two `test_menu_draw` / `test_challenges_screen` leaks) **do not reproduce** on current `main` — both run clean under a proven-working LeakSanitizer. They were filed against an older tree.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
