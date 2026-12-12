---
type: doc
status: done
area: project
tags: [build, worktrees]
---

# CHG-2627-clean-worktree-all

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

`make -C tests/unit all` failed in a **fresh worktree that had all its art**. A new
worktree has no `build/`, and `build/generated/tex_geometry.h` — the authored-size
header from #2513 — is written only by `tools/build_textures.py`. Nine host suites link
`src/ui/sidebar.c`, which `#include`s that header, and `tests/unit/Makefile` declared no
edge to it, so make compiled them with nothing to compile against:

```
../../src/ui/sidebar.c:7:10: fatal error: 'generated/tex_geometry.h'
#include "generated/tex_geometry.h"
         ^~~~~~~~~~~~~~~~~~~~~~~~~~
1 error generated.
make: *** [test_blinds_builder] Error 1
```

The art was present and correct; the graph was wrong. `tex_manifest.h` had carried an
edge since #2087, `tex_geometry.h` had none, so the failure looked like a broken tree
rather than a missing prerequisite. Worktrees are how this repository works — every
agent and every ticket gets one — so this was a tax on every session.

Reproduced in `.worktrees/fix-2627` cut from `origin/main` (`c0e09b7f`), first command
after `git worktree add`: exit 2 after 10 s, the error above.

## Approach

Four small edits in `tests/unit/Makefile`, plus a control.

1. **The edge, per suite.** The ten link sets that compile `src/ui/sidebar.c` (BLB, BLD,
   CO, IG, IRAIL, SBD, SEQ, SHOPSCR, SHTREE) or `#include` the header directly
   (`test_sidebar_bake`) now name `../../build/generated/tex_geometry.h` as a
   prerequisite. Per suite rather than on `all:`, for the two reasons #2087 recorded:
   make ignores an order-only prereq on a `.PHONY` goal ahead of that goal's normal
   ones, and `check_test_targets.sh` requires `all:` to stay exactly
   `all: $(TEST_TARGETS)`.
2. **A real prerequisite, not order-only.** The suite's output depends on the header's
   *contents*, so a re-bake that changes a texture size must rebuild the suites that
   read it. Order-only would have hidden that: make does not treat a newer order-only
   prereq as a reason to rebuild. This is also what makes the edge observable by
   `make -n -W <header>` (see the control), because `-W` only forces rebuilds along
   declared, normal edges.
3. **One generator run for both headers.** `tools/build_textures.py` writes
   `tex_manifest.h` and `tex_geometry.h` in the same pass (~10 s, mostly carrays), so
   `tex_manifest.h` owns the generator and `tex_geometry.h` depends on it and re-runs
   the generator only when the file is absent (`test -f $@ || …`). A multi-target rule
   was tried first and rejected on measurement: make 3.81 runs the recipe once per
   requested target, so a clean `all -j8` ran the generator **three** times and the
   later runs rewrote the headers under suites that had already compiled against them —
   the ten sidebar suites then rebuilt on the following no-op make. Grouped targets
   (`&:`) are the right primitive and do not exist in make 3.81, which this repo has
   (verified: `GNU Make 3.81`).
4. **`tex-geometry:` alias**, matching the existing `tex-manifest:` one.

### No-op cost — measured, not argued

#2087 records that a phony prerequisite costs ~6 s of every make (22.6 s → 16 s after
Phase A). These are file rules, so a warm tree only stat()s one more path. A/B on the
same built tree, alternating the two Makefiles, 7 samples each (`Makefile.mk` swapped
in place, nothing else touched):

| probe | origin/main | this branch | delta |
|---|---|---|---|
| `make -C tests/unit all` (warm, serial) | 1.41 s | 1.42 s | +0.02 s |
| `make -C tests/unit all -j8` (warm) | 1.24 s | 1.24 s | ±0.00 s |
| `make -q all` (graph walk only) | 0.24 s | 0.24 s | +0.01 s |

The residual ~1.4 s is `test_draw_shop` and `test_sfx_emitter_log`, which are `.PHONY`
on main already and rebuild on every make; they are untouched.

Not fixed here: a clean tree still runs the generator twice, because the #1247
`tex_sidebar_bg.c` rule is a second independent file rule over the same script. That is
pre-existing (the two rules both fire on a clean tree on `origin/main`), and collapsing
them safely needs a stamp file so a changed `sidebar_bg.png` still regenerates — its
own decision, not a side effect of this change.

## Tasks

- [x] Reproduce in a fresh worktree cut from `origin/main` and record exit code + error
- [x] Add the `tex_geometry.h` edge to the ten affected suite rules (real prerequisite)
- [x] Give `tex_geometry.h` a rule that shares one generator run with `tex_manifest.h`
- [x] Add `tests/unit/check_clean_tree_build.py` + `tests/unit/checks/clean-tree-build.mk`
- [x] Measure the warm no-op before and after; confirm no regression
- [x] Verify `make -C tests/unit all` from a fresh worktree at this branch's tip

## Verification

- [x] `make -C tests/unit check-clean-tree-build` — all checks passed; and the control
      fails, naming the suite, when one edge is removed (mutation arm run by hand)
- [x] `make -C tests/unit check-test-targets` — OK, 113 suites wired
- [x] `make edit-gate` — see the PR body for the exit code
- [x] Fresh `git worktree add` at the branch tip, no `build/`, no binaries:
      `make -C tests/unit all` exits 0 (before: exit 2)
- [ ] Visual verification — not applicable, no rendered screen is touched

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The control asks the graph, not the text.** `tests/unit/check_clean_tree_build.py`
derives the affected suites from the Makefile (`*_SRCS` naming `src/ui/sidebar.c`, or
naming a test source that `#include`s the header), then runs `make -n -W
<header> <suites…>`: `-W` marks the header just-modified without running its rule, so
make prints a recipe for exactly the targets that declare a dependency on it. One
parse, no generator run, no Pillow, no 45 MB scratch copy. Four probes — EDGE (every
candidate rebuilt), DISCRIM (a suite without the edge stays silent, so the probe is
measuring the edge and not the flag), GENERATOR (the header is the generator's output),
WARM (with nothing marked, the rule runs no recipe). The derivation finding nothing is
a FAIL, not a pass.

It is wired through `tests/unit/checks/clean-tree-build.mk`, so it joins the
`check-phase` pool by default rather than needing a shared list edited (#2479).

The alternative — a control that builds `all` in a scratch export — was rejected on
cost (~2 min in a pooled check) and on value: it would only prove that *some* suite
pulls the header in, since the first one to build satisfies every later one in the same
invocation. The bug is that a suite built **alone** on a clean tree dies, so the control
asks each one individually.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
