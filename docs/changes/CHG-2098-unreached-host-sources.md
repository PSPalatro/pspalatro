---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2098-unreached-host-sources

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2098 measured which host-compilable `src/*.c` files reach no unit-test target,
and produced a ranked list. It was explicit that this is a ranked list rather
than a work order, that **the measurement, not the judgement about which files
deserve a test, is the trustworthy part**, and that a measured "not worth a host
test, because X" is as much a deliverable as a test — the thing that stops this
being an open-ended sweep.

Two properties decided where to start. `src/graphics.c` is the largest uncovered
host-compilable file, and the first task is a one-command check of whether it
compiles on the host at all rather than a day of scoping a test for something
unbuildable.

## Approach

**1. `graphics.c`: measured, then waived — with the blocker named**

The check is three commands, not a day:

```
$ gcc -Wall -I src -I build -DHOST_TEST -c src/graphics.c
src/graphics.c:11:10: fatal error: 'stb_image.h' file not found
```

`stb_image.h` lives in `~/pspdev/psp/include`, which resolves it. Then:

```
$ gcc ... -I ~/pspdev/psp/include -DHOST_TEST -c src/graphics.c
src/graphics.c:42:8:   error: redefinition of 'Vertex'
src/graphics.c:933:5:  error: call to undeclared function 'sceGuEnable'
src/graphics.c:933:17: error: use of undeclared identifier 'GU_TEXTURE_2D'
...
20 errors
```

**80 direct `sceGu*`/`sceGe*` call sites and zero `#ifdef HOST_TEST` guards in
the file.** It is a PSP GPU translation unit. (The `Vertex` redefinition at :42
is downstream of the same thing and not worth separating.)

**Waived: `graphics.c` cannot be host-tested without a port, and the port is
larger than the test.** Every pixel-touching call site is in the same file, so
there is no seam to link the non-GPU half against. Recorded here rather than
filed as a separate issue: making `graphics.c` host-compilable is a porting
decision with its own cost, not a test-writing task, and #2098 asked for a
disposition rather than an escalation.

**2. Two files tested, at the small end where a test is proportionate**

`ui_challenges.c` (133 lines) and `game_loop.c` (154) both compile clean on the
host, so both got real suites linking the real file. Both are screens/loops
whose contracts are invisible in a frame.

- **`test_challenges_screen`** (CHAL) — the row list's completeness and tag
  identity, every focus stop's size and on-screen extent, the select callback's
  six-write contract, rebuild idempotence, both updater guards, the back button.
- **`test_game_loop`** (GL) — the two stage-gated juice clocks, the call order
  the source's own comments claim, the counter cadence, `no_input` propagation.

**3. The reachability measurement is committed, not quoted**

`scripts/measure_reachability.py` reproduces the number and **screens the
issue's claim** rather than restating it. Measured on this branch against
`github/main` (`9241e38f`):

| | `github/main` | this branch |
|---|---|---|
| reached by a target | 74 | 77 |
| **reached by NO target** | **21** | **18** |

Closed by this change, exactly: `src/game_loop.c`, `src/input.c`,
`src/ui/ui_challenges.c`. **Newly unreached: none.** (`input.c` arrives as a
dependency — see Notes.)

The script carries the same discipline the issue applied to itself:

- **A positive control runs first.** `audio.c` must appear in the seed set or the
  script prints `POSITIVE CONTROL ... FAIL - THIS MEASUREMENT IS VOID`. A
  measurement that cannot say it is wrong is not a measurement.
- **Unity inclusion is resolved to a fixed point.** `util_joker.c`, `util_deck.c`
  and `util_cards.c` are unity-included from `game_util.c`, which is exactly the
  error the issue documents.
- **Make indirection is resolved too — and that was a bug in the first draft.**
  `AE_SRCS = ... $(EVENTS_CHILDREN)` yielded no seeds for that expansion, so
  eleven `events_*.c` files read as unreached when four suites link every one.
  That is the same class of error the issue corrects, committed by the
  measurement meant to fix it.

## Tasks

- [x] Take `src/graphics.c` first: determine whether it compiles on the host —
      **it does not** (20 errors, 80 `sceGu`/`sceGe` sites, 0 `HOST_TEST`
      guards); waived with the blocker named
- [x] `game_loop.c` — real suite, 5 cases / 32 checks
- [x] `ui_challenges.c` — real suite, 7 cases / 175 checks
- [x] Commit the reachability measurement so the number is reproducible, with a
      positive control and unity + make-indirection resolution
- [x] Record the disposition of the remaining files rather than leaving the list
      open-ended
- [x] Prove each test bites by mutation, with a control row per suite first

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable, and the reason is the argument for
      both suites: a tag collision, a wrong-deck start, a stale splash timer, a
      juice clock running in the wrong stage and a route that fires a frame late
      are all invisible in a frame. No golden could catch any of them.

### What is pinned, per file

**`src/ui/ui_challenges.c`** — `test_challenges_screen`, 7 cases, 175 checks.

| test | asserts |
|---|---|
| `test_the_builder_actually_ran` | the REAL builder ran: panel non-NULL, ≥2 children, ≥2 focus entries — stated first, because with a NULL panel every later assertion compares against nothing |
| `test_list_is_complete_and_tags_unique` | `"ch_list"` holds exactly `CHALLENGE_COUNT` (20) children; every tag in range, distinct, and every row carrying an activation callback |
| `test_every_focus_stop_is_usable` | 21 focus entries (20 rows + back button); each non-zero-sized and on-screen; something focused on entry, and it is the first |
| `test_select_starts_the_tagged_challenge` | all six writes of the select callback, driven on tag **7**; then tag **12**, so the callback reads the node's tag rather than latching an index |
| `test_rebuild_is_idempotent` | rebuild preserves row and focus counts **and `ui_pool_get_used()` does not grow** |
| `test_updater_guards_hold` | each guard isolated (see below); publishes the focused node's **tag**; exactly one row yellow |
| `test_back_button_returns_to_menu` | back is on the panel, not in the list; fires it and it returns to menu without restarting a run or leaving `challenge_active` set |

**`src/game_loop.c`** — `test_game_loop`, 5 cases, 32 checks. A recording call
log, because the contract here is order.

| test | asserts |
|---|---|
| `test_sustain_is_gated_to_ingame` | `joker_sustain_tick` runs on no stage but `INGAME`, once on `INGAME`, at `t ≈ ticks/60` |
| `test_redeem_is_gated_to_shop` | same for `voucher_redeem_tick` and `SHOP`; the two gates **independent in both directions** |
| `test_call_order_is_the_documented_one` | automated events before the route (#1334); input before the boss warning (#1539); input before the route; both see the same counter; the counter incremented last; one `debug_log_frame_start` per frame carrying the pre-increment value |
| `test_counter_and_input_log_cadence` | +1 per frame; the `%3` gate rejects a frame it should not log; a held button logs nothing; the logged mask is the EDGE, not the held value |
| `test_no_input_propagates_and_gates_freeze` | `no_input` keeps the card freeze (on any stage); an accepted frame releases it |

### Disposition of the rest — what is deliberately not tested

| file(s) | disposition |
|---|---|
| `src/graphics.c` (1782) | **waived**: 80 unguarded `sceGu`/`sceGe` calls, no seam. Porting it is a decision, not a test. |
| `debug_log.c`, `debug_log_cats.c`, `debug_log_render.c`, `debug_state_dump.c`, `debug_warp.c`, `archive.c`, `callbacks.c` (7) | **waived as a group**, as #2098 permitted. Logging and debug-state plumbing: what a test would assert is that a log line is formatted a particular way, which tests the formatter rather than the game and rots the moment a field is added. One reasoned decision beats seven token tests. |
| `draw_deck_info.c`, `draw_hints.c`, `draw_stage_bg.c` | **deferred, not waived**: draw helpers, and the project's established answer for draw paths is a recording stub set plus call-trace assertions (`test_draw_shop_stubs.c`). Genuinely worth doing, and a coherent separate piece — three files, one stub set. Left for a follow-up rather than half-done here. |
| `dbg_mem.c`, `font_legacy_data.c`, `mem_measure.c`, `test_runner.c`, `main.c`, `ui_cashout.c`, `ui_settings.c` | **out of scope for a unit target**: entry points, the toolchain's own allocator shim, and a font data blob. Not ranked by #2098; listed so the residual 18 is not read as "18 files waiting". |
| `screen/stats.c`, `screen/blinds.c` | **not touched** — owned by other issues. |

### Mutation table

Script: `tests/unit/mutate_2098_unreached.sh`. Each row edits one source, fully
rebuilds the suite that links it, and requires a failure. **A build failure and
a signal death are reported as their own verdicts** — neither is a kill — and
**a control row runs first for each suite**, because every other verdict is "the
suite failed" and without the control a broken harness reads as a real kill.

Totals across 42 mutation rows, from a clean run on this branch:

| verdict | count | meaning |
|---|---|---|
| killed | **42** | the suite failed, with a message naming the defect |
| survived | **0** | — |
| crashed | 0 | — |
| build-fail | 0 | — |
| no-op | 0 | — |

**Getting to 42 took four passes, and the failures were in the tests, not the
mutations.** This is the part worth keeping: a mutation table that reports a
tally without reporting how many rows were *discarded as invalid* is
indistinguishable from one that was written once and worked.

| pass | killed | survived | what changed |
|---|---|---|---|
| 1 | 32 | 8 | — |
| 2 | 39 | 2 | controls fixed; the vacuous assertions closed (below) |
| 3 | 38 | 1 | cadence case rebuilt around a fresh edge per frame |
| 4 | **42** | **0** | the last survivor was an invalid row, not a weak test |

Eight survivors, every one a real gap:

1. **Both controls survived**, which voids the entire table until they pass.
   They neutered `if (!panel) return;` — a guard that only fires when the
   builder returns NULL, so on correct source the edit changed nothing and the
   suite still passed. *A control that passes proves nothing.* They now invert a
   real assertion.
2. **`selected_back` / `splash_ticks` asserted `== 0`** while `reset_state()`
   memsets `g_game_state`, so both were already 0 — the assertion passed whether
   or not the callback ran. Both are now poisoned to non-zero first.
3. **The `tag` vs `focus_id` mutation, and the dropped highlight, shared one
   cause.** The case scanned for a row whose tag differs from its focus_id,
   found none — `ui_build_focus_list()` assigns `focus_id` in traversal order
   and the rows are the first focusable nodes, so `tag == focus_id` on *every*
   row — and took an early return that **also skipped the colour check below
   it**. The tag is now perturbed to a sentinel no `focus_id` can take.
4. **The `%3` gate and the inner `if (pressed)`** were both invisible because
   `pressed` was 0 on nearly every frame: the edge is snapshotted by
   `input_update()`, so after the first frame there was no new edge. The case
   now establishes a fresh edge on **every** frame and counts what reached the
   log — six frames, two admitted, as the gate requires.

And two rows were themselves invalid, which the script reported honestly rather
than counting as coverage:

- A GL control anchor that no longer matched after an edit (`MUTATION-NOOP`).
- The boss-warning ordering row moved the call *down* into the `%3` block, which
  leaves it **after** input — the contract genuinely holds, so the suite was
  right to pass. The row now moves the call *before* `game_input_update()`,
  which is what "one frame stale" actually means.

**A third bug was in the script's own final check**, and it is the reason this
section is longer than usual. It reported `re-run FAILED (source not restored)`
for both suites while `git status` showed the sources unmodified and both suites
exited 0 by hand: `make` is a no-op when the binary is newer than its sources, so
it re-ran a stale binary left behind by the last mutation row. The check that
says "did this run leave the tree usable" must not be able to fail on a stale
artifact — it now removes the binary first to force a real rebuild. A gate that
reports a false failure trains you to ignore it.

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

`input.c` is on #2098's unreached list and this change reaches it **as a
dependency, not as work**: `g_pad` / `g_last_pad` are *defined* there
(`src/input.c:4`) and `game_loop.c` reads both for its edge decode, so a stubbed
pair would have made the cadence assertions vacuous. GL links it for real.

Writing that suite also corrected a wrong assumption in the test, not the
source: the edge snapshot is taken by `input_update()` (`src/input.c:282`), not
by `game_input_update()`, and `input_update()` reads the pad *from the HAL*. The
suite therefore sets `g_pad` after calling `input_update()`, and the "held button
logs nothing" case depends on calling `input_update()` again — which is the real
contract, since with a stale snapshot the same press reads as a new edge every
frame.

`ui_update_challenges()` was **declared nowhere**: `src/ui/ui_challenges.h` had
only `ui_challenges_draw()`, so the overlay path's per-frame entry point was
reachable only by re-declaring it, and nothing in the tree type-checked its
signature. Added to the header.

`ui_challenges.c` also needed `ui_common.c` (the `ui_create_subpage_*` helpers)
and `challenge.c` (the real `g_challenges[]` table), both linked rather than
stubbed for the same reason as `input.c`: the tree under test is assembled *from*
that table, so a stubbed one makes every row assertion vacuous.

**Unverified:** nothing was run on PSP or in PPSSPP. Both suites are host-side
structural assertions over builders, callbacks and call order; neither touches a
rendering path, and neither substitutes for playing the screens.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
