---
type: change
status: archived
area: project
tags: [chg, mainline,checkout,guard]
created: |
---

# CHG-1559-mainline-checkout-guard

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1559 |

## Context

`main` is the ref anyone reaches for when asking whether a fix is present, and it is a **local
branch** — not the integration line. In the `psp-latro` kanban board's default checkout
(`<local>/projects/psp-latro`) that branch is a local line of direct kanban-worktree merges
(`Merge branch 'wt/...'`), so `git show main:<path>` there answers about a line nobody builds
from, with nothing on screen to say so. The clone that tracks the line properly sits next to it
(`<local>/PSP-latro-1`) under a different remote name, and nothing on disk distinguishes the
two.

Measured 2026-09-19 — the board's default checkout:

| fact | value |
|------|-------|
| `refs/heads/main` | `9a486270` `Merge branch 'wt/t_f9f98a57'` (2026-09-07) |
| integration tip (`origin/main` there) | `9ae7f157` — the live tip, `git ls-remote origin main` agrees |
| `main` vs the tip | **13 ahead / 376 behind**, `merge-base --is-ancestor` exits 1 |
| `refs/remotes/github/main` | absent — that checkout's only remote is `origin`, pointing at the canonical repo |
| `merge-base --is-ancestor main github/main` | `fatal: Not a valid object name github/main` (exit **128**) |

The working clone, for contrast: `main` `4c8b5fb4` is an ancestor of `github/main` `9ae7f157`
(0 ahead / 78 behind), and its `origin` is the stale local mirror.

The failure that made this dangerous is the second row's cousin: the same command, the same
shell idiom, and two completely different situations — a **missing** ref and a **diverged**
history. A check that reports one code for both has answered nothing, and "not an ancestor" must
never be read off a ref that is simply absent. #1470 killed the *shadowed* variant of that
(a local branch wearing a remote-qualified name); the missing-vs-diverged variant and the
"`main` is a local line" variant were both still live.

## What changed

**A guard, and it is the exit-code distinction that is the substance:**

- `scripts/check-mainline-checkout.sh` — judges the local `main` against the integration tip and
  gives each situation its own code: `0` OK (ancestor, or no local `main` here at all), `1`
  DIVERGED (a local line — `git show main:` here answers about it), `3` MISSING (no integration
  ref resolves: nothing was judged, and the report says so in as many words), `4` SHADOWED (a
  local branch wears the integration name — refused, per #1470). The integration ref resolves
  through `scripts/lib/mainline.sh` (never a short name handed to git) with the same
  `github/main` → `origin/main` precedence the other callers use, and the remote's URL is printed
  as evidence — a ref whose remote is not the canonical repo is named as such, because a mirror's
  `main` is not the integration line either.
- `tests/unit/check_mainline_checkout.sh` (+ `check-mainline-checkout` in `tests/unit/Makefile`,
  a prerequisite of `run`) — nine cases in throwaway repos, including the one with teeth: a
  guard that answered `1` for a missing ref fails case 1, and a guard that answered `3` for a
  genuinely diverged line fails case 2. It never judges the host checkout, because in the board's
  default checkout the local `main` genuinely is a kanban line and a self-test that judged it
  would be red for every worker.
- `make check-mainline-checkout` — the explicit question.
- `scripts/session-start.sh` reports the verdict as a warning at session start, and no longer
  falls back to the bare `main` for its ahead/behind line: a local branch is not the integration
  line, and the fallback is how the report came to describe a line nobody builds from.
- Docs say it plainly: a section in `docs/project/GIT_WORKFLOW.md`, a paragraph in `AGENTS.md`'s
  Issue Closure section, and a `scripts/README.md` entry.

Rejected: re-pointing the board checkout's `main` at the tip and moving its kanban merges to a
named branch (acceptance criterion 1). It is a mutation of a checkout this lane does not own, it
would strand 13 local commits' reachability behind a rename nobody else can see, and the issue's
own scope correction landed on the second criterion for exactly this reason — the working clone
is already right, so the problem is not staleness but a check that cannot tell two failures
apart.

## Verification

- `bash tests/unit/check_mainline_checkout.sh` — OK (the missing, missing-named-explicitly,
  diverged, ancestor, equal, shadow, shadow-escape-hatch, absent-local-`main`, mirror-note and
  outside-a-repo cases).
- **Teeth check, re-measured when this landed** — the MISSING branch edited to `exit 1` (the
  pre-fix behaviour: one code for both). The suite then prints **two** `ERROR:` lines (both
  missing-ref cases, e.g. `naming the missing ref explicitly answered rc=1, expected rc 3`) and
  exits **1**, so `make -C tests/unit check-mainline-checkout` fails with it; restored, it exits
  0. Measured without a pipe, and the edit is asserted before the run: the first attempt at this
  check silently changed nothing (the pattern did not match) and "passed" — a check that passes
  on an unmodified file is not a check.
- **The real checkouts, re-measured when this landed (2026-09-19)** — the board's default checkout
  no longer shows the defect the issue was filed on: its `refs/heads/main` had been re-pointed at
  its own `origin/main` (`b517920b`, the canonical repo by URL, an ancestor of `github/main` but 7
  commits behind the last fetch), so the guard now reports `OK — refs/heads/main is the
  integration tip itself` there. The worker's original reading (`DIVERGED refs/heads/main is NOT an
  ancestor of origin/main`, 13 ahead / 376 behind, naming the kanban merge commits; and `MISSING`
  with `main github/main`, rc 3) is the history of the defect, not a claim about today — the
  verdicts stay exercised by the suite's fixtures. `make check-mainline-checkout` judges the
  checkout it is invoked from.
- `bash tests/unit/check_mainline_ref.sh` — still OK (the #1470 shadow cases are untouched).
- `bash -n` on the guard, the test and `scripts/session-start.sh`.
- `make test` on the merged tree — `All suites passed`, exit 0. No `.c`/`.h` file is touched by
  this change, so no build surface moves.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/GIT_WORKFLOW.md` (which `main` is authoritative, and the missing/diverged rule)
  - [x] `AGENTS.md` (Issue Closure: `main` is a local branch; ask the checkout)
  - [x] `scripts/README.md` (the new script)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **Where this came from.** The guard, its suite and the wiring were written by a kanban worker
  spawned on the `psp-latro` board — the same tick that started twelve others, before `--park`
  existed to keep an import from starting work (#1576). Its row was parked mid-run, the worker
  kept going, and its output was preserved uncommitted (`258c8be9` on
  `wt/1559-dev--the-default-checkout-s-local-main-is-an-unfetched-kanba`) rather than deleted. It is
  landed here after review: the teeth check and the real-checkout measurement were re-taken (above),
  and the `AGENTS.md` update its draft claimed but did not contain was written. Everything below is
  unchanged from that draft.
- `mainline_full_ref main` still resolves the plain local branch, deliberately: callers that ask
  for the *local* branch (worktree base checks) want exactly that. The defect was never in the
  resolver — it is that a reader treats `refs/heads/main` as the integration line, which is what
  the guard exists to say out loud.
- The guard is not wired into `make pre-merge-check`: in a kanban worktree the shared
  `refs/heads/main` is the primary checkout's kanban line, which no lane can fix from inside its
  own tree. Run it deliberately (`make check-mainline-checkout`), and it reports at session start.
- Follow-up worth an issue, not folded in here: nothing *fetches* in the board's default checkout,
  so its `origin/main` goes stale silently. The guard reports the ref it judged and the remote URL,
  which is what makes that visible; making the fetch happen is a board-dispatcher concern.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
