---
type: doc
status: done
area: project
tags: [chg, tests]
---

# CHG-2193-menu-nav-chain-test

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`tests/integration/save_states/README.md` documents `LEFT x2 -> CROSS : MENU ->
RUN_SETUP`. That recipe quits the game: `collection->nav_left = quit`
(`src/ui/ui_menu.c:308`) and CROSS on EXIT is `hal_kernel_exit_game()` (#1477).
The doc was corrected with a note rather than a measurement.

`test_input_menu.c` pins the destination of an *already-focused* PLAY
(`ui_focus_first_visible()` then CROSS). It does not pin what boot focuses, nor
that reaching PLAY is not a walk through EXIT. Every other screen's chain is
pinned by `test_collection_runinfo_focus.c`; the main menu's was not.

## Approach

New host suite `test_menu_nav_chain.c` (links the same sources as
`test_input_menu.c`, plus a stub for the one unresolved symbol), asserting the
three facts a player depends on:

1. **what boot focuses**, by userdata — measured on this branch, not inherited
   from a doc;
2. **PLAY is reachable** from the default focus within 3 d-pad presses, with no
   step landing on EXIT;
3. **the chain**, both directions, including `collection->nav_left == quit` so the
   #1477 mine cannot drift back into a recipe.

The suite walks the real tree (`find_ud`) rather than hardcoding child indices,
so a reorder of `ui_build_main_menu()` changes the answer and not the inputs.

Wired as `MNC_TARGET` in `tests/unit/Makefile`; `make targets` regenerated and
`check-test-targets` passes, so it runs under `make test`.

## Tasks

- [x] Measure the boot focus on `github/main`
- [x] Write the suite pinning focus, reachability, and the chain
- [x] Wire it into `tests/unit/Makefile` + regenerate `targets.mk`
- [x] `make check-test-targets` and `make test` green

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification (if UI change) — n/a, host-side suite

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
