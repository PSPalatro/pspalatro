---
type: doc
status: done
area: project
tags: [blinds, tests, coverage]
---

# CHG-2109-blinds-draw-real-path

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2109 reported that `tests/unit/test_blind_select.c` verifies nothing: it calls
`ui_blind_select_draw()`, which does not exist in `src/` — only a weak stub at
`test_stubs.c:9`. Its proof was to make `game_draw_blind_select()` in
`src/screen/blinds.c` draw nothing and watch all five cases still report OK.

That proof is reproduced here and holds. But the premise needs narrowing, because
**the screen is not entirely uncovered** — `test_blinds_builder` (BLB, #2032)
already links `src/screen/blinds.c` for real and covers `ui_build_blind_select()`
properly: the `ui_set_id()` contract, boss-row shape, focus reachability, the
baked-texture fork.

The real gap is one line down from where the issue looked. BLB also weak-stubs
the draw function itself (`test_blinds_builder.c:70`), so:

| | covered? |
|---|---|
| `ui_build_blind_select` | yes, by BLB |
| **`game_draw_blind_select`** | **no — weak-stubbed** |

So the 874-line file's most behaviour-carrying half had no host coverage: the
frame clock, the boss glow gate, the baked panel overlays, `ui_draw()`.

## Approach

New target `test_blinds_draw` (BLD), same link set as BLB plus the real draw
call. Assertions are on **observable output** — counts of geometry reaching the
graphics layer — so a screen that draws nothing is a count of zero and fails.

The `graphics_*` entry points are counted rather than linked: `draw_core.c` needs
the PSP GPU, and what this screen is judged on is the draw *list*, not the pixels.
`draw_screen_chrome()` is counted the same way to distinguish "chrome asked for"
from "chrome skipped".

`ui_draw()` is deliberately **not** stubbed — it is real in `ui.c`, already on
the link line. Defining it locally collided at link time and, more importantly,
would have thrown away the thing worth proving.

## Tasks

- [x] Reproduce #2109's mutation against the existing suite (green, as reported)
- [x] Narrow the premise: the builder IS covered, the draw is not
- [x] Add `test_blinds_draw` linking the real `src/screen/blinds.c`
- [x] Assert on counts: geometry emitted, chrome calls, clock advance, boss glow
- [x] Pin the `#1334` NULL-root early return as the one case where zero is correct
- [x] Build the mutation table (4 mutations) and drive it to 4/4 caught
- [x] Prove the suite FAILS against the pre-fix source in a clean `--detach` worktree

## Verification

- [x] Build passes (`make`) — exit 0
- [x] Tests pass (`make -C tests/unit all`) — exit 0, 103 suites
- [x] Visual verification — N/A; no UI change. `src/` is untouched, so no frame
      moves and no golden is affected.

### The suite fails against the code it claims to pin

A test that passes against the code it pins is not coverage. Verified in a clean
`git worktree --detach` at `github/main` with the test wired in and **`src/`
unmodified**, then mutating `game_draw_blind_select()` to return immediately:

| suite | screen draws nothing |
|---|---|
| `test_blind_select` (existing) | **exit 0 — "All tests PASSED"** |
| `test_blinds_draw` (new) | **exit 134** — `assert(g_chrome_calls == 1)` fails |

That side-by-side is the whole point: the old suite's five green lines are
reproduced exactly, and the new one refuses them.

### Mutation table — `tests/unit/mutate_2109.sh`

| Row | Mutation | Exit | Verdict |
|-----|----------|------|---------|
| C0 | control, unmutated | 0 | passes as required |
| M1 | `game_draw_blind_select()` draws nothing (#2109's own mutation) | 134 | CAUGHT |
| M2 | the `#1334` NULL-root guard removed | 134 | CAUGHT |
| M3 | boss glow gate inverted | 134 | CAUGHT |
| M4 | frame clock increment removed | 134 | CAUGHT |
| restore | `src/screen/blinds.c` restored, `cmp`-verified | 0 | byte-identical |

Run twice, in this worktree and in the detached pre-fix tree: 4/4 both times.
The script force-removes the binary before each rebuild — a stale binary reports
the *previous* mutation's verdict, which is how a mutation table silently
green-lights itself.

**The script also had a false-green bug, found by the detached run.** In the
detached worktree the build failed on every row, yet the table printed
"all four mutations caught" and exited 0. The cause was
`build || { printf ...; return; }`: that `return` exits `row()` only, leaving
`FAILED=0`, so a harness that could not compile at all read as a clean sweep. It
is now

```sh
if ! build; then
  printf "%-22s BUILD FAILED -- cannot judge this row\n" "$name"
  FAILED=1
  return 0
fi
```

and the fix is verified by breaking the build on purpose: five `BUILD FAILED --
cannot judge this row` rows, `RESULT: at least one row did not behave as
required`, **exit 1**. A mutation table that cannot tell "the mutation was caught"
from "the harness is broken" is worse than no table, and this one did exactly
that until the detached run exposed it.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/ARCHITECTURE.md` — not needed; no layer or key-path change
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**`test_blind_select` was left in place, deliberately.** #2109 offered "link the
real screen or delete the suite." Deleting it was rejected: its five cases do
still exercise `ui_menu`'s focus bookkeeping against the stub, and the file is
the natural home if `ui_blind_select_draw()` ever returns as a real entry point.
The gap is now covered rather than papered over, so removing it would lose a
little for no gain. Worth revisiting if it stays stub-bound.

**Five weak stubs were needed that BLB does not have**, and the reason is
instructive: `ui_update_blind_select()` (called from the draw at `blinds.c:777`)
references `juice_scale_mod`, `game_get_ante_base_score`,
`game_util_boss_warning_epoch`, `game_util_get_blind_name` and
`g_tags_tex_coords`. BLB links the same sources without them because
`--gc-sections` strips `ui_update_blind_select` — it is never called. Calling the
real draw keeps it alive and the linker then wants all five. Same link line,
different reachability.

Three things I got wrong on the way, all recorded because each cost real time:

- **The baked panels are textured quads, not solid ones.** The first version
  asserted `n_solid_quad + n_rounded_quad > 0` and failed against correct
  source; `blinds.c:855` draws them with `graphics_draw_quad`. Counting only two
  of the three graphics kinds made a working screen look broken.
- **The overlays are gated on `g_tex_handles[...] >= 0`** (`blinds.c:805`).
  BLB drives those handles to `-1` — the absent state — because it tests the
  builder's shape fork. This suite needs them *present*, and set before the
  build, or the screen correctly emits nothing.
- **`g_blind_reveal_tick` is file-static** in `blinds.c`. I wrote a test around it
  and dropped it rather than changing production code to be testable. The frame
  clock that *is* observable, `ui_anim.menu_ticks`, carries the assertion.

Also: `graphics_color_with_alpha()` is `static inline` in `graphics_api.h:14`, so
it is not an external symbol at all — defining it in a test is a compile error.

**The rescue branch was not landed, and could not have been.** This work was
committed as a preservation commit on `rescue/2109-blinds-draw-real-path-wip`
after its session died, and that branch also carried a stale worktree's version
of two files: `tests/unit/Makefile` (95 lines changed, **-84**, deleting the
`_SRCS`/`_TARGET` blocks of ten unrelated suites including `SHFOCUS` and `SPF`)
and `docs/changes/INDEX.md` (15 lines changed, removing eight rows for issues
this branch never touched). Landing it would have broken `make test` for a
tenth of the suite and deleted other people's records.

So the branch was rebuilt from `github/main` instead: the three new files were
re-applied, and the two generated/edited files were **re-derived** — the
Makefile block re-inserted and `targets.mk` regenerated by `gen_targets_mk.sh`,
and the INDEX row appended rather than restored. The suite count is 103 against
main's 102, which is what makes the regeneration trustworthy: the rescue's copy
would have taken it to 93.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]