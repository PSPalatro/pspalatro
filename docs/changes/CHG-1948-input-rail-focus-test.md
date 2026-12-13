---
type: change
status: done
area: test
tags: [chg, tests, input, coverage, focus]
created: 2026-10-01
---

# CHG-1948-input-rail-focus-test

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

#1930 measured host coverage at 53.9% across 20,726 lines / 94 files and named
`src/input/input_game.c` (13.2%) as the worst remaining gap — ahead of
`src/draw_ui.c` (5.0%). The input layer is the class of code no gate can see: a
human verifies input by *playing*, and neither `make pre-merge-check` nor the
golden frames touch it, because a wrong focus target changes no pixel.

#1948 asked for one file, one seam — the zone-to-node mapping — and named the
approach: link the real file, not a stub builder, the way #1933 and #1939 did.

## The seam

`src/input/input_game.c:8` — `sync_bottom_rail_focus()` maps
`g_game_state.input_state.input_focused_zone` to a node in `g_run_root` by
**hard-coded id**: 81 Rank, 82 Suit, 83 Play, 84 Discard. The other half of that
contract is `src/screen/ingame.c:250-277`, which assigns those same ids with
`ui_set_id()`. Nothing connects the two halves. A node id renumbered on either
side makes `ui_find_by_id()` return NULL, `target` stays NULL, the `if (target
&& …)` guard quietly skips, and focus stops following the input — with every
golden frame still matching, because no frame changed.

That is the rot the issue describes, and it is why the suite links **both** real
files: the real `ui_build_run_ui()` builds the tree the ids live in, and the real
`input_game.c` handlers move focus in it. Asserting against a stub `ui_find_by_id`
would have tested that a stub answered.

## Approach

`tests/unit/test_input_rail.c` (target `IRAIL_TARGET`), linked as
`test_input_rail.c` + the real `input_game.c`, `input_nav.c`, `ingame.c`,
`ui.c`, `sidebar.c`, `game_state.c`, `game_util.c`, `util_boss.c`,
`anim_track.c`, `juice_math.c`, `game_data.c` + `test_stubs.c`, on the
`IG_SRCS` link set plus the real input file.

Both `sync_bottom_rail_focus()` and `clear_tree_focus()` are `static`, so every
case drives an **exported zone handler with a real button press** — the path a
player's d-pad takes. Button injection is the bitmask `input_was_button_pressed()`
override from `test_input_matrix.c` (#1909), not the shared weak stub, so two
buttons can be held in one frame and one bit is consumed per match the way
`src/input.c`'s edge detector behaves.

All seven `sync_bottom_rail_focus()` call sites and all four
`clear_tree_focus()` call sites are driven. What the suite asserts:

- **The id contract.** For each rail zone, `ui_find_by_id(g_run_root, id)`
  resolves in the real tree, the node is visible, and its `userdata` is the
  focusable role that id is supposed to name.
- **Each zone focuses its own node**, and the `->focused` flag the draw path
  paints actually moves (not just the pointer).
- **Movement along the rail is exclusive** — leaving a node clears its flag, in
  both directions, so two nodes are never highlighted at once.
- **UP out of every rail zone** clears tree focus entirely (`g_focused_node`
  NULL *and* the flag off).
- **The entry from the hand zone** (DOWN → PLAY, the first call site and the one
  a player hits first), including the `GAME_STAGE_INGAME` gate on it: the same
  DOWN off a booster pack must go to the pack, not the rail.
- **The null-root case**: with `g_run_root` NULL the transition still happens and
  no node is touched, both for `sync_` and for `clear_`.
- **A non-rail transition leaves focus alone** (the switch's `default`), and
  **`no_input` suppresses every rail handler** — one case per handler shape
  (sort handlers wrap in `if (!no_input)`, play/discard return early).

### Two things the suite found, both recorded here

**The seam's one real weakness, and it is in the test, not the product.**
`sync_bottom_rail_focus()` can only clear the node `g_focused_node` points at.
With that pointer already NULL, a stale `focused` flag on some *other* node
survives every subsequent transition. The first version of the fixture set
`g_focused_node = NULL` without clearing the flag, leaked a highlight between
cases, and failed at `assert(play->focused == false)`. The fixture now un-focuses
explicitly and the reason is in a comment. This is a limitation of the
pointer-only bookkeeping, worth knowing; it is not reachable from the seven call
sites, each of which sets a rail zone immediately before syncing.

**`ui_sort_layer_walk()` is compiled out under `HOST_TEST`** — it lives in the
`#ifndef HOST_TEST` tail of `ui_builders.c`, so the real `ui_build_run_ui()`
cannot link without it. The suite provides the production insertion sort
verbatim (same shim, same reason, as `test_booster_open.c`), not a no-op: the
bottom-rail child order the suite looks ids up in depends on it.

## Tasks

- [x] `test_input_rail.c` over the real `input_game.c` + the real `ui_build_run_ui()`
- [x] Every bottom-rail zone's mapping, and the null-`g_run_root` case
- [x] All 7 `sync_` and 4 `clear_` call sites driven
- [x] Wire `IRAIL_TARGET` into `TEST_TARGETS` and add the build rule
- [x] Negative control, measured
- [x] `make test` green
- [~] `make pre-merge-check` — every step green **except one pre-existing,
      unrelated failure**. Step 0a (`scripts/check-unmerged-branches.sh`) fails
      with "28 branches with unmerged commits found". That is a pre-release
      audit of *remote branches* (`origin/saracens`, `origin/poles-updates`,
      `origin/issue/783-changelog`, …), it reads nothing from the working tree,
      and it fails identically on a clean tree: stashing this change and re-running
      it reports **29** unmerged branches, one more than with the change applied
      (this branch's own commits). All remaining steps pass: the clean full build,
      cppcheck, the card-render visual-test build, the per-file dev/profile build,
      `make test` (`77 PASS, 0 FAIL`, "All suites passed"), the memory budget
      (13379 KB free vs 11776 KB budget), host-test reachability, the doc corpus,
      the conflict-marker guard and the DISC_ID isolation guard.

## Verification

- [x] Tests pass (`make test`)
- [x] Negative control, measured in the worktree on `src/screen/ingame.c` and
      `src/input/input_game.c`, each mutation restored with `git checkout` and
      `git status --porcelain` re-checked empty of production changes after
      every one. **Nine of ten mutations caught**, all exit 134 (SIGABRT from
      `assert`), none a segfault and none a silent pass:

      | Mutation | Caught by |
      |---|---|
      | A. `ui_set_id(pb, 83)` → `930` (**builder** side renumber) | `FAIL: no node with id 83 in the real run tree (Play)` |
      | B. play-zone lookup `83` → `930` (**input** side renumber) | `HAND_DISCARD + btn left focus on 0x0, want node id 83` |
      | C. drop the `if (!g_run_root) return;` guard | `test_null_root_is_a_no_op_not_a_crash` |
      | D. drop "clear the node we left" | `FAIL: node 82 still focused after leaving it` |
      | E. `clear_tree_focus()` → no-op | `SORT_HAND_RANK UP left g_focused_node=0x…, node->focused=1` |
      | F. transpose ids 81 ↔ 82 (rank/suit swapped) | `SORT_HAND_SUIT + btn left focus on …, want node id 81` |
      | G. never set `target->focused = true` | `test_each_zone_focuses_its_node` |
      | H. drop the `GAME_STAGE_INGAME` gate on the hand→rail entry | `test_down_from_the_hand_enters_the_rail` |
      | I. `sort_rank` UP stops calling `clear_tree_focus()` | `SORT_HAND_RANK UP left g_focused_node=0x…, node->focused=1` |
      | J. discard RIGHT → wrong target zone | patch string did not match the file; not run. F already covers a wrong target id. |

      A and B are the pair the issue is actually about: the same renumber is
      caught whether it lands on the builder side or the input side, and A fails
      with a message naming the missing id.

- [x] **Coverage, measured** (`-fprofile-instr-generate` + `llvm-cov report`,
      per-suite, on `src/input/input_game.c`):

      | Suite | Lines | Functions |
      |---|---|---|
      | `test_input_matrix` (already linked the file) | 12.88% | 17.39% |
      | `test_input_rail` (this suite) | **16.20%** | **34.78%** |

      #1930's 13.2% is the whole-host-suite figure and is not directly comparable;
      these are per-target numbers for the two targets that link the file. The
      suite roughly doubles function coverage of `input_game.c` on its own, which
      is the honest claim — the file is 930 lines and 15 of its 23 functions
      remain unexecuted, so this is a real improvement and not the end of it.
- [x] Build passes (`make clean && make`) — the PSP toolchain was present in this
      environment, so Step 1 really built `EBOOT.PBP` rather than skipping:
      `✅ PASS: make clean && make`, and the deploy guard (`anim_frames.bin` must
      not ship) passed. The deploy warns that no `Balatro V0.11/game.love` is
      present, so no runtime boots here; nothing in this change needs one.
- [ ] Visual verification — no pixels changed, so not required. Pixel-level
      behaviour of the rail is deliberately not claimed; that needs a runtime
      (PPSSPP) and remains the golden tests' job.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

No production code is touched. `src/screen/ingame.c` and
`src/input/input_game.c` are byte-identical to `github/main` after the negative
controls were reverted (`git diff --stat` shows only `tests/unit/Makefile`).

Out of scope, as #1948 states: the #1766 scripted-input playthrough harness.
This is the cheap bounded slice of that gap; the harness is separate work with
its own design. In particular this suite does **not** assert anything about what
a full input sequence feels like to play — it pins the mapping and the guards,
and nothing about pacing, repeat rates or feel.

## See Also

- [[docs/README|Documentation Map]]
- [[CHG-1939-menu-draw-test|CHG-1939 — the menu.c coverage suite this follows]]
- [[HOME|Back to Home]]
