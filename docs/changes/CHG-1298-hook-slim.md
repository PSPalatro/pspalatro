---
type: change
status: archived
area: project
tags: [chg, hook,slim]
created: |
---

# CHG-1298-hook-slim

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The pre-commit hook ran **all of `scripts/pre-merge-check.sh`** whenever a `.c` or `.h`
file was staged — a clean unity build plus the full host suite. Measured on this branch
(`issue/1298-hook-slim`, i.e. `main` + the files below) with the hook's own
`PSP_LATRO_SKIP_CPPCHECK=1`: **177.3 s of wall clock per C/H commit**, exit 0, of which
the build and the suite are the bulk and the eight script gates the remainder
(`check-chg-record` 0.2 s, `check-unmerged-branches` 5.1 s, `check-context` 2.4 s,
`check-assets` 5.3 s, `make check-textures` 21.4 s, reachability 1.5 s,
`check-disc-id-isolation` 24.2 s).

A three-minute price on a five-second action has one predictable outcome, and the hook
documented it itself: `git commit --no-verify`. That is the actual defect — bypassing the
hook throws away the cheap signal (change record, formatting, semgrep hard rules,
context references) along with the expensive one, so the hook's own intent ("catch
problems early") was defeated by its weight. It also made commit-adjacent git operations
that re-run the hook expensive: a `rebase --continue` during #1335 sat blocked in the
gate until the hook process was killed.

## Approach

1. **Split by cost, not by importance.** `scripts/pre-commit-checks.sh` is the new fast
   lane, and `.githooks/pre-commit` runs only that. Membership rule, stated in the script:
   a check belongs in the lane only if it costs seconds **and** one commit can break it.
   The lane is `check-chg-record` (hard when the commit carries the record, advisory
   otherwise — the old hook's warn-don't-block behaviour, kept so a WIP commit on a
   branch that has not written its record yet is not blocked), `check-context`, the
   **CI jobs that are cheap to mirror** (`clang-format` on the staged lines, the same
   command shape and the same output test as the Code Style job; `semgrep-check.sh`, the
   Semgrep job; `check-assets.sh`, the Asset Constraints job), and
   `check-tex-manifest.sh` (orphan carrays) when a build dir exists.
2. **No build in the commit path, deliberately.** There is no cheap compile check to
   offer: the game compiles as one unity TU (`src/main.c` includes the tree), so any C
   change recompiles everything — the build *is* the expensive part. The trade is stated
   in the hook's header rather than implied: a non-compiling commit is no longer caught
   locally at commit time; the build signal is CI's `psp-build`/`unit-tests` and the
   explicit gate.
3. **Cost scales with what is staged.** Docs-only commit: 3.4 s measured (semgrep and
   format skip when no C/H is staged). C/H commit: 9.1 s measured. Asset commit: adds
   `check-assets` (5.3 s). `src/main.c` dirty arms semgrep even for a docs-only commit,
   because that rule is about *uncommitted* changes and would otherwise slip through.
4. **Both directions of decay are guarded.** The split can rot two ways — weight creeping
   back into the hook, or the gate quietly losing the build/tests while the hook no longer
   covers them either. `tests/unit/check_hook_fast_lane.sh` reads the three files and fails
   on either, and pins the lane's membership to the set above; it is wired into
   `make -C tests/unit run` as `check-hook-fast-lane`, so CI's unit-tests job enforces it.
   Seven deliberate mutations were each caught (hook regains the gate; lane gains a
   `make`; lane drops a check; gate loses the clean build; gate loses the suite; lane
   loses its skip).
5. **Escapes are deliberate, not wholesale.** `PSP_LATRO_SKIP_FAST=1` skips the lane with
   a warning; `PSP_LATRO_FORCE_COMMIT=1` (existing) skips hook and lane as before.
6. **Docs corrected in the same change** — `docs/project/CONTEXT.md` claimed the hook
   runs `make pre-merge-check` on C/H changes, and `WORKFLOWS.md` listed the gate without
   saying it is not the hook's job.
7. **Rejected.** Making the asset step advisory instead of splitting (leaves the weight
   in place, which is the cause of `--no-verify`); moving the gate into a `pre-push` hook
   (#1298 asks for a manual gate, a push is a frequent WIP event, and 177 s per push is
   the same trap one step later — available as a one-file follow-up if wanted); a
   `--fast` flag on `pre-merge-check.sh` (the hook must not need to know the gate's
   internals, and the lane's membership is about the *commit*, not a subset of the gate).

## Tasks

- [x] `scripts/pre-commit-checks.sh` — the fast lane, timed per check, summary + reminder
- [x] `.githooks/pre-commit` — branch guard + fast lane only; heavy step and the inline
      CHG warning removed (the warning is now the lane's advisory record check)
- [x] `tests/unit/check_hook_fast_lane.sh` + `check-hook-fast-lane` in `tests/unit/Makefile`
      (`run:` prerequisite, `.PHONY`), so the split is enforced in CI's unit-tests job
- [x] `docs/project/CONTEXT.md`, `docs/project/WORKFLOWS.md` — hook description corrected

## Verification

- [x] Old cost measured, not assumed: `bash scripts/pre-merge-check.sh` on this branch =
      **177.29 s**, exit 0, all steps PASS (log: `<local>/tmp/before_1298.log`)
- [x] New cost measured: lane on a C/H commit **9.05 s** (semgrep 5.6 / context 2.0 /
      clang-format 0.4 / change record 0.4 / manifest 0.4), on a docs-only commit
      **3.42 s**; the earlier run under load was 13.7 s, so quote "~10 s, not ~180 s"
- [x] The lane actually blocks: a deliberately misindented line staged in
      `src/ui/sidebar.c` (line 16, `double base = ...`) produced `clang-format (staged) FAIL`,
      the same diff CI's Code Style job prints, and the lane exited 1. The file was restored
      from `HEAD` afterwards (`git restore --source=HEAD --staged --worktree`)
- [x] `bash tests/unit/check_hook_fast_lane.sh` — `OK` on the real tree; 7/7 mutations caught
      (hook regains the gate, lane gains a `make`, lane drops semgrep/chg-record/its skip,
      gate loses the clean build, gate loses the suite)
- [x] Host suite with the new guard wired in: `make test` inside the gate run printed
      `check-hook-fast-lane: OK — hook is fast-lane only, gate still builds and tests,
      6 checks pinned` (log line 205) and then `Total: 76 PASS, 0 FAIL`
- [x] `bash scripts/pre-merge-check.sh` on this commit (`PSP_LATRO_SKIP_CPPCHECK=1`, the
      setting the hook itself used): **exit 0, every step PASS, 42.4 s** on this tree warm
      against 177.3 s cold — either way it is what the hook charged per C/H commit
      (log: `<local>/tmp/gate_1298_skip.log`). cppcheck is a 20+ min analysis of the unity tree
      by this script's own note and no C source is touched by this diff; CI runs it.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/CONTEXT.md` (hook description was factually wrong after this change)
  - [x] `docs/project/WORKFLOWS.md` (gate is not the hook's job)
  - [x] Ran `bash scripts/check-context.sh` — passed (lane step, 2.4 s)

## Notes

- The lane's first implementation classified `git clang-format --diff` by exit code and
  reported a real violation as "tooling breakage" (the command exits **1 when it has a
  diff**, so rc is not the signal). The blocking demo above is what caught it; the lane now
  uses CI's own output test (`^diff --git|^@@`), and only treats a non-zero exit *without*
  that pattern as tooling breakage.
- `git clang-format --staged` is required for this (the index, not `HEAD`); it is what the
  local v22 and CI's clang-format both accept. A vintage without `--staged` fails the
  clang-format step as a WARN (tooling), not as a violation.
- Timing helper is `python3` with a `date` fallback; the lane is bash 3.2-safe (macOS
  `/bin/bash`), hence no associative arrays.
- Stale but out of scope, noticed while there: `docs/project/CONTEXT.md` still says
  "Branching: gitflow (feature/* → develop → master)" — the repo has been on
  `main` + `issue/*` for a while now.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
