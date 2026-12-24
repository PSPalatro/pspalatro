---
type: doc
status: done
area: project
tags: [workflows]
---

# PSPalatro Workflows

**Current** — Build, test, deploy and asset commands.
## Build

Host tools require Python 3.11+ with Pillow (the local environment uses Python 3.12).
Verify the active interpreter before building or running a gate:

```bash
bash scripts/check-python-env.sh
```

If it reports an older interpreter, put Python 3.12 first on `PATH` for the shell
and re-run the check.

```bash
# Full build (EBOOT.PBP)
make clean && make

# Deploy to PPSSPP
make deploy-ppsspp

# Build + deploy + launch
make run

# Debug build
make DEBUG=1

# Render test (auto-exits after splash+menu)
make RENDER_TEST=1

# Fast dev loop (hybrid: per-file .o at -O0 + events sub-unity) — touch-one-.c ~0.5s
make dev            # build build/dev/pspalatro_dev.elf
make dev-deploy     # build + EBOOT.PBP for PPSSPP + runtime PNGs
make dev-clean

# psp-gprof profile pass (the same per-file objects, plus -pg -O0 -g, into build/profile/)
make profile          # build build/profile/pspalatro_dev.elf + its EBOOT.PBP
make profile-deploy   # same, deployed to the PPSSPP game dir (gmon.out lands there)
make check-dev-build  # gate for the per-file path: IS `make profile` (release-gate step 1d, CI psp-build)

## Runtime PNG Hot-Reload (PNG-only edits, no PPSSPP restart)
When only PNG assets change (not C code), PPSSPP no longer needs a restart:

1. Edit a PNG under `assets/generated/svg-out/`, `assets/generated/ui/`, or — after
   `make assets-from-game` — `assets/originals/` (`editions.png` is always there;
   `BlindChips.png` and the atlas tiles exist only in that local, uncommitted set).
2. `make dev-deploy` — rebuilds the dev EBOOT **and** ships the runtime PNGs to
   the PPSSPP game dir (now a dependency of `dev-deploy`, not separate).
3. In PPSSPP, hold **SELECT + START** together for one frame. The in-game trigger
   re-reads every runtime PNG from disk and patches the live texture handles.
   Cararray-baked textures (.rodata) are untouched; changing those still needs
   `make watch-restart`.

### What reloads (per-TU helpers + dispatcher)
- `src/graphics.c` — `graphics_reload_all_runtime_pngs()` dispatches to three
  module-owned helpers. Two primitives: `graphics_reload_runtime_png()` for plain
  int handle slots (refuses carray slots, owns_data==false) and
  `graphics_reload_lazy_tex()` for `struct LazyTex` slots (#1330) — free the slot,
  drop the memo, and the owning loader re-reads the PNG on its next use.
- `src/draw_core.c` — `draw_core_reload_runtime_pngs()`: sidebar_bg, blind
  panels, social_x, language_globe, b_button, rarity badges, BlindChips,
  crt_overlay (lazy).
- `src/draw_gameplay.c` — `draw_gameplay_reload_runtime_pngs()`: g_shop_tex[]
  (16 sidebar entries) + g_shop_bg_tex[] (2 shop-bg entries).
- `src/ui/ui_builders.c` — `ui_builders_reload_lazy_runtime_pngs()`: lazy
  s_editions_tex only (the BlindChips lazy slot was a duplicate decode that #1330
  removed — that texture is g_tex_handles[TEX_BLIND_CHIPS]).
- `src/game_loop.c` — SELECT+START button trigger (0x0009 hold-edge).

### Manifest tier split
`assets/manifest.json` role field: `runtime_png` (reloadable without restart),
`carray` (needs rebuild + redeploy + restart). Reload surface covers all 4
runtime_png entries (BlindChips, ShopSignAnimation, editions, shop_info_118x100)
plus the svg-out textures. Full details in `docs/project/RUNTIME_PNG_RELOAD.md`.

### Limitations
- UV tables are NOT rebuilt on reload. If a PNG's pixel dims change, the existing
  UV tables keep sampling the old proportional region. Material dim changes still
  need a rebuild.
- Reload is a hold-edge (both buttons held last frame AND now), not a tap.
- Atlas textures (deck backs, jokers, tarots, boosters, vouchers) are carray and
  still need `make watch-restart` to change.
```

## Test

Known pre-existing full-suite failure on `main`: `test_subpage_chrome` aborts at
`headers == 5` (`test_subpage_chrome.c:272`). Treat it as known debt, not a new
regression; every other suite is expected to pass.

```bash
# Build + run the host test suites
make test

# Build the standalone card-render visual test (its own PSP EBOOT, separate from
# the game). CI's psp-build job builds it and release-gate now runs it as step
# 1c (#1300); the target carries the generator prerequisite, so it works on a
# clean tree — a bare `make -C tests/visual/test_card_render` does not.
make test-visual

# Build tests only
make -C tests/unit

# Run tests only
make -C tests/unit test

# `make -C tests/unit run` first runs its ~54 `check-*` prerequisite targets (the
# host-side gates: doc index, dispatch controls, golden fixtures, lease reachability,
# …), then the suite loop. The check-* phase runs in a bounded worker pool —
# min(CPU count, PSP_LATRO_CHECK_JOBS_CAP=8) at a time — and each check's output is
# replayed in a fixed order, so the phase prints exactly what the serial run did
# (#2418). Set the width with PSP_LATRO_CHECK_JOBS=<n>; =1 restores the serial loop.
#
# To add a check, write tests/unit/checks/<name>.mk holding the `check-<name>` rule
# and its recipe — nothing else. The Makefile includes the directory, .PHONY and
# CHECK_TARGETS are derived from the definitions, and a new check is in the pool by
# default (no list to edit, no shared line to conflict on; #2479).
PSP_LATRO_CHECK_JOBS=1 make -C tests/unit run
# The suite phase runs in a bounded worker pool — min(CPU count, 8) suites at a
# time — and prints the same report the serial loop did (same per-suite order,
# same pass/fail, same sanitizer scan): only execution is parallel. Set the width
# with PSP_LATRO_SUITE_JOBS=<n>; =1 forces the serial loop (#2415). Execution
# order still follows RUNORDER=reverse, but the report is always emitted in
# TEST_TARGETS order, so a forward and a reverse run are byte-identical.
PSP_LATRO_SUITE_JOBS=1 make -C tests/unit test

# The check phase has no per-check timeout in its first version (#2575): one hung
# check stalled it silently, because the replay buffers output until the last
# worker finishes and the pool reaps FIFO. Each check is now capped.
PSP_LATRO_CHECK_TIMEOUT=600 make -C tests/unit check-phase   # per-check cap (default 600s)
PSP_LATRO_CHECK_PROGRESS=1 make -C tests/unit run            # progress on stderr
# Progress is stderr-only by design: stdout is the replay, and two runs of the
# same tree must print identical bytes (#2418). A timeout is reported as
# `check-phase: TIMED OUT <target>` and fails the phase — it is never a skip.

# THE THREE TIERS (#2573, ADR-0005). Pick by moment, not by how safe you feel.
#
#   make edit-gate      after an edit, seconds: incremental build + the host
#                       suites this diff links (tests/gates/path-map.toml).
#                       Exit 3 = a path no suite links (a gap, not a pass);
#                       exit 124 = the --budget (default 60s) ran out.
#   make landing-gate   on handoff, minutes: diff-scoped pixels, cold-boot
#                       markers, and the CI state (Actions is off by decision,
#                       #2577 — an empty check list is expected, not pending).
#                       Captures use 4 workers by default (LANDING_GATE_JOBS);
#                       a src/main.c edit only escalates to the full sweep when
#                       it touches unity includes or draw/text code. The pixel
#                       golden baseline is live (refreshed #2585): default runs
#                       the diff-scoped pixels; LANDING_GATE_ARGS=--no-pixels is
#                       an explicit skip when no runtime is available.
#                       This is what `make verify` runs.
#   make golden-status  runtime-free preflight: reports the stale golden screens
#                       before any sweep/re-record (#2585).
#   make release-gate   per distributed PBP only: clean build + unit tests +
#                       cppcheck + golden baseline. Was the retired pre-merge gate
#                       until #2573; that name now fails loudly.
make edit-gate

# Step 2c compares the rendered frames for the screens this branch can move
# (scripts/golden-fast.sh: the branch diff intersected with each screen's
# declared `sources`, plus its shared-infra deny-list and core set) and reports
# stale anchors from the same source map. Run `make golden-status` first; the
# committed baseline is live (refreshed 2026-12-24 for #2585). Use
# `LANDING_GATE_ARGS=--no-pixels` only as an explicit skip when no runtime is
# available. It is NOT a full 25-screen sweep — that
# is still `make golden-sweep`. The pixel half needs both a deployed runtime
# (`GOLDEN_RUNTIME`/`PSP_GAME_DIR`, default ~/.config/ppsspp/PSP/GAME/PSPalatro)
# and the golden frames in the tree. Missing the runtime is COULD NOT AUDIT
# (exit 2) and fails — never a pass. A tree that ships the map (`golden.json`) but
# not the frames — the public shape — is NOT RECORDED (exit 3): the stale-anchor
# half is git-only and is judged where the map and an integration ref are
# available, and the pixel half is named as absent. If the anchor report cannot be
# produced either (no integration ref), the gate exits 2, because neither half was
# judged. All three outcomes fail the gate; only 2 and 3 say what was not judged.
#
# The captures run in a bounded worker pool (#2494): GOLDEN_GATE_JOBS, default
# min(CPU count, 4). Each worker owns a hermetic PPSSPP home (build/golden-home-<n>)
# and opts out of the host-wide pkill, which is the same isolation the parallel
# sweep uses (#2268). GOLDEN_GATE_JOBS=1 is the serial loop. Step 2c also prints
# why each screen was compared: a screen with no changed declared source is named
# as CORE SET, and a diff that touches nothing outside docs/ compares zero screens.
GOLDEN_GATE_JOBS=1 PSP_LATRO_SKIP_CPPCHECK=1 make release-gate

# cppcheck (release-gate step 1b) is the dominant local cost — roughly 15–20
# minutes over src/. It is a verdict about the whole tree, not the change under
# test, so an iterative run may skip it and pay it on the final pre-merge pass:
PSP_LATRO_SKIP_CPPCHECK=1 make release-gate
# The skip prints its own note and is local hygiene, not a pass: run the full
# release-gate (cppcheck included) before you cut a PBP.

# The pre-push hook (.githooks/pre-push -> scripts/pre-push-checks.sh) runs the two
# seconds-scale corpus invariants on every push to a feature branch — a record no
# docs/changes/ index row names, and committed conflict markers — in about half a
# second (#1639). A push of main or a tag skips the corpus check and says so.
# Install both hooks with `bash scripts/install-hooks.sh`. Skip the lane for one push
# with PSP_LATRO_SKIP_PRE_PUSH=1 (it warns loudly).

# Step 0c (unmerged-branch audit) range-diffs every non-merged branch (~350 here)
# and is minutes of work. It runs in a bounded worker pool — PSP_LATRO_SWEEP_WORKERS
# overrides the default min(cpu_count, 8); the verdict is unchanged either way.
# For a LOCAL iteration that is not merging, PSP_LATRO_SKIP_UNMERGED=1 skips the
# step with a printed note and exit 3 (never a pass). The opt-out is local-only:
# it is ignored when CI is set, and release keeps the full audit (#2355).

# Code Style — what CI's lint job runs: git clang-format over the changed lines
# of src/ AND tests/ (the job also excludes generated sources), pinned to
# clang-format 22.1.8. Check it before pushing:
git clang-format --diff --commit github/main -- src/ tests/
```

### Sanitizers in the host suite

`make -C tests/unit run` builds every suite with a sanitizer, and it is not the same
sanitizer on every platform — know which one you are getting before you trust a local green:

| Lane | Flags | Catches |
|------|-------|---------|
| CI (`ubuntu-latest`) | `-fsanitize=address,undefined` | leaks, use-after-free, out-of-bounds, UB |
| Linux, locally | same as CI | same as CI |
| macOS | `-fsanitize=undefined` | out-of-bounds, integer/UB — **not** leaks or use-after-free |

AddressSanitizer cannot start on macOS: Apple clang's runtime aborts before `main()` with
`CHECK failed: sanitizer_malloc_mac.inc:189`. It is reproducible with a three-line
`malloc`/`strcpy` program, so it is the toolchain rather than a flag to tune, and
LeakSanitizer is unavailable on Darwin by design (#2327). UBSan has no such dependency
and is enabled on macOS for that reason — a local run catches out-of-bounds and integer UB
that a sanitizer-less build hid. **A memory bug whose only symptom is a leak therefore
appears in CI and not locally on a Mac**; do not read a green macOS run as covering it.

Two consequences for how the suite is wired, both deliberate:

- UBSan *reports and continues* by default, so a suite can print `runtime error:` and still
  exit 0. `run` scans each suite's log and fails on any finding no pattern in
  `tests/unit/ubsan-waivers.txt` covers — the exit code alone would have gone green (#1398).
  Prefer fixing a finding; a waiver is for a report that is known and benign and must give
  its reason.
- `make -C tests/unit check-sanitizer-lane` builds `tests/unit/sanitizer_lane_probe.c` with
  the suites' own CFLAGS and requires a diagnostic back, so the lane cannot silently lose its
  instrumentation; `check-sanitizer-lane-selftest` proves the probe stays discriminating.
  Both are prerequisites of `run` (#2327). Its nested `make` is forced serial (`-j1`), so the
  check is safe under an outer `-j` — a nested make that shared the outer jobserver would race
  the outer build (#2418).

When a change touches allocation or input handling and no sanitizer is available in the lane
you are on — anything under `src/` in the frame path on macOS — the check is CI's Linux job,
not a local green. `src/main.c` coordination and the no-`malloc`-in-hot-path rule are covered
elsewhere in this file.

### Baseline models in tests/unit

When a `tests/unit` gate must tolerate known debt instead of failing on day one, pick the model
deliberately. Three exist, and they are not interchangeable:

1. **Classifier** — `scripts/cppcheck-baseline-classify.sh` (#2385/#2386). Each finding is
   classified as DRIFT (same id + file, the line moved) or NEW, so a green mechanical refactor is
   told apart from a new defect. Use when the debt's identity can move without changing.
2. **Membership / shrink-only** — `tests/unit/reachability-baseline.txt`,
   `tests/unit/citation-drift-baseline.txt`, `tests/unit/shadow-duplication-baseline.txt`, and
   `tests/unit/chg-empty-sections-baseline.txt`. A live **set** is compared against a committed
   **set**: a new member fails (the tripwire) *and* a stale row fails (the debt was cleared), so a
   fix deletes a row and the file can only shrink. Use when the debt is an enumerable set of
   `(thing, place)` pairs.
3. **Scalar — avoid.** A single count that a human hand-updates. It fails in *both* directions and
   cannot tell them apart: a count that went up (a regression) reads exactly like one that went
   down (debt cleared). Expecting a bump on every unrelated wave is the anti-pattern #2411
   replaced — the pin for empty change-record sections moved 25→28→31→28, and each move looked
   like a defect.

The empty-section case is the worked example: `make -C tests/unit check-chg-section-selftest`
compares the live set of empty required sections on `main` against
`tests/unit/chg-empty-sections-baseline.txt` and names any row that disagrees. Refresh that
baseline with the named one-command `make -C tests/unit check-chg-section-selftest-update`
(equivalently `bash tests/unit/check_chg_section_selftest.sh --update`); the failure messages point
at it. Prefer filling the record; refresh only when the new emptiness is intended and reviewed.

Commit-time checks (`scripts/pre-commit-checks.sh`, run by the hook) are seconds-scale only. One rule
needs a deliberate marker: a commit that stages a change to `src/main.c` (`docs/project/CONTEXT.md`
Hard Rule 1) is refused unless it is marked, and the marker is narrow on purpose so the rest of the
lane still runs:

```bash
PSP_LATRO_ALLOW_MAIN_C=1 git commit -m "..."
```

Do not use `PSP_LATRO_FORCE_COMMIT=1` or `--no-verify` for a main.c change: those skip the whole lane
rather than the one rule. The rule's implementation and exit codes live in
`scripts/semgrep-check.sh`; `tests/unit/check_main_c_protection.sh` covers it. When `semgrep` is
not installed locally, the commit lane skips the semgrep rule step with a warning and still runs
`scripts/semgrep-check.sh --main-c-only` (the `src/main.c` coordination gate); the full script
still fails closed (exit 2) when semgrep is missing.

One further rule is unconditional and costs milliseconds: `scripts/check-conflict-markers.sh` refuses a
commit whose index or working tree carries `<<<<<<< ` or `>>>>>>> ` at the start of a line in a tracked
file. A rebase resolved with `git add` alone commits both sides of a conflict, and the result reads as
plausible in a diff — so this check is what stands between that and `main` (#1502). Bare `=======` is
deliberately not flagged: it is a valid setext heading underline in Markdown. `make release-gate`
additionally passes `--head`, so markers already in the committed tree fail the gate even when a staged
repair hides them locally (#1517); the same `--head` check runs in CI's Unit Tests (Host) job before it
builds. A Git failure inside the checker is an error (exit 2), never a clean verdict. Scratch-repository
regression cases run via `make -C tests/unit check-conflict-markers`.

## Documentation

The documentation map is `docs/README.md`: one row per document, each with a status marker
(`Current`, `Reference`, `Historical`, `Proposed`, `Superseded`). Three directories are append-only
corpora and exempt from the per-file marker rule — `docs/changes/`, `docs/audit/`, `docs/pipeline/` —
each indexed by its own README or INDEX.

`docs/STATUS.md` is the single page for where the port stands. Its figures are **generated**, so that
none of them is typed by hand and left to rot:

```bash
# Regenerate the generated blocks on docs/STATUS.md (needs gh and a network)
make status

# The corpus gate: every document under docs/ is reachable from the entry point (or
# named by its corpus index), carries a status marker, every relative link in a
# live document resolves, and every backticked repo path in one resolves too (a
# path that is generated or retired has to be allow-listed in the checker AND say
# so on the line naming it; a path carrying a line suffix has to exist AND the line
# it cites has to be inside it; a location written without a directory prefix is
# resolved by basename and bounded the same way, and one whose basename this tree
# does not have is left alone). It also refuses a local coordinate — an absolute
# path naming a machine, a session or dispatch id, or an agent handle where the
# public corpus wants a role word (#2611)
make check-docs

# Rewrite those coordinates in place (repo-relative or <local>, role words); then
# re-run the gate above. Idempotent: a second run reports 0 changed
make scrub-docs

# The status page's own stamp, offline: the sha it names must exist here and its
# build number must be that sha's commit count
python3 scripts/doc-status.py --check

# Online queue check after closing issues: regenerates the blocks at the stamped
# sha with gh and fails with the make status remedy when they differ (PSP_LATRO_REF
# selects the public mainline on a public-sync branch)
make status-check
```

Both the corpus gate and the status stamp run in the commit lane and as step 0h of
`make release-gate`; the portability check runs beside them in both places. Scratch-corpus
regression cases
(one per rule, plus the missing-entry-point case failing closed) run via
`make -C tests/unit check-doc-index-selftest`; the scrub and the portability lint are driven in
both directions by `make -C tests/unit check-docs-portable-selftest`.

## Asset Pipeline

```bash
# Extract .love archive for Lua editing
bash scripts/unpack_all_love.sh

# Repack Lua sources into .love
bash scripts/repack_love.sh

# Derive the 20 game-derived files (16 atlas tiles + 4 textures) from your own
# copy of the game. Required once, from a clean checkout, before EBOOT/deploy/
# generate-assets; it is explicit on purpose — never a silent auto-derive (#2616).
make assets-from-game
make assets-from-game LOVE_ARCHIVE=/path/to/game.love

# In a fresh linked worktree the derived set is gitignored and therefore absent.
# Copy it from the primary checkout when present, or derive from the usual local
# archive (~/.balatro-ref/game.love), then verify the pinned hashes:
make worktree-assets

# Proof, not description: re-derive into a temp dir and compare every file with
# assets/originals/expected.sha256 and the bytes it derives. Skips cleanly (exit 0,
# with a message) when no archive is present — absence is not a passed check.
make check-assets-reproducible

# Validate PSP asset constraints
bash scripts/check-assets.sh
# Documentation images are not committed (#2609, #2611). check-assets.sh still
# walks assets/ and holds every image it finds to the 512x512 PSP hardware limit
# (#1723), so a screen-sized image cannot be added under assets/ as a substitute.

# The asset pipeline's own claims (GH #1328): every SVG source has an output or
# a documented exception, the UI generator is declared in the Makefile and its
# declared outputs exist, every manifest source exists, every .png name in src/
# is in the set `deploy-assets` ships, the deploy path still fails loudly, and the
# generator's pixels are compared against the committed PNGs (#1428). Its document
# of record is `docs/ASSETS.md`.
make check-asset-pipeline

# All four asset checks, each with its own verdict (#2606): texture drift +
# orphans, the UI PNGs against their generator, reachability, the pipeline
# guarantees, and the 512x512/2MB limits. The run ENDS in one of three states —
# pass, findings, or could-not-audit — and the third is not a pass:
#
#   exit 0  every part ran and passed
#   exit 1  a part failed (a real defect)
#   exit 3  nothing found, but a part was never judged because the game-derived
#           art is absent. Run `make assets-from-game` and re-run; the art's
#           absence is a state of this tree, not a defect in it.
#
# Through make a non-zero code always arrives as 2 (make's flattening), so read
# the verdict line, or call the script for the exact code:
#   bash scripts/check-verify-assets.sh
make verify-assets

# Bake animation frames (host-side)
make bake
```

## CI triggers (policy)

**Public CI runs on pull requests** on `PSPalatro/pspalatro`. Actions is enabled and
`.github/workflows/ci.yml` runs five host-only jobs: Code Style (git clang-format),
Docs Gate, Unit Tests (`make -C tests/unit run PUBLIC_CI=1`), Test shadow guards,
and Cold clone. PSP toolchain builds and hardware/PPSSPP smoke stay local; CI does
not produce an EBOOT.

The per-edit gate is `make edit-gate`; the local release authority is
`make release-gate` — the script formerly called `pre-merge-check` (#2573) — and
its sub-checks (`check-chg-record`, `check-doc-index`, `check-context`,
`check-sanitizer-lane`, semgrep) run there, not on every edit. See ADR-0005 for why
the suite is release-only.

### Integration merge checklist

Before merging a PR into `main`, report mergeability, the public CI result on the PR
head, and the local gate that judged the branch. All five public CI jobs must be
`SUCCESS`; an empty check list means the workflow did not run — nothing was judged.

```bash
gh pr view <N> --json mergeable
gh pr checks <N>
make landing-gate        # diff-scoped pixels + boot + CI state
make landing-gate LANDING_GATE_ARGS=--no-pixels  # explicit pixel skip: boot + CI state
make release-gate        # only when cutting a PBP
```

An empty check list is **nothing judged** — not pending, not green, not red.

A red toolchain-env signal (no `psp-config` / PSPSDK on the machine —
`scripts/check-toolchain-env.sh` reports `env-missing`) is environment, not code:
re-run where the toolchain exists instead of "fixing" code for it.

Architecture-migration PRs beyond one screen include a scope + acceptance note
(a change record or a docs/plans pointer).

## CI Storage

CI uploads an EBOOT only on a manual `workflow_dispatch` run, kept for 3 days, so a PR or a main push
leaves no artifacts behind. The account's Actions storage is a hard cap shared by every repository —
**artifacts and caches count against the same allowance** (500 MB on the free plan) — and filling it fails
the upload step, which reddens the PSP build job for *every* PR without anything wrong with the code
(#1498). To clear accumulated storage:

```bash
# What would be deleted (dry run — the default)
bash scripts/workflow/prune-ci-storage.sh

# Delete artifacts older than 3 days (the workflow's retention window) and caches no live ref can use
bash scripts/workflow/prune-ci-storage.sh --apply

# One pool at a time, or a wider sweep when the cap is already full
bash scripts/workflow/prune-ci-storage.sh --caches-only
bash scripts/workflow/prune-ci-storage.sh --artifacts-only --apply --older-than-days 1

# The selection rules, with fixtures (no API calls)
bash scripts/workflow/prune-ci-storage.sh --selftest
```

Artifacts are selected by age. Caches by reachability: an entry on a ref no workflow will run again is
unrestorable — `refs/pull/<n>/merge` for a closed or merged PR (git deletes that ref on merge), or a
branch that no longer exists. `refs/heads/main` and open PRs are never selected.

## Lua (optional, for reference)

```bash
# Lint Lua sources
make lint-lua

# Format Lua sources
make fmt-lua
```

## PPSSPP Crash Capture (Runtime Testing)

A game can compile cleanly but crash on boot. This pipeline builds, deploys, runs in PPSSPP, and checks for crash signatures.

## Compile-Fix Loop (AI Retry Workflow)

When AI-generated C code fails to compile, use this retry pattern. The orchestrator automates the loop; the script captures structured error output for the fixer.

### Script

```bash
# Build, deploy, run for 10 seconds, check for crashes
bash scripts/ppsspp-capture.sh

# Custom timeout (e.g., 30 seconds for menus)
bash scripts/ppsspp-capture.sh 30

# Exit codes:
#   0 — PASS: ran for full timeout without crash
#   1 — CRASH: PSP exception/kernel panic detected
#   2 — BUILD_FAIL: make failed
#   3 — TIMEOUT (treated as PASS)

# Output files:
#   ppsspp.log             — Full emulator log
#   ppsspp-crash.log       — Extracted crash/exception lines
#   ppsspp-result.txt      — Machine-readable status (PASS/CRASH/BUILD_FAIL)

# Build and capture structured error output
bash scripts/build-with-log.sh

# With specific make target:
bash scripts/build-with-log.sh test

# Output files:
#   build.log              — Full raw build output
#   build-errors.log       — Filtered compiler errors (file:line:col)
#   build-warnings.log     — Filtered compiler warnings
```

### Reading the fleet report (nested worktrees)

`scripts/dispatch.py` refuses to dispatch any agent whose recorded cwd sits inside
another worktree — herdr reports such an agent as an ordinary idle agent in a
plausible directory, which is where a session collision lived. The skip is
**absolute**, and #2000 did not weaken it: an agent in either state below is
undispatched.

The report names *which* situation it is, because the remedy differs:

| report line | meaning | remedy |
|---|---|---|
| `SKIPPED (nested worktree, live — re-home before dispatch)` | the path exists | re-home the agent into a normal worktree |
| `SKIPPED (nested worktree, cwd MISSING …)` | the recorded path is gone | restart the pane |

For the MISSING case nothing in the tree can restore a deleted directory, so
"re-home" is not a remedy you can perform — the pane must be restarted. The
distinction is a reporting improvement only; a missing path is **never** treated
as safe to dispatch, because a just-removed nested tree would then read as
dispatchable for as long as the directory lingered. Controlled by
`tests/unit/dispatch_nested_cwd_control.py` (`check-dispatch-nested-cwd`).

### Agent Workflow Pattern

```
┌──────────┐    ┌──────────────┐    ┌──────────┐
│  build   │───→│ ppsspp-capture│───→│ success? │──→ Done
│ (deploy) │    │ (test)       │    └────┬─────┘
└──────────┘    └──────────────┘         │
                    │                    │
                    │ crash              │
                    ▼                    │
               ┌──────────┐             │
               │  debug   │←────────────┘
               │ (analyze │
               │  crash   │
               │  log,    │
               │  fix)    │
               └──────────┘
                    │ (loop back to build)
                    ▼
               ┌──────────┐
               │  build   │  retry (up to N)
               └────┬─────┘
                    │
               success/fail after N
```

### Compile-Fix Loop Workflow

```
┌──────────┐    ┌──────────┐    ┌──────────┐
│ c-dev    │───→│  build   │───→│ success? │──→ Done
│ (write)  │    │ (compile)│    └────┬─────┘
└──────────┘         │               │
                     │ fail          │
                     ▼               │
               ┌──────────┐         │
               │  fixer   │←────────┘
               │ (read    │
               │  errors, │
               │  rewrite)│
               └────┬─────┘
                    │ (loop back to build)
                    ▼
               ┌──────────┐
               │  build   │  retry (up to N)
               │ (compile)│
               └────┬─────┘
                    │
               success/fail after N
```

### PPSSPP Crash Capture Template

```
**Task**: Fix crash / verify runtime stability
**Workflow**: PPSSPP test cycle (max 3 retries)

1. Build + deploy: `make deploy-ppsspp`
2. Test: `bash scripts/ppsspp-capture.sh 15`
3. If PASS: done
4. If CRASH:
   a. Read ppsspp-crash.log (extracted crash lines) and ppsspp.log (full log)
   b. Spawn debug agent with crash context: "PPSSPP crash detected:
      [paste first 10 crash lines from ppsspp-crash.log]"
   c. Debug agent analyzes root cause and fixes code
   d. Return to step 1 (up to 3 retries)
5. If BUILD_FAIL: fix build errors first (see compile-fix loop)
```

### Crash Patterns Detected

The script scans PPSSPP logs for:
- `User memory access violation` — null pointer / bad address
- `Kernel panic` — PSP kernel crash
- `Exception -` — CPU exception
- `sceKernel` — kernel API misuse
- `panic`, `assertion`, `FATAL` — game-level crashes

### Known Limitations

- PPSSPP runs with a GUI window (no headless binary on macOS brew)
- Long-running tests require manual timeout tuning
- Some PSP kernel messages are benign — not all `sceKernel` lines indicate crashes
- False positives possible; always review ppsspp-crash.log before concluding CRASH

### Compile-Fix Loop Template

When spawning a compile-fix loop, use this pattern:

```
**Task**: Implement [feature] / Fix [issue #N]
**Workflow**: Compile-fix loop (max 3 retries)

1. c-dev: Write/update code in [files]
2. Build: `bash scripts/build-with-log.sh`
3. If build succeeds, verify with tests and commit
4. If build fails:
   a. Read build-errors.log and build.log
   b. Spawn fixer agent with error context: "Build failed with errors:
      [paste first 5 errors from build-errors.log]"
   c. Fixer rewrites code
   d. Return to step 2 (up to 3 retries)
5. If still failing after 3 retries, escalate to human with full build.log
```

### Compile-Fix Loop Rules

- Max retries before escalation: **3** (configurable per task)
- Always feed **structured** errors (build-errors.log), not raw build.log
- If the same error repeats across retries, escalate immediately (fixer is not learning)
- After successful build, run `make edit-gate` — never `make test` — between edits.
  The full suite is 4-7 min and belongs to `make release-gate` (ADR-0005); the edit
  gate runs the suites your diff links and is measured in seconds

## Sync and rebase expectations (#2315)

A worktree cut from an old merge-base does not stop being a worktree: it can sit hundreds
of commits behind `github/main` while looking perfectly healthy, and then answer a
`git show` or a fix claim with a tree nobody else builds from. A branch was found 891
commits behind (#2315). So:

- **Cut from the line, not from a memory.** `git fetch github` then
  `git worktree add … -b issue/<N>-<slug> github/main` (docs/project/GIT_WORKFLOW.md).
  `origin/main` is the same repository here but is only a convenience name — `github/main`
  is the line.
- **Rebase before you trust a claim made from the lane.** Before writing a fix sha into an
  issue, before opening a PR, and after any long pause, bring the lane up to the line:

  ```bash
  git -C <worktree> fetch github
  git -C <worktree> rebase github/main
  ```

  Rebase rather than merge: a merge commit here puts the lane on its own line the ancestry
  checks then have to reason about.
- **Ask the fleet where the stale lanes are.** `make check-stale-worktrees` scans every
  linked worktree and reports each one more than 100 commits behind `github/main`:

  ```bash
  make check-stale-worktrees          # or: scripts/check-mainline-checkout.sh --worktrees
  ```

  It **warns by default** (exit 5) and fails (exit 1) only past a 500-commit hard cap:
  a feature lane is ahead of and behind `main` by construction, so staleness is a nudge,
  not a defect in the branch being merged. Raise the thresholds for a lane you mean to keep
  pinned — `PSP_LATRO_STALE_WORKTREE_THRESHOLD` (default 100) and
  `PSP_LATRO_STALE_WORKTREE_HARD_CAP` (default 500). `release-gate` runs the same scan
  as an advisory step (0c-2). The one-branch guard remains
  `make check-mainline-checkout`.

## Verification Protocol

**Build clean ≠ fix worked.** The release-gate validates:
- Clean PSP toolchain build
- Host-side unit tests (15 suites)
- The golden baseline for the screens this branch can move, when a runtime is
  deployed (step 2c: scoped pixel comparison + stale-anchor report). The
  committed 25-screen baseline is live (refreshed 2026-12-24 for #2585); run
  `make golden-status` as the runtime-free preflight.

It does NOT validate:
- Screens this branch cannot move (the scope is deliberate; `make golden-sweep`
  is the full 25-screen verdict)
- Any rendered frame when no runtime is deployed (step 2c says COULD NOT AUDIT
  and fails, so this is visible rather than a silent pass), or when this tree has
  no golden frames (step 2c says NOT RECORDED, exits 3, and names the recording
  command — also visible, also not a pass)
- Any rendered frame when the map is present but the anchor report itself cannot
  be produced (no integration ref: step 2c exits 2, could not audit)
- UI element positioning, text readability, or visual artifacts by eye

For UI/visual fixes, a PPSSPP screenshot is still required to confirm intent —
the goldens catch unwanted movement, not whether the intended frame looks right.

## Parallel Agent Dispatch

The fleet runs one agent per worktree in a herdr pane. A dispatch has three parts: claim
the issue, prompt the agent, then verify against the lane. Before dispatching, run
`scripts/check-agent-model.sh` — it exits 1 when a configured model is no longer offered (exit 2 when the config or the model query itself fails).

```bash
scripts/dispatch.py                    # propose safe pairs, print the commands
scripts/dispatch.py --json             # machine-readable
scripts/dispatch.py --include 1930     # seed a specific issue
```

The script **proposes; it does not dispatch.** It reads the live herdr agents and the
lease refs on `github`, then refuses any pair that would collide:

- an issue that already holds a live lease (the atomic Git-ref CAS is the arbiter)
- a second agent into a worktree whose session is already live (an errored/dead
  session does not block it; #2491)
- an agent that is not `idle` or `done`

Then run what it printed, from a pane you are willing to block:

```bash
bash scripts/issue-lease.sh claim <N> <identity>
scripts/prompt_agent.sh <agent> <worktree> "<task> … reply with the PR URL." --wait --timeout 1800000
```

Manual dispatch goes through `scripts/prompt_agent.sh`, which runs the same
`dispatch_guard.py` check as `dispatch.py` before prompting: a worktree holding
a live session refuses a second agent (exit 1, naming the session), while an
errored/dead session is allowed. A raw `herdr agent prompt` or `herdr agent
start` cannot be intercepted by this repository — use the wrapper. Check a
worktree directly with:

```bash
python3 scripts/dispatch_guard.py --worktree <path> [--agent <name>]
```

**The lease identity must be the same string in both places.** A mismatch is the single
most common failure: the agent re-claims under its own name, finds your claim already on
the ref, and correctly refuses to proceed.

### Lease TTL: renew on long waves, release when done

A claim carries a TTL (default 6h, `21600`s; `--ttl SECS` on `claim` only — see
`bash scripts/issue-lease.sh --help`). The dispatch wave owns its leases:

```bash
bash scripts/issue-lease.sh status <N>              # deterministic read before continuing work
bash scripts/issue-lease.sh renew <N> <identity>    # renew before expiry on long waves (owner only)
bash scripts/issue-lease.sh release <N> <identity>  # release when done/closed (owner only)
```

- Claim at dispatch with the TTL in mind; a wave that outlives it must renew first.
- `status <N>` is the arbiter before continuing work — it never reports "unclaimed"
  on a read failure (fail-closed, exit 2).
- Release when the issue is done or closed so the next wave sees it free.

Every subprocess the lease runs is bounded and cannot prompt (#2639): `git` and
`gh` get `/dev/null` on stdin, `GIT_TERMINAL_PROMPT=0` and an askpass that cannot
ask, and `ISSUE_LEASE_STEP_TIMEOUT` (default 60 s) caps each one. A step that runs
out of time kills its process group and exits **2** with
`could not audit issue #N: <command> did not finish within Ns` — a hang is a
could-not-audit that names the step, never an indefinite wait. The lease test caps
itself at `LEASE_MAX_SECS` (90 s) so a hand-run `make check-issue-lease` fails in
bounded time too; the check-phase pool is the third layer, at 600 s.

`--wait` blocks the pane until the agent settles. To check on it without blocking, from
any pane:

```bash
herdr agent list                                        # who is working, blocked, parked
herdr agent read <agent> --source recent-unwrapped --lines 60
```

Do not prompt an agent that is already `working` — a second prompt can be satisfied by the
turn already in flight rather than your instruction, and the result reads like an answer to
the wrong question.

### What the script does not decide

Pairing is positional, not by merit: the first idle agent takes the first free issue. It
also cannot see semantic conflict — two agents in different `src/` subtrees pass its
directory check and can still converge on incompatible changes. And it ranks nothing.

Choosing which issue matters, and judging what comes back, stay human. That is the part
worth doing by hand.

## Related docs

- Git workflow: `docs/project/GIT_WORKFLOW.md`
- Change records: `docs/project/CHANGE_RECORDS.md`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
