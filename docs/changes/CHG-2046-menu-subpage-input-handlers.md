---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2046-menu-subpage-input-handlers

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2030/#2037 pinned `game_input_update_menu_default`, the 124-line main-menu
dispatcher, in `src/input/input_menu.c` (948 lines). Four more handlers in the
same file were untouched: `game_input_update_profile`, `game_input_update_challenge_select`,
`game_input_update_high_scores` and the static `game_input_update_menu_settings_cross`.

**Both cheap detection methods say these are tested, and both are wrong.** A name
grep hits `test_input_menu` and its `.dSYM` artifacts — because the suite *links*
`input_menu.c`, the symbols exist in the binary whether or not any test calls
them. The link line proves the file is reachable, not that these four run. They
appear **zero** times in test *source*. Read, they are genuinely unpinned.

They are the #2040 class: focus routing on screens the player uses constantly,
whose sub-pages have no golden (#2038), so nothing about them has visual evidence.

## Approach

Extend the existing `test_input_menu.c` suite (the #2037 harness) rather than
starting a new one. **No `tests/unit/Makefile` change was needed**, so the
shared-list collision this file has seen four times this session (#2037, #2039,
#2042, #2044) does not arise: `INM_SRCS` already links the real
`src/input/input_menu.c` to this target, so the handlers were always reachable.

Three of the handlers are non-static and are called directly; `settings_cross` is
`static`, so it is reached through `game_input_update_menu` with
`sub_stage == MENU_SETTINGS` (:933-934).

Each handler is pinned on the three axes the issue asks for — traversal,
no-escape, bounds — as behaviour, not implementation detail.

## Tasks

- [x] Confirm by BOTH methods that the four handlers are untested, and read the
      source where the two disagree (they do: grep hits the binary, source has zero)
- [x] Extend `test_input_menu.c` rather than adding a target — no Makefile change needed
- [x] `game_input_update_profile`: traversal over all 4 rows + wrap at both ends;
      the Close row is not a profile (the `:443` / `:445` pairing)
- [x] `game_input_update_challenge_select`: all 20 rows visited once, wrap at both
      ends, CROSS carries the selected index into range
- [x] `game_input_update_high_scores`: `no_input` short-circuit, and the no-escape
      form (CIRCLE with no input must not leave the screen)
- [x] `game_input_update_menu_settings_cross`: null-focus guard, and that the node
      activated is the one that owns focus (both of two)
- [x] Routing at :929-932: MENU_DEFAULT / RUN_SETUP / RUN_SETUP_START do not take
      the settings activation path
- [x] 14 mutations, each reverted and `cmp`-verified


## Verification

All 15 new assertions pass; the suite is green before and after.

| handler | what is pinned |
|---|---|
| `profile` | DOWN visits rows 0,1,2,Close exactly once; UP from 0 wraps to Close; CROSS on Close leaves `g_settings.profile` unchanged at 0; CROSS on row 2 sets it to 2, in range |
| `challenge_select` | 20 DOWNs from 0 return to 0 (never 20); UP from 0 wraps to 19, never -1; all 20 rows visited exactly once; CROSS carries row 7 into `challenge_index` |
| `high_scores` | `no_input=true` ignores CIRCLE and stays on the screen |
| all three | `no_input=true` ignores directional input; highlight unmoved |
| `settings_cross` | no focused node → nothing activated (the `:769` guard); focused node → *that* node activates; after DOWN the *new* focus activates |
| routing | MENU_DEFAULT with a node focused does not take the settings path; leaked CROSS on RUN_SETUP (save, `hl==1`) and on RUN_SETUP_START reaches neither the settings nor the load-run path |

### Mutation table — 14 mutations

| # | mutation | result |
|---|---|---|
| P1 | `profile` DOWN loses the wrap (clamp not modulo) | caught |
| P4 | `profile` UP loses the wrap | caught |
| P2+P3 | Close row falls through **and** the CLAMP widens (together — either alone is equivalent) | caught |
| C1 | `challenge_select` bottom wrap removed (index runs past the last row) | caught |
| C2 | `challenge_select` top wrap removed (index goes negative) | caught |
| C3 | `challenge_select` CROSS drops the selected row | caught |
| N1 | `profile` `no_input` short-circuit removed | caught |
| N2 | `challenge_select` `no_input` short-circuit removed | caught |
| N3 | `high_scores` `no_input` short-circuit removed | caught |
| S1 | `settings_cross` null-focus guard removed (#2040's exact shape) | caught |
| R4 | routing: every non-DEFAULT stage takes the settings activation | caught |
| **R2** | routing: `RUN_SETUP` exclusion at :931 dropped | **survived — equivalent mutant, see below** |
| **R3** | routing: `MENU_DEFAULT` exclusion at :930 dropped | **survived — equivalent mutant, see below** |
| S2 | `settings_cross` activates the parent instead of the focus | build-fail (`UINode.parent` is not a `UINode *` here); superseded by R4, which changes which node activates and is caught |

Every mutation was reverted and the restore `cmp`-verified against the pre-mutation
file.

### The two survivors are equivalent mutants, not test gaps

Both exclusions in the `:929-932` guard are **unreachable in effect**, which is
why no test can catch their removal:

- **`RUN_SETUP` / `RUN_SETUP_START` (:931-932)** — `:861-864` already dispatches
  `game_input_update_run_setup()` and **returns** for both stages, long before
  `:930` is evaluated.
- **`MENU_DEFAULT` (:930)** — no early return, but `:917` calls
  `game_input_update_menu_default()`, which **consumes** the CROSS press at
  `:572` (`input_was_button_pressed` clears `g_test_button_pressed`,
  `test_stubs.c:253`), so by `:933` there is no press left to act on.

So the `:929-932` guard is defence-in-depth against a future refactor that removes
an early return — not load-bearing today. That is worth stating rather than
papering over: the comment at `:926-929` describes a real hazard, and the code
carries a redundant belt to it. **No production change is proposed** — the guard
is correct, it is only currently redundant, and deleting it would be removing
defence against a regression the comment explicitly warns about.

Three test-side corrections were needed to get honest results, and each was a
defect in the test rather than in the code:

1. `assert(profile < PROFILE_COUNT)` did not catch a widened CLAMP, because the
   CLAMP at `:445` sits *inside* the `hl < PROFILE_COUNT` branch and is never
   reached with `hl==3`. Now asserts the profile is **unchanged**, and P2+P3 are
   mutated together — either alone is equivalent.
2. The `RUN_SETUP` case watched `g_activated_node`, but that path calls
   `menu_cross`, not `settings_cross`. Rewritten around the documented
   precondition (save data + `hl==1`) and the real failure (jumping to BLINDS).
3. The `MENU_DEFAULT` case had no focused node, making it **vacuous** — both paths
   no-op. Now asserts a node is focused first.

A fourth was a bug in the mutation harness, not the tests: the first batch reused a
stale binary after a build-fail and reported C1 as a false survivor. Re-run with
`rm -f` on the binary before every build, C1 is caught.

- [x] `make -C tests/unit test_input_menu && ./test_input_menu` — green
- [x] 14/14 mutations attempted, 12 caught, 2 proven equivalent
- [x] `make test` — all suites passed
- [x] `make pre-merge-check` — green
- [x] No `tests/unit/Makefile` change; `make check-test-targets` unaffected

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
