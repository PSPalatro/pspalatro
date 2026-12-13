---
type: doc
status: done
area: project
tags: [tests, input, menu]
---

# CHG-2030-menu-input-dispatch

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2030: the main-menu input surface is untested. `src/input/input_menu.c` holds
seven untested static handlers, two of which dominate —

| branches | lines | function |
|---:|---:|---|
| **24** | **124** | `game_input_update_menu_default` |
| **19** | **81** | `game_input_update_menu_settings` |

The risk is not coverage. The menu golden (`menu:0`) pins the **frame**, so a
handler that sends CROSS to the wrong sub-page, a focus step that skips or
double-steps, or a settings toggle wired to the wrong row all still draw a
correct-looking menu and pass it. Same class as #1783 (vouchers stocked,
slotted, buyable, never appearing) and #1784 (Coupon Tag registered, never
firing) — both shipped green because the visible artefact and the behaviour are
different things.

`test_input_menu.c` already covers the *destinations* — which `sub_stage` a
button lands on. It does not reach the dispatch logic inside these two
functions, which is where the branching is.

## Approach

Follow `test_input_rail.c`: both functions are `static`, so every case drives
the exported `game_input_update_menu()` with a real button press — the path a
player's d-pad takes. The new target reuses `INM`'s link set, so the real
`ui_build_main_menu()` builds the tree whose ids the CROSS table reads.

**Not a branch count.** Each branch was read and classified; only those where a
wrong answer is still a valid-looking value are asserted.

One finding worth recording, because a grep misleads on it: the CROSS table
reads `focused->userdata`, and `grep userdata src/ui/ui_menu.c` returns nothing —
which suggests the dispatch is dead code. It is not. `MK_BTN` passes `udata`
through to `ui_button()`'s **fifth** parameter (`ui.c:1148`), so the shipping
menu really does carry 100/200/300/400. The first contract test builds the real
tree and reads the ids back, so a change to that argument order fails here
instead of leaving the rest of the suite testing a table nothing reaches.

## Tasks

- [x] Read both functions branch by branch and classify each
- [x] Reuse `INM`'s link set rather than inventing a harness
- [x] Pin the CROSS userdata → sub_stage table, all 11 rows including both no-ops
- [x] Pin the highlight sync, including the NULL-focus arm
- [x] Pin the `nav_used` one-direction-per-frame guard
- [x] Pin settings: BOOL flip, INT wrap both ends, `vmax > vmin` both arms,
      `ref_ptr` NULL, and all four early returns
- [x] Mutation-test every pinned branch; fix the gaps the first pass exposed
- [x] Change record and INDEX row

## Verification

- [x] Build passes
- [x] Tests pass (`make test`)
- [x] Visual verification — not a UI change; the flows are driven headlessly
      through weak stubs and nothing is rasterised
- [x] Mutations: **25/25 caught, 0 survived** (16/24 on the first pass)

### Mutation table

Each row is a real edit to `src/input/input_menu.c`, applied to the shipping
source, rebuilt, and run. The source is restored after every mutant; the final
tree is byte-identical to main.

Attribution is **measured, not inferred**: `main()` takes an optional case name
and the harness runs each of the 14 cases in its own process, so "which test
caught this" is observed rather than guessed from banner order. That mattered —
an earlier evidence pass attributed an INT-wrap mutant to the BOOL test, a
plausible-looking wrong answer, and reported a hardcoded `process-death(139)`
for every row when the real mechanism was almost always an assert abort (134).

| # | Mutation | Catching test | Mechanism |
|---|---|---|---|
| 1 | CROSS 105 CHALLENGES → 250 CREDITS | `test_cross_dispatches_on_userdata` | assert-abort (134) |
| 2 | CROSS 350 STATS → 200 OPTIONS | `test_cross_dispatches_on_userdata` | assert-abort (134) |
| 3 | DISCORD 600 no-op → navigates to PROFILE | `test_cross_dispatches_on_userdata` | assert-abort (134) |
| 4 | TWITTER 610 no-op → navigates to STATS | `test_cross_dispatches_on_userdata` | assert-abort (134) |
| 5 | highlight sync dropped (always 0) | `test_highlight_syncs_from_focus_and_zeroes_when_unfocused` | assert-abort (134) |
| 6 | NULL-focus arm returns early (stale value kept) | `test_highlight_syncs_from_focus_and_zeroes_when_unfocused` | assert-abort (134) |
| 7 | `nav_used` guard dropped (LEFT and UP both navigate) | `test_one_nav_direction_per_frame` | assert-abort (134) |
| 8 | CROSS null-focus guard dropped | `test_cross_with_null_focus_is_inert` | **segfault (139)** |
| 9 | PLAY stops clearing `seed_cursor` | `test_play_resets_run_state` | assert-abort (134) |
| 10 | PLAY stops clearing `setup.active_tab` | `test_play_resets_run_state` | assert-abort (134) |
| 11 | CONTINUE stops arming the run-start cover | `test_play_resets_run_state` | assert-abort (134) |
| 12 | CONTINUE does not move input focus to BLIND | `test_continue_arms_cover_and_enters_blinds` | assert-abort (134) |
| 13 | START stops clearing the focus pointer | `test_start_opens_options_and_clears_focus` | assert-abort (134) |
| 14 | CIRCLE guard dropped (returns from MENU_DEFAULT too) | `test_circle_returns_from_subpages_but_not_from_default` | assert-abort (134) |
| 15 | settings INT left-wrap clamp instead of wrap | `test_settings_int_wraps_at_both_ends` | assert-abort (134) |
| 16 | settings INT right-wrap clamp instead of wrap | `test_settings_int_wraps_at_both_ends` | assert-abort (134) |
| 17 | settings `vmax > vmin` guard dropped (RIGHT arm) | `test_settings_int_degenerate_range_is_inert` | assert-abort (134) |
| 18 | settings `vmax > vmin` guard dropped (LEFT arm) | `test_settings_int_degenerate_range_is_inert` | assert-abort (134) |
| 19 | settings RIGHT on a BOOL stops flipping | `test_settings_bool_flips_both_directions` | assert-abort (134) |
| 20 | settings LEFT on a BOOL stops flipping | `test_settings_bool_flips_both_directions` | assert-abort (134) |
| 21 | settings `ref_ptr` NULL guard dropped | `test_settings_without_ref_ptr_is_inert` | **segfault (139)** |
| 22 | settings UP early return dropped | `test_settings_nav_returns_before_adjusting` | assert-abort (134) |
| 23 | settings DOWN early return dropped | `test_settings_nav_returns_before_adjusting` | assert-abort (134) |
| 24 | settings LB early return dropped | `test_settings_nav_returns_before_adjusting` | assert-abort (134) |
| 25 | settings RB early return dropped | `test_settings_nav_returns_before_adjusting` | assert-abort (134) |

**25/25 caught, 0 survived.** No survivor is being argued for: there is none.

**Two rows are weaker than the rest, and should be read as such.** Rows 8 and 21
are caught by a **segfault**, not an assertion — removing the `if (focused)` and
`!focused->ref_ptr` guards dereferences NULL. The suite does go red, which is
the point of the guard existing, but a crash says less about intent than a named
assertion does. `test_cross_with_null_focus_is_inert` and
`test_settings_without_ref_ptr_is_inert` also assert the benign path, so they are
not purely crash detectors — but the mutant is caught by the crash, and that is
the honest description.

### What the table does NOT cover

`game_input_update_menu_default` has 24 branches and `game_input_update_menu_settings`
has 19. This table is 25 mutants, not 43 branches, and the gap is deliberate:
these are the branches where **a wrong answer is still a valid-looking value**.
Not pinned, with reasons:

- **`audio_play_sfx` on navigation** — every call site in both functions plays
  `SFX_HIGHLIGHT` at `0.3f`. A case here pins a constant, and
  `test_input_menu.c` already stubs the function away.
- **`menu_sfx_nav`** (1 branch) — belongs to `game_input_update_run_setup`,
  outside this scope.
- **The `g_game_state.ui_anim.highlighted_item = 0` repetitions** inside the
  sub_stage branches (105, 200, 250, 350, 400, 500, 700) — these are the same
  assignment seven times. One case that mutates the 200 copy demonstrates the
  property; seven near-identical cases would pad the file without pinning a new
  behaviour, which is the thing #2030 warns against.

The remaining untested branches are plumbing of that shape: repeated field
resets, a `focused ? ... : 0` that is already pinned, and `else if` chains whose
discriminator is asserted. The number that matters is the table above, and it
should be read as what is actually pinned, not as a coverage percentage.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**Deliberately left alone.** `audio_play_sfx` on navigation is not pinned: every
call site in both functions plays `SFX_HIGHLIGHT` at `0.3f`, so a case would be
pinning a constant, and `test_input_menu.c` already stubs it away. The two
no-op branches (600 DISCORD, 610 TWITTER) *are* pinned, by asserting
`sub_stage` does not move — that is the only thing distinguishing them from a
missing branch, and they are the rows most likely to be "tidied" into something
real by mistake. `menu_sfx_nav` (1 branch) belongs to
`game_input_update_run_setup`, outside this scope.

`LAYER_UI` does not exist in this tree; neither target sets `screen_layer` for
the menu, so the fixture does not touch it.

The suite overrides `input_was_button_pressed` and `input_was_button_repeated`
with strong definitions to get two buttons in one frame. This is the same
technique `test_input_rail.c` uses for #1909, and it is why those two symbols
cannot be exercised through the shared stub alone.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
