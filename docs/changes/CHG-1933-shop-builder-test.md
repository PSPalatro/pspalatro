# CHG-1933-shop-builder-test
type: doc
status: done
area: project
tags: [template]
---

# CHG-1933-shop-builder-test

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-30 |
| Last updated | 2026-09-30 |
| Owner | build agent |

## Context

Follow-up to #1930, from the per-function coverage map posted in its comment.
`ui_build_shop()` in `src/screen/shop.c` ran **0 of 290** instrumented lines from
any host suite — 290 of the 392 uncovered lines in that file, and the only place
in the two lowest-covered files where the untested lines are *logic* rather than
drawing.

It builds the whole shop tree: the sidebar spec, `ui_set_id(joker_zone, 430)`,
the zone geometry, and the counters carrying `userdata = 400`.

**Why it ran zero times.** No host suite called it. `test_draw_shop.c` drives the
draw path over a hand-built stub root, and its own comment (#1889) explains why
that is deliberate — a harness that forgets to set a root "links, runs, and
passes while observing nothing", so it asserts the precondition instead.
`test_shop_screen.c` links only the slot helpers. The builder is the level below
both, and the stub being a *good* harness is exactly why the builder needed one
of its own.

## Approach

A new host suite, `tests/unit/test_shop_builder.c`, wired as `SHTREE_TARGET`
alongside the existing shop targets. It links the **real** `shop.c` with
`test_draw_shop_stubs.c` — the same stub set `test_draw_shop` uses — so the
builder runs for real rather than being stubbed out.

What is asserted is not that a tree exists, but that the values **other modules
read back** survive:

| Contract | Consumer that breaks if it drifts |
|---|---|
| id 430 / 431, widths 214 / 88 | `game_shop_joker_bar_slot`, `game_shop_cons_bar_slot`, 6 sites in `game_draw_shop` |
| `content->margin[3] == 4` | right margin — "matches blind select and in-game" |
| `userdata` 400 / 410 | the tree walk in `ui_update_shop()`; the counters would keep their initial "0/5" text forever |
| `userdata` 150 / 151 | Reroll text + affordability colour; Next Round focus response |
| rebuild idempotence | the destroy-then-build path at the top of the function |

A renamed id compiles, links, passes every other suite, and then silently returns
NULL at runtime: the bar-slot helpers fall back to baked SVG coordinates and the
shop draws at the wrong offset. That is the regression class this closes.

## Tasks

- [x] Find every cross-module consumer (ids, userdata, margins) in `shop.c`
- [x] Write the suite against the real builder
- [x] **Honesty precondition first** — assert we observe a built tree, not a stub
- [x] Wire `SHTREE_TARGET`, its rule, and its `TEST_TARGETS` entry
- [x] **Three controls**, one per contract, all reverted
- [x] Record the 500/510 dead-branch finding without asserting on it
- [ ] `make pre-merge-check`

## Verification

- [x] `make -C tests/unit test_shop_builder` → `shop-builder: 42 node(s); ids
      430/431 and userdata 400/410/150/151 intact; rebuild idempotent`
- [x] `make -C tests/unit check-test-targets` — 85 suites, every one wired
- [x] Compiles warning-free under the suite's own `CFLAGS`
- [x] `nm` on the linked binary — `T _ui_build_shop`; neither stub file defines it
- [x] `python3 scripts/check-test-reachability.py` — no module lost reachability
- [x] **Controls**, each reverting to exit 0 afterwards:

  | Mutation | Result |
  |---|---|
  | `ui_set_id(joker_zone, 430)` → `4300` | exit 1, 3 failed checks |
  | `content->margin[3] = 4` → `0` | exit 1, 1 failed check |
  | `joker_counter->userdata = 400` → `401` | exit 1, 1 failed check |

- [x] `bash scripts/check-chg-record.sh`, `check-doc-index.py`,
      `check-context.sh` — green
- [x] **Coverage, measured:** `ui_build_shop` **0/290 → 287/290 (99.0%)**;
      `src/screen/shop.c` **15.70% → 36.18%**
- [ ] `make test`
- [ ] `make pre-merge-check`

## Context sync

- [x] Yes — updated:
  - [x] `tests/unit/Makefile` (SHTREE target, rule, TEST_TARGETS)
  - [x] `tests/unit/test_shop_builder.c` (new)
  - [ ] `docs/project/CONTEXT.md` (no key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (no skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (no build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (no layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**The honesty precondition is the first assertion, not a footnote.** Before
trusting anything inside the tree, the suite asserts it is observing the real
builder: `g_shop_root` is non-NULL, the tree has ≥20 nodes, and the root has
children. A stubbed builder would leave a one-node root, which a bare
`find_by_id` check could not distinguish from success. That is the #1889 failure
mode, one level down, and this file exists to prevent it.

**Two assertions in the first draft were wrong, and the source corrected them.**
It claimed the consumable zone was 214 wide — it is 88 (`shop.c:1107`), and the
two zones are deliberately different sizes. It also asserted zone height 72; the
node lays out at 62, because `w`/`h` are layout-derived rather than the literals
passed to `ui_vbox`. Width is now asserted exactly, since a swapped width is a
real layout regression. Height is not asserted at all: pinning it would test the
layout engine's arithmetic rather than the builder's contract, and would break
for reasons no shop regression explains.

**A dead-branch finding, recorded but deliberately not asserted.**
`ui_update_shop()` has branches for `userdata` 500 and 510 (the shop-panel
counters), but `ui_build_shop()` never assigns them — those two branches cannot
fire. The suite *reports* their absence in its output rather than failing on it,
because they are branches the builder does not currently feed, and asserting
either way would encode a guess. Worth a decision: assign them, or delete the
branches.

**One record per branch, which is why this is a new issue.** The earlier #1930
work already has a merged `CHG-1930-*` record, and `check-chg-record.sh` keys on
a record *added* by the branch (one issue = one worktree). Appending to the merged
record was the first attempt and the gate refused it, correctly.

**The first commit of this branch shipped the Makefile wiring without the test
file, and `make test` caught it.** A `git clean -fdxq tests/unit` run during the
coverage measurement deleted `test_shop_builder.c` while it was still untracked —
it had never been committed, so that command destroyed the only copy. The
subsequent commit therefore added `SHTREE_TARGET`, its rule, the `TEST_TARGETS`
entry and this record, but not the test itself, and `make` failed with
`No rule to make target 'test_shop_builder.c'`.

Two things are worth keeping from that. The gate did its job: `make pre-merge-check`
went red on a branch whose own diff looked complete, and the reason was a missing
file rather than a broken assertion. And **a destructive cleanup on a path with
untracked work in it is not safe just because the tree is "clean"** — `git status`
reported nothing precisely because the untracked file was gone. The file was
rewritten and the whole verification re-run, including all three controls.

A related false negative in the same session, kept here so the pattern is
visible: after restoring `src/screen/shop.c` with `cp`, `make` reported the
restored case as still failing. `cp` restores an older mtime than the object
files, so the target was not rebuilt. `make -B` was needed to see the true state.
"Reverted and still red" is worth suspecting as a stale build before it is
trusted as a real regression.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
