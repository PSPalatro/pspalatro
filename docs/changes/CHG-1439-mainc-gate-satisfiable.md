---
type: change
status: archived
area: project
tags: [chg, mainc,gate,satisfiable]
created: |
---

# CHG-1439-mainc-gate-satisfiable

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The gate that polices `src/main.c` could not be passed by a commit that carried a main.c change.
It read `git status --porcelain -- src/main.c` — the worktree **and** the index — and failed on any
non-empty output. `git status --porcelain` is non-empty for a *staged* file — the
exact condition a commit that carries the change is in — so the gate fired on the very change it
exists to police. The only ways past were `PSP_LATRO_FORCE_COMMIT=1` (which skips the rest of the
fast lane with it) or `git commit --no-verify` (which skips all of it). A gate whose only pass is a
wholesale bypass trains the bypass: observed while landing #1430, where the `RENDER_TEST_SCREEN`
branch in `src/main.c` had to be committed under `PSP_LATRO_FORCE_COMMIT=1`.

Two smaller defects sat in the same rule. Its message attributed the rule to an "AGENTS.md hard rule
'Do NOT touch main.c'" that does not exist in that form: the actual rule is
`docs/project/CONTEXT.md` Hard Rules #1 — a *coordination* rule ("Do not touch files in ...,
`src/main.c` without checking for concurrent ScreenDef work"), which the code and the semgrep rule
file both restated incorrectly. And the escape it named was the lane-wide one, so the "deliberate"
path cost every other check.

Committed main.c changes were already ignored by design (CI runs this script on a committed tree;
merged main.c changes must not fail it), so this is a local-rule bug, not a policy change.

## Approach

Split the one signal into the two it was conflating, and give the deliberate case a marker that
speaks only for main.c.

- `MAIN_C_UNSTAGED` (`git diff --name-only -- src/main.c`) — the commit being made is **not**
  carrying this edit. Fail: this is the leftover-edit case the rule is actually worried about.
- `MAIN_C_STAGED` (`git diff --cached --name-only -- src/main.c`) — the commit **is** carrying it.
  Deliberate by definition, so pass — but only with `PSP_LATRO_ALLOW_MAIN_C=1`.

The marker is deliberately **not** `PSP_LATRO_FORCE_COMMIT`: `.githooks/pre-commit` treats that one
as "skip the fast pre-commit checks", so reusing it would have made a deliberate main.c commit cost
every other check — a narrow rule routed through a wholesale bypass. `PSP_LATRO_ALLOW_MAIN_C=1` is
read only by the main.c gate; semgrep, context, change-record and clang-format all still run.

The gate's message now states the real rule, names the narrow marker, and warns off both wholesale
escapes. The stale citations in `scripts/semgrep-check.sh` and
`semgrep-rules/no-malloc-free-hot-path.yml` point at `CONTEXT.md` Hard Rule 1 instead.

Behaviour on committed trees is unchanged, so CI (`ci.yml` "Semgrep rules" job) and
`make pre-merge-check` see exactly what they did before.

## Tasks

- [x] Fix step 1 of `scripts/semgrep-check.sh`: unstaged fails, staged passes only when marked
- [x] Narrow marker `PSP_LATRO_ALLOW_MAIN_C=1`, distinct from the lane-wide bypass
- [x] Correct the rule citations in the script header and the semgrep rule file
- [x] Add `tests/unit/check_main_c_protection.sh` (7 cases, runs the real script in a scratch repo)
- [x] Wire it into `tests/unit/Makefile` as `check-main-c-protection` (prereq of `run`)
- [x] Document the marker in `docs/project/WORKFLOWS.md`

## Verification

Local, with the real scripts (fixture uses a stubbed semgrep so step 2 cannot decide the cases):

| Case | Command | Exit |
|------|---------|------|
| main.c staged, unmarked | `bash scripts/semgrep-check.sh` | 1 — names `PSP_LATRO_ALLOW_MAIN_C=1` |
| main.c staged, narrow marker | `PSP_LATRO_ALLOW_MAIN_C=1 bash scripts/semgrep-check.sh` | 0 |
| main.c staged, lane-wide bypass only | `PSP_LATRO_FORCE_COMMIT=1 bash scripts/semgrep-check.sh` | 1 — the bypass is not the marker |
| hook, unmarked | `git commit` with main.c staged | blocked |
| hook, narrow marker | `PSP_LATRO_ALLOW_MAIN_C=1 git commit` | committed, with `check-context`/`semgrep-check`/`clang-format` still PASS |
| committed main.c change | `bash scripts/semgrep-check.sh` at a later HEAD | 0 — CI's path |

- [x] `bash tests/unit/check_main_c_protection.sh` — 7 cases pass
- [x] `make -C tests/unit check-main-c-protection` — target wired and passing
- [x] `bash tests/unit/check_hook_fast_lane.sh` — unchanged (hook still fast-lane only)
- [x] `bash tests/unit/check_test_targets.sh tests/unit/Makefile` — 76 suites, all before `all:`
- [x] `bash tests/unit/check_ci_local_parity.sh` — 7 tokens across 9 CI make invocations
- [x] `make pre-merge-check` (clean build + host suite + cppcheck in CI)
- [ ] Visual verification — N/A, no UI or render change

## Context sync

- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The lane-wide `PSP_LATRO_FORCE_COMMIT=1` skip in `.githooks/pre-commit` is left as it is: it is
  documented as an emergency override, and the point of this change is that main.c no longer *needs*
  it. The two escapes now differ in scope, which is what makes the narrow one meaningful.
- The trap worth remembering: a "deliberate" marker must not also switch off the rest of the lane,
  or the narrow gate is satisfied by a wholesale bypass and nothing has improved.
- `git status --porcelain` is the wrong primitive for "was this change committed?" questions in
  general — it answers "is anything different about the worktree *or* the index", and a commit in
  progress is exactly the case where those disagree.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
