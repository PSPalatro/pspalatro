---
type: change
status: archived
area: project
tags: [chg, import,park]
created: |
---

# CHG-1576-import-park

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`scripts/import-github-issues.sh` imports every open issue onto the `psp-latro` kanban board and gives each the status its labels map to. That mapping is a statement of *intent* — and on a board whose dispatcher is live, intent is not a park. This change record exists because of that gap, measured rather than argued:

- 13 rows created with `--initial-status blocked` and immediately re-blocked with `hermes kanban block <id> "<reason>"` were **all spawned**. Seven workers started within a minute; the tick logged at `11:36:23` reads `kanban dispatcher [psp-latro]: spawned=12`.
- Every row on that board that has stayed blocked for days carries a kind (`block_kind = needs_input` / `capability`, `block_recurrences = 1`); the kind-less ones read `block_kind NULL`. A kind-less `block` is not a park — the dispatcher promotes and spawns it.
- `--initial-status` accepts only `{blocked, running}` (`hermes kanban create --help`), so there is no park-by-create; a park has to be a second command after the create.
- `schedule` does park: `scheduled` is outside the dispatcher's promote/spawn set, and the board's `running` count held across ticks afterwards.
- Scheduling an *already running* task does **not** reliably kill its worker. One kept writing files for eleven minutes after its run row was closed as `scheduled`, and was only found by grepping `ps` for the worker profile — the board said parked while a worker was still working.

Filed as #1576. The indirect cost is the interesting part: the accident is what makes the importer's missing park a defect worth a guard rather than a note, because the failure is *silent* — the board looks parked, the workers are real.

## Approach

The importer gains three flags, and the park is verified against the column the dispatcher reads:

- **`--only "<N> <N> …"`** — import a pinned list instead of every open issue. This was the actual need: the board was 19 issues behind the tracker, but only some of those are work items, and satisfying it took a hand-written variant of this script.
- **`--park`** — schedule each created row (`hermes kanban schedule`, label-derived reason naming the owning session where there is one), then read every created id back out of the board DB (`~/.hermes/kanban/boards/<board>/kanban.db`, overridable with `KANBAN_DB`) and require `status='scheduled'`. Anything else prints `PARK FAILED`, names the escaped rows with their real status, prints the recovery command for each, and exits non-zero.
- **`--dry`** — print the exact create/park commands and write nothing.

A preflight now reports the board's running-task count and says plainly that a created row can be spawned within one tick, so the operator meets the consequence before the import instead of after it. The park reason is label-derived: `in-progress` → "marked in-progress on GitHub — a session already owns it"; `hardware` → "requires real hardware to verify"; otherwise "parked on import; release when a worker should take it".

The park is `schedule` and not `block` because of the measurement above: a block without a kind is promoted back and spawned, so a script that blocked would be reporting a park it does not have.

## Tasks

- [x] `--only` / `--park` / `--dry` in `scripts/import-github-issues.sh`, with the header rewritten to state what an import does to a live board
- [x] preflight: running-task count + the spawn warning; `--park` announced when set
- [x] post-import verification against the board DB, non-zero exit and named rows on failure
- [x] `tests/unit/check_import_park.sh`: stubbed `gh` + `hermes` writing to a temp board DB (no network, no real board), wired into `make -C tests/unit run` as `check-import-park`
- [x] teeth: the suite's own stub can be told to drop the schedule, and the run must then fail — removing the verification block turns 23 green checks into 20 green / 3 red
- [ ] decide whether the board should be inventoried against the tracker on a schedule (the snapshot problem) — **out of scope here**, recorded on #1576

## Verification

- `bash tests/unit/check_import_park.sh` (the `check_*.sh` name is the repo's convention for a shell guard suite — `tests/unit/test_*` in .gitignore means binaries) → **23 checks: 23 passed, 0 failed**.
- Same suite with the verification block disabled (`if [ -n "$ESCAPED" ]` → `if [ -n "" ]`) → **20 passed, 3 failed** (`exits non-zero when the park did not hold`, `names the failure`, and the recovery-command check). Restored → 23/23 again. The guard is not decoration.
- The suite's "broken board" case is the defect itself: a stub whose `schedule` leaves the row `ready` must fail the import.
- Real dry run against the live board: `bash scripts/import-github-issues.sh --dry --only "1576 1565" --park` — reports `Board 'psp-latro' currently running: 1 task(s)`, warns the dispatcher is live, prints both planned create commands and the park line, creates nothing, and the board's status counts are unchanged afterwards.
- `make -C tests/unit check-import-park` runs the suite through the Makefile wiring.
- `make test` — the aggregate that runs the check targets (this suite among them) and then every unit suite: `All suites passed`, 535 PASS, exit 0.
- The arg loop had a real bug, found by the suite's first run: `--only` did `shift 2` and then fell through to the shared `shift`, so the flag *after* `--only` was swallowed (`--park` silently became 0) and a trailing `shift` on an empty list aborted the script under `set -e`. Fixed with `continue`; the first run showed 10/23 with exactly those symptoms.

## Context sync

- `scripts/import-github-issues.sh` header rewritten: what an import does to a live board, why `--park` is `schedule` and not `block`, and how to release a parked row.
- `tests/unit/Makefile`: `check-import-park` target added to `run` and `.PHONY`, in the shape of the existing `check-issue-lease`.
- `scripts/README.md` does not list this script, so nothing there needed syncing.

## Notes

The workspace this came out of is worth recording, because it is the part that is not in the diff:

- The 13 spawned workers left **no remote trace** — no `wt/*` refs, no local commits, no PRs, no issue comments; their 13 worktrees sat at their base commit with 0 dirty files. One was an exception in the other direction: the worker for the `#1559` row (spawned by the 11:36 tick, pid 38556) kept working after its row was parked and had produced a mainline-checkout guard (`scripts/check-mainline-checkout.sh`, `tests/unit/check_mainline_checkout.sh`, `docs/changes/CHG-1559-mainline-checkout-guard.md`, plus wiring). It was snapshotted to `<local>/tmp/t_69583f1d-wip` and landed as an explicitly labelled WIP commit `258c8be9` on branch `wt/1559-dev--the-default-checkout-s-local-main-is-an-unfetched-kanba` — **unreviewed**, not a fix claim for #1559.
- The 13 rows are parked as `scheduled` on the board; releasing one is `hermes kanban --board psp-latro unblock <task-id>`.
- The `multi-agent-kanban` skill was corrected in the same session with the measurements above, including the correction that scheduling a running task does not reliably stop its worker.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
