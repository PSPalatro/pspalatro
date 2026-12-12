---
type: change
status: archived
area: project
tags: [chg, code,style]
created: |
---

# CHG-1397-code-style

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

CI's `lint` job ("Code Style (git clang-format)") could turn red with no message
at all. The step ran `git clang-format --diff` bare, and that command exits **1
because it has a diff** — so under the runner's `set -e` the step aborted on
that line and the reporting branch beneath it never ran. A red badge arrived
with no file, no diff, and no way to tell a formatting violation from a broken
toolchain.

Two more defects sat in the same step. Its pathspec was `src/ ':!src/generated'`,
so nothing under `tests/` was ever style-checked — a new, unformatted test file
landed green. And `clang-format` came from `apt-get install -y clang-format`,
i.e. whatever the runner image ships: LLVM changes formatting defaults between
majors, so the same lines can fail in CI and pass locally with nothing recording
which version judged them.

The pre-fix step was extracted from `github/main` and run under `bash -e` (the
shell the runner uses) against the same three scenarios as the fixed one:

| scenario | old step | new step |
|---|---|---|
| unformatted line in `src/ui/sidebar.c` | exit 1, **no output at all** | exit 1, names the file, prints the diff and the fix command |
| unformatted line in `tests/unit/test_ui_pool.c` | exit 0, "✅ Code is properly formatted" | exit 1, names the file, prints the diff |
| no changes | exit 0, ✅ | exit 0, ✅ |

## Approach

One change per defect, plus a guard so none of them can come back.

1. **Report before exiting.** The step captures the diff and the command's exit
   code (`|| rc=$?`), then: diff present → print it in full plus the fix command
   and exit 1; no diff but rc≠0 → print stderr as "could not check the changes"
   and exit 1; otherwise ✅. A broken toolchain can no longer look green, and a
   violation can no longer look silent.
2. **Judge the same paths locally and in CI.** The pathspec becomes
   `src/ tests/ ':!src/generated'` in both the workflow and
   `scripts/pre-commit-checks.sh`, so the lane a developer actually waits for
   covers what the job covers. `git clang-format --commit <rev>` only reformats
   the *changed lines* of the range, so widening to `tests/` cannot retro-fail
   existing test files.
3. **Pin the formatter.** `CLANG_FORMAT_VERSION: 22.1.8` in the job's `env`,
   installed with `pipx install "clang-format==${CLANG_FORMAT_VERSION}"` — the
   same installer the semgrep job already uses, and the version contributors run
   locally (homebrew llvm 22.1.8). The lane reads that pin out of the workflow
   (so there is no second copy to drift) and prints a note on mismatch; it never
   fails on it, since the local toolchain is the contributor's to choose.

`tests/unit/check_hook_fast_lane.sh` grew a sixth section that reads CI's lint
job out of `.github/workflows/ci.yml` and fails if it stops capturing the exit
code, stops printing the diff it found, drops `tests/` from its pathspec,
unpins the version, or goes back to `apt-get install -y clang-format` — and if
the lane narrows its own pathspec back to `src/` or classifies formatting by
exit code. Nine mutations, one per property, were each caught.

## Tasks

- [x] Fix the reporting order in `.github/workflows/ci.yml` (lint job)
- [x] Add `tests/` to the pathspec, in CI and in `scripts/pre-commit-checks.sh`
- [x] Pin clang-format in CI; read the pin from the workflow in the lane
- [x] Guard all three in `tests/unit/check_hook_fast_lane.sh`
- [x] Document the command + pin in `docs/project/WORKFLOWS.md`

## Verification

- [x] `bash -n` on every touched script; `yaml.safe_load` parses `ci.yml`
- [x] Behaviour table above — old vs new step, extracted from the workflow and
      run under `bash -e`
- [x] Lane integration: a misindented staged line in `tests/unit/test_ui_pool.c`
      now yields `clang-format (staged) FAIL` (before: exit 0, untouched)
- [x] 9 guard mutations each caught; guard passes on the real tree
- [x] `make test` — 76 PASS / 0 FAIL
- [ ] Visual verification — not applicable (no UI change)

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (Code Style command + pinned version)
  - [ ] `docs/project/CONTEXT.md` — no change: its pre-commit bullet describes the
        lane's membership, not the pathspec
  - [x] Ran `bash scripts/check-context.sh` — passed (lane's `check-context` PASS)

## Notes

- The exit-code trap is the same one #1298 fixed in the local lane: 0 = no diff,
  1 = a diff to show. Decide on the output (`^diff --git|^@@`), never the code.
- PyPI's `clang-format==22.1.8` wheel emits byte-identical output to homebrew's
  22.1.8 on the same tree (verified), so the pin is the contributor toolchain
  rather than a second formatter.
- Not addressed: `docs/audit/V16-RESEARCH-2026-08-15.md` notes `pre-merge-check.sh`
  has no clang-format step. The lane covers the staged case, the job covers the
  branch; a third copy in the gate was not worth its runtime.
- Out of scope: `scripts/` and `.githooks/` are shell, not clang-format targets.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
