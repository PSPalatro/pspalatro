# CHG-1525-cashout-fill-invariant

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | plan agent |
## Context

The owner triage on #1501 left one residual open: nothing asserted that
`cashout_def`'s entries obey the declared-fill invariant that `run_setup_def`
and settings carry (`ui_type_can_paint_fill`, src/ui/ui.c:1413). After #1508
(8b18ebcd) removed the failure mode — a dead `UI_LABEL` backdrop can no longer
suppress the shared dim via `ui_tree_has_backdrop()` — what remains is
diagnostic: a regression there would produce a declared fill that draws
nothing, not an undimmed screen. Pinning the class is what the owner weighed
as "worth having if you want the invariant everywhere".

This is a separate issue from #1501 because the CHG record gate refuses a
second record for an id already on main (`CHG-1501-wells.md` is landed; one
record per issue — the #1453→#1490 collision rule working as designed).

## Approach

- `tests/unit/test_cashout_components.c`: a host suite that textually includes
  `ui_cashout.c` (the RSU-suite pattern) so the static `cashout_def[]` is
  reachable, and asserts:
  - every def entry that declares a color uses a fill-capable type, with a
    `DEAD FILL` diagnostic naming each offender;
  - the "backdrop" def explicitly — fill-capable, not `no_fill`,
    `OVERLAY_BACKDROP_COLOR`, `OVERLAY_LAYER_BACKDROP`;
  - the built tree after the same build→layout sequence `ui_cashout_draw()`
    uses. `ui_build_from_def()` does not run layout, so a rect assertion
    without `ui_layout()` first is wrong (the first draft failed exactly
    there: `bn->w == 0`).
- `tests/unit/Makefile`: `CO_SRCS`/`CO_TARGET` wired into `TEST_TARGETS`
  (77 suites, none duplicated), with `ui_cashout.c` as an **explicit
  prerequisite** of the test binary — the test textually includes that file,
  so without the dep a mutated source rebuilds nothing and a stale binary
  "passes" against old code.
- No production source changed: `ui_cashout.c` is correct on main; the test
  pins the class so it stays that way.

## Tasks

- [x] Suite written; runs via `make -C tests/unit test_cashout_components`
- [x] Mutant check — teeth proven, not assumed
- [x] Suite registered in `TEST_TARGETS`; `check-test-targets` green (77)
- [x] Full host suite green (76 PASS / 0 FAIL)
- [x] CHG record + INDEX row

## Verification

- [x] `./test_cashout_components` — PASS, 2 declared fills verified
- [x] Mutant: `backdrop` `UI_HBOX`→`UI_LABEL` in `ui_cashout.c` — exit 134,
      `DEAD FILL: backdrop (type 4)`; clean tree passes again after revert
- [x] `make -C tests/unit run` — 76 suites PASS / 0 FAIL, new suite included
- [x] `bash -n` / clang-format (staged) / `git diff --check` — clean
- [ ] PR CI green (required jobs + merge gate)

### Re-verification, and a stale binary that fakes a pass

Independently re-driven on 2026-10-01 after the branch was rebased onto
`377d10a5`. The suite does bite; two mutants are caught, both by SIGABRT
(rc=-6 / exit 134) with the diagnostic naming the def:

| mutation | result |
|---|---|
| baseline | rc=0, `2 declared fill(s) OK` |
| `backdrop` `UI_HBOX` → `UI_LABEL` (the #1453 defect) | rc=-6, `DEAD FILL: backdrop (type 4) declares color 0x88000000 that cannot paint` |
| the `UI_VBOX` fill → `UI_CARD` (textures only) | rc=-6, same diagnostic |

**The pitfall worth recording:** a revert followed by `make` reported the
mutant still failing after the source was restored. `git diff HEAD` was clean
and the file on disk held `UI_HBOX` again — but the binary was older than the
source edit, and make's timestamp comparison did not relink it. The suite was
being run from the mutant build. `rm -f test_cashout_components && make …`
restored the true rc=0.

The `$(CO_TARGET): $(CO_SRCS) ../../src/ui/ui_cashout.c` dep is there precisely
so a `ui_cashout.c` edit rebuilds the test (`test_cashout_components.c` TEXTUALLY
INCLUDES the source, so without it a mutated source "passes" against a stale
binary). That dep is load-bearing for mutation testing, not just for
convenience — and even with it, **force the relink before trusting a revert.**
A stale binary reads as a mutant surviving and as a real failure alike.

## Context sync

- [x] No — change is internal, no context update needed. The invariant itself
      is documented at `ui_type_can_paint_fill`; the test consumes it.
