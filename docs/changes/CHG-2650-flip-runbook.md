---
type: doc
status: done
area: project
tags: [publication, release, runbook]
---

# CHG-2650-flip-runbook

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-03 |
| Last updated | 2026-12-03 |
| Owner | build agent |

## Context

The move that makes the tree publishable is merged (`4979e246`): 43 paths untracked, the guard
live, the documents corrected, the README swapped for variant B. The publication itself has no
procedure. Every decision exists (#2606's map, #2613's squash, #2615's licence position) and the
tools exist (`tools/first_commit.py`, `tools/export_public_tree.py`), but nobody had written down
the order to run them in, what each step's output must say, or how to get back out of a step that
went wrong. The moment the flip happens is the worst moment to invent that order.

Two facts this work had to establish, because the runbook is only as good as its preconditions:

- **A second record cannot share #2613's id.** `chg-new.sh 2613` refuses — `CHG-2613-export-public-tree.md`
  already exists, and a duplicate id is a finding in `scripts/check-chg-record.sh`. The runbook is a new
  deliverable under the map, so it got its own ticket: #2650, a sub-issue of #2606, blocked by
  #2618 and #2617.
- **The tree still contradicted its own `NOTICE`.** `NOTICE` line 20 says the tree contains no
  "screenshot or capture of the game's rendered output"; the 68 golden frames under
  `tests/integration/golden/` were exactly that, and they were still tracked when this branch was
  cut. #2617 closed while the branch was open, with option 1: keep the harness and the map, drop the
  frames (`docs/research/goldens-decision.md`). The decision is a **flag, not a guard arm** — the
  private tree keeps the frames for the local pixel gate — so the runbook passes `--drop-goldens`
  on both tool invocations and says why the manifest's "deferred to #2617" line is now stale text.

## Approach

- **One document, ten steps, one act each.** Step 1 is the pre-flight (the four gates plus the two
  tool selftests); 2–5 build and verify locally; 6–7 create the repository empty; 8 is the push;
  9–10 verify the public repo and take the first CI run.
- **Every step has a check that is a verdict, not a mood.** Gate outputs are quoted as the exact
  line the executor compares (`verdict: ok — …`, `0 survive`, `removed 0 path(s), 0 B`). Where a
  tool's report is the measurement, the runbook adds an independent control — the guard run against
  the snapshot, the archive sha256 recomputed from the snapshot's blobs, the log pathspec run by
  hand — because a tool that is the only witness to its own success is a single point of failure.
- **The gates run inside the export, not in the worktree.** `check-doc-index`, `check-public-tracker`
  and `check-context` are run from the exported tree's own copies. The portability lint cannot run
  there: an export has no `.git`, so `check-docs-portable.py --root <export>` exits 2 `nothing
  judged` (measured). The runbook says so explicitly and runs it on the snapshot instead — exit 2
  is neither green nor red and must not be counted as green.
- **Creation and publication are separate steps, and `--push` is named as the line.** `gh repo
  create --source … --remote public` without `--push` creates an empty public repo, reversible with
  `gh repo delete`. Step 8, `git push --set-upstream public main`, is the one with no rollback:
  deleting the repo afterwards does not guarantee erasure, and anything fetched or forked in the
  interval is out.
- **The refspec is `main`.** Never `--all`, `--mirror` or `--tags`: the 53 claim refs stay on the
  private remote (#2622), and step 5 rehearses the transfer into a throwaway bare repo so "one
  branch" is a measurement before it is a public fact.
- **The notice is checked against `git ls-tree`**, not against the document. The negative claims
  (no licence file, no Lua/archive/save state, no derived art or screenshots, no golden captures)
  and the positive ones (six font files recorded unresolved, `make assets-from-game` named in
  `NOTICE`, the `Copyrighted assets` section in `CONTRIBUTING.md`) each get a command.
- **What the flip does not do is its own section**, because the failure mode of a runbook is
  implying more than it performs: the private history stays (4,076 commits), issues and PRs do not
  migrate (#2614), nothing is tagged or released, the corpus rename is not performed, no pixel claim
  is made (#2617), and the local landing gate's `--expect disabled` becomes wrong (#2589) without
  being fixed here.

## Tasks

- [x] Establish the change-record id: #2613 is taken, so #2650 was filed under #2606
- [x] Write `docs/project/flip-runbook.md`: ten steps, check and rollback per step
- [x] Name the counsel gate (#2618) and apply #2617's decided shape (`--drop-goldens` on both tools)
- [x] Quote each gate's verdict line and say what the gate proves
- [x] Snapshot step: `first_commit.py --mode squash --ref origin/main --drop-goldens --apply`, verdict quoted verbatim
- [x] Snapshot verification: guard on the snapshot, one ref, log pathspec, blob extensions, archive sha256 recomputed
- [x] Export step: `export_public_tree.py` over the snapshot, doc gates from inside the export
- [x] Record the portability lint's exit 2 on an export as a not-judged, with the snapshot as the place it runs
- [x] Creation step: name, visibility, description, topics, and no `--push`
- [x] Push step named as the irreversible line; `--all` / `--mirror` / `--tags` refused in prose
- [x] Post-push verification: refs, no claims refs, no game object, archive digests, notice against `git ls-tree`, CI state
- [x] First CI run: `pull_request`-only trigger, `check-ci-runs.py`, the three known red causes
- [x] Rollback per step, and the one step that has none
- [x] Index the document in `docs/README.md`

## Verification

- [x] `make check-no-game-assets` → `game-asset guard: 1714 tracked path(s) classified, none game-derived`
- [x] `bash scripts/check-primary-checkout.sh` → exit 0, primary worktree on `main`
- [x] `make check-docs` → exit 0, 153 documents, portability ok, 28/28 tracker verdicts
- [x] `make -C tests/unit check-no-game-assets-selftest` → exit 0
- [x] `make -C tests/unit check-export-public-tree` → 25 passed, 0 failed
- [x] `python3 tools/first_commit.py --mode squash --out <tmp>` (dry run) → plan only, 7 s
- [x] `python3 tools/first_commit.py --mode squash --ref origin/main --drop-goldens --out <tmp> --apply`
      at `f7b150c8` → exit 0, `verdict: ok — no excluded path in the tree, no excluded blob in the
      object graph, the archive's sha256 is absent, and the ticket's log pathspec is empty`; 1 commit /
      1,643 files / 5.09 MiB `.git`; 1,255 excluded blobs known, 0 survive, 13 shared; 2 archives
      known, 0 present; log pathspec 0
- [x] `python3 tools/export_public_tree.py HEAD <tmp> --drop-goldens` over that snapshot → exit 0,
      1,643 files / 14.11 MiB, `removed 0 path(s)`, `findings none`, `references to removed paths —
      0 line(s)`, `verdict ok`
- [x] the snapshot keeps 4 files under `tests/integration/golden` (map, README, two harness
      scripts) and no `.raw`/`.png` frame — #2617's decided shape
- [x] `check-doc-index.py --root <export>` → exit 0; 152 documents (the #2617 decision page included)
- [x] `check-public-tracker.py --selftest` and `check-public-tracker.py` in the export → exit 0
- [x] `scripts/check-context.sh` in the export → `Context check passed — all references valid`
- [x] `check-docs-portable.py --root <export>` → **exit 2, `nothing judged`** (no `.git`); the same
      lint against the snapshot → exit 0
- [x] `make edit-gate` on this branch → `verdict: ok — 0 suite(s) in 1s of 60s`, docs-only diff
- [x] `make check-docs` on this branch (with the document and its index row) → exit 0

## Context sync

- [x] No — change is internal, no context update needed

## Notes

No repository was created and nothing was pushed; the runbook is the document, not the act.

The document publishes with the tree, so its issue numbers point at the private tracker until
#2614 moves triage. It names the private repository and its history because that is what it is
about; it carries no session id, agent handle or local absolute path (`check-docs-portable` holds
this).

Follow-ups the runbook deliberately does not perform: the stale `goldens deferred to #2617` line in
`tools/export_public_tree.py` and the matching text in `tools/first_commit.py` (the tools' text
predates the decision), #2589's `landing-gate` stage C, #2610's CI-truth edits to `AGENTS.md`,
`README.md` and `docs/project/WORKFLOWS.md`, and the corpus-wide rename the repository name implies.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/project/flip-runbook|The flip runbook]]
- [[HOME|Back to Home]]

## Follow-up (same issue, 2026-12-03): the export gate could not judge the export

The runbook recorded that `check-docs-portable.py --root <export>` exits 2 `nothing judged`, because an
export has no `.git` and `scrub_docs.tracked_docs_files` shells `git ls-files`. That is the
could-not-audit-reads-as-pass shape, on **the tree that becomes public** — the one artefact the gate most
needs to judge.

Fixed here: the function falls back to walking `docs/` when git cannot answer, so a plain directory is
judged. Measured on an export of `origin/main` with `--drop-goldens`: 835 files judged, `ok`. The selftest
gained both directions — a plain directory with a leak is refused (rc 1), a clean one passes — and
reverting the fix makes it fail with `nothing judged`, so the case has teeth.

The runbook's caveat is replaced: every doc gate now runs **on the export**.
