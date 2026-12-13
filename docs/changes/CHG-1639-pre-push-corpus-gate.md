---
type: change
status: archived
area: project
tags: [chg, pre,push,corpus,gate]
created: |
---

# CHG-1639-pre-push-corpus-gate

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

Every repo-hygiene gate here ran at a **local** moment: the commit lane
(`scripts/pre-commit-checks.sh`, from `.githooks/pre-commit`) and `make pre-merge-check` before a
push. Both are moments the agent that created a state is in a position to skip, and CI is refused
account-wide (#1532, `gh run view` → 0 steps), so nothing server-side backstopped them.

Measured, that gap landed a broken `main`. `docs/changes/CHG-1615-lease-false-failure.md` shipped
with **no row in `docs/changes/INDEX.md`**:

1. `09a0d4f8` added the record **and** its row on `wt/1615-lease-false-failure`;
2. `102efefc` ("Merge remote-tracking branch 'github/main' into wt/1615-lease-false-failure")
   merged main in, and the `INDEX.md` resolution kept main's rows and dropped the branch's own;
3. net effect: the branch's `INDEX.md` was **identical to main's**, so the merged PR
   (`59589cbc`) reported no `docs/changes/INDEX.md` in its changed files at all — the addition and
   the removal had cancelled out, and a reviewer reading the diff had nothing to see;
4. `main` then held **173 rows against 174 records**, and because that check is in the commit lane
   and in pre-merge step 0h, every lane's commit and gate failed until #1637 repaired it.

The commit lane would have caught it. What was missing was not a check but a **moment**: the
seconds before the ref leaves the machine, which is the last one a local lane can reach.

## Approach

1. **A new moment, not a new gate.** `.githooks/pre-push` → `scripts/pre-push-checks.sh` runs two
   shipped scripts — `check-doc-index.py` (hard) and `check-conflict-markers.sh --head` (hard) —
   and adds no rule of its own. The commit lane's membership rule (#1298) applies unchanged: a
   check belongs here only if it costs ~seconds **and** one push can break it. No build, no suite,
   no `make`.
2. **The two checks run in parallel.** They are independent and read-only, so the lane costs the
   slower one rather than their sum. Bash 3.2 has no `wait -n`, so each check is a background
   subshell writing its own captured output and its own exit code to a private file; the verdicts
   are read back from those files, never off a shared stream.
3. **The diagnostic names the two counts.** `check-doc-index.py`'s rule 2 already refused a corpus
   file its index does not name; it now also prints `corpus tally: <dir> holds N file(s), <index>
   names M of them — K unnamed` beside the defect. Drove it by hand against the real tree: dropping
   CHG-1637's row printed `docs/changes holds 178 file(s), docs/changes/INDEX.md names 177 of them
   — 1 unnamed`, exit 1; restoring the original bytes returned it to clean.
4. **`check-chg-record.sh` is deliberately NOT in the lane**, although the issue proposed it as an
   advisory third check. Measured serial on this tree it was the most expensive of the three
   (median 633 ms over five runs, min 519 ms; `check-doc-index.py` 494 ms median, min 380 ms;
   `check-conflict-markers.sh` 275 ms median, min 248 ms) and in the test's fixture it cost ~0.9 s
   against ~0.2 s for the entire rest of the lane — because its cost is fixed per-invocation git
   work, not tree size. Being *advisory* it could never refuse a push, so it bought a line of
   output and ~60% of the budget. The class it covers is covered: the coverage half of it (a record
   added with no row added) is exactly what the corpus check now refuses hard at this moment, and
   the branch-local id/H1/row rules are a hard step 0 of `make pre-merge-check` (no skip) and a
   hard commit-lane check when the commit carries the record.
5. **Ref policy.** git hands the hook the ref list on stdin (`<local ref> <local sha> <remote ref>
   <remote sha>`). A push of `main`/`master`/`develop`/`prod`/`production`, or of a tag, does not
   fail closed on a corpus row: main carries merges `make pre-merge-check` already gated and a tag
   names a tree already reviewed. Those refs **skip** the corpus check and say so; the
   conflict-marker check still runs, because it is about content rather than about a branch's own
   record. A deletion (all-zero local sha) is not a feature ref either. With no ref list on stdin
   the lane judges the current branch, so it is usable by hand.
6. **Escapes stay deliberate and loud.** `PSP_LATRO_SKIP_PRE_PUSH=1` skips the lane with a warning
   that names what is no longer checked and points at `make pre-merge-check`. The reason is the one
   #1298 recorded one moment earlier: a hook with no escape gets `--no-verify`'d and then protects
   nothing. It is documented in `docs/project/GIT_WORKFLOW.md` beside the other escapes.
7. **Both hooks are installed together.** `scripts/install-hooks.sh` now checks/installs
   `pre-commit` **and** `pre-push` (it previously handled `pre-commit` only), because a checkout
   carrying one moment of a two-moment lane is a checkout these docs misdescribe.
8. **The subject is stated, not implied.** The lane judges the checkout it runs in (working tree +
   `HEAD`), exactly as the commit lane does, so a working tree that fails the corpus check refuses
   the push until the change is committed or stashed. Recorded in the header and in
   `GIT_WORKFLOW.md` rather than left for a reader to infer.

## Tasks

- [x] `scripts/pre-push-checks.sh` — the lane: the two hard checks in parallel, the ref policy, the
      skip, the loud escape, a measured total
- [x] `.githooks/pre-push` — the hook shim (`exec bash scripts/pre-push-checks.sh "$@"`), passing
      git's ref list through untouched
- [x] `scripts/check-doc-index.py` — the corpus tally printed beside an unindexed record (#1639);
      header rule 2 updated to say so
- [x] `scripts/install-hooks.sh` — installs `pre-commit` and `pre-push` together
- [x] `tests/unit/check_pre_push_hook.sh` — real pushes in a throwaway repository (new)
- [x] `tests/unit/check_hook_fast_lane.sh` — section 7 pins the pre-push lane's shape (#1639)
- [x] `tests/unit/Makefile` — `check-pre-push-hook` in `run:` and `.PHONY`
- [x] Docs: `docs/project/GIT_WORKFLOW.md` (the moment, the policy, the escape),
      `docs/project/WORKFLOWS.md`, `docs/project/CONTEXT.md`, `scripts/README.md`

## Verification

- [x] **The gate bites at a real `git push`.** `tests/unit/check_pre_push_hook.sh` builds a
      throwaway repository (real hook, real lane, real shipped scripts, minimal corpus) and pushes:
      a branch whose record has no `INDEX.md` row is **refused, exit 1**, the remote never receives
      the ref, and the output names the record (`unindexed: docs/changes/CHG-3-orphan.md`) **and
      both counts** (`docs/changes holds 2 file(s)`, `names 1 of them`). 14 cases, all green.
- [x] **The cost is measured, not asserted.** The same suite times the hook on a docs-only push
      through a single-process timer (so the measurement is not inside the window it measures):
      **430–509 ms** over repeated runs, against a 1000 ms budget the test enforces. On this tree
      the lane's own total is **0.51 s** and the whole invocation **0.73 s** including shell
      start-up. Serial baselines over five runs, this tree: `check-doc-index.py` 380–706 ms,
      `check-conflict-markers.sh --head` 248–340 ms, `check-chg-record.sh` 519–735 ms.
- [x] **The escape is loud and it works.** `PSP_LATRO_SKIP_PRE_PUSH=1` pushes the same refused
      branch, exit 0, with the warning as the first line of output (case 3).
- [x] **A non-feature ref does not fail closed.** A push of `main` carrying an unindexed record
      succeeds (exit 0) and reports `skip (not a feature ref)` (case 4).
- [x] `bash tests/unit/check_hook_fast_lane.sh` — `OK — … pre-push lane is seconds-scale …, 7 checks
      pinned`, including the new section 7 and the `install-hooks.sh` pin.
- [x] `python3 scripts/check-doc-index.py` — clean on this tree; `bash
      tests/unit/check_doc_index_selftest.sh` — 21 cases green after the tally change.
- [x] `bash tests/unit/check_test_targets.sh tests/unit/Makefile` — 81 suites, every one wired.
- [x] `make test` — full host suite green (see the handoff comment for the run).
- [x] `bash scripts/pre-commit-checks.sh` and `bash scripts/check-chg-record.sh` — clean on the
      branch's own commit.

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/CONTEXT.md` (the hook list gained the pre-push lane and its escape)
  - [x] `docs/project/WORKFLOWS.md` (the push-time moment, next to `make pre-merge-check`)
  - [x] `docs/project/GIT_WORKFLOW.md` (the moment, the ref policy, the escape, the subject)
  - [x] `scripts/README.md` (the new script)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The first design kept `check-chg-record.sh` and failed its own budget.** With all three checks
  the fixture's docs-only push measured 1448 ms and the lane's own total 1.13 s — over the second
  the accept-by asks for, and the culprit was the advisory check, not the corpus one. The
  measurement is what changed the design; the numbers are in Approach §4.
- **Per-check millisecond figures are deliberately absent** from the lane's rows. Under parallelism
  each check's own clock includes the contention from its siblings (a 0.40 s check reported 0.70 s),
  so a per-check number would measure the scheduling rather than the check. The total is the figure
  the budget is about.
- **Rejected:** (a) climbing the whole of `pre-merge-check.sh` into the push (that is the #1298
  trap one moment later); (b) running the corpus check against the *pushed commit's* tree by
  materialising it into a temp checkout — the shipped checker reads the tree, a full checkout of
  this repo is not seconds-scale, and a hybrid of the pushed `docs/` with the local sources would
  resolve citations against the wrong tree; (c) path-gating the corpus check on the pushed range —
  a false skip is the one outcome this moment exists to prevent, and the check is already
  sub-second.
- **Follow-up, not done here:** the board's own workers push from worktrees whose `github/main` is
  fetched by hand; the lane does not fetch anything (it must not — a network call in a pre-push
  hook is a new failure mode), so a badly stale `docs/changes/INDEX.md` can be refused for a row
  that landed after the last fetch. The refusal names the file and the counts, and the fix is
  `git fetch github && git merge github/main`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
