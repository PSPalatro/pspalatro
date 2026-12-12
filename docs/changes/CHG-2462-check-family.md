---
type: doc
status: done
area: tooling
tags: [change, checks, mainline, 1470, 1559, 2462]
---

# CHG-2462-check-family

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

The repo has a family of checks that answer questions about a checkout: *is this on the
integration line? is it safe to work in? is the tree clean?* Each check is deep; the family
was not. One fact — the integration line — had no owner. The candidate precedence
(`github/main`, then `origin/main`) was written out by hand in a dozen modules, and three
used a different list. Because it was copied rather than asked for, two modules still handed
a **short** ref name to git, and a third fell back to the local `main`.

The short-ref defect is #1470, and it is not cosmetic: git resolves a short name through
`refs/heads/` first, prints only a warning, and every verdict computed through the shadow
belongs to another commit. Two live instances remained:

- `scripts/golden-fast.sh` (`pick_mainline`) scoped the golden tier from `git rev-parse
  --verify "$r/main"`. With `refs/heads/github/main` present it measured the branch against
  that local commit, so the screen set was derived from the wrong base.
- `scripts/branch_reclamation_sweep.py` (`integration_remote`, then `f"{remote}/main"`)
  classified every branch with `git merge-base` / `git range-diff` against the same shadow —
  in the path whose job is deciding what is safe to prune.

The third defect is #1559 in the status path: `scripts/doc-status.py`'s `mainline_ref()`
fell back to `refs/heads/main`, then `HEAD`. In the board's default checkout that local
`main` is a kanban-merge line nobody builds from, so the stamp's freshness was measured —
and passed — against the wrong line.

Two smaller facts repeated the shape. **What a shadow means** was decided separately by
seven callers, each mapping the resolver's exit code to a different outcome. **What counts
as clean** was implemented twice with different semantics: the session report asked
`git status --porcelain` (one untracked file made the tree dirty) and the detached-HEAD guard
asked with `--untracked-files=no` (the same tree was "tracked tree clean"), so one report
could contradict itself.

## Approach

One owner per shared fact; the checks keep their shape.

**The resolver gains the line.** `scripts/lib/mainline.sh` already owned the canonical-fetch
predicate. It now owns the candidate precedence (`mainline_candidates` — `github/main`, then
`origin/main`, then `main` on any other remote whose URL is the canonical repository) and
answers for the line with `mainline_integration_record`: one tab-separated record
`state / name / full-ref / source / reason`, rc `0` OK, `3` SHADOWED, `1` MISSING. A
`SHADOWED` record still carries the remote-tracking ref — safe to *show*, never to *judge*
through — and its reason is the one documented refusal (`mainline_refusal`). Callers render
it and choose only how loudly. Widening the existing module, not adding a sibling, keeps the
shadow rule where it already lived.

**Callers ask instead of listing.** `check-chg-record`, `check-mainline-checkout`,
`session-start`, `workflow/chg-new`, `golden-fast`, `check-unmerged-branches`,
`branch-is-docs-only` and `bootstrap-worktree` no longer carry a loop. `bootstrap-worktree`
keeps its pre-change behaviour deliberately: if the resolved name sits on a remote that is
not the canonical repository, it falls back to the local `main` for its drift report and
lets the base-hygiene preflight warn about the mirror.

**The Python consumers ask too.** `scripts/lib/fix_reachability.py` used to carry a
hand-ported copy of the #1470 rule; `tests/unit/check_golden_fixtures.py` carried its own
candidate list and shadow handling. Both now run `scripts/lib/mainline.sh` and read its
record. `check_golden_fixtures.py` still drives the selection itself because its diagnostic
names each candidate, but the list and the rule come from the resolver.

**Every check emits a verdict.** `scripts/lib/verdict.sh` holds the exit-code contract as
data (`verdict_state`), the emitter (`verdict_emit`, writing `<check>\t<state>\tkey=value`
to `$PSP_VERDICT_FILE` when set) and the gate's three-way reading
(`verdict_gate_outcome`). Human summaries are untouched; stdout is untouched, so every
existing parser still sees what it saw.

**One clean predicate.** `scripts/lib/worktree.sh` answers `worktree_tracked_dirty` (index
and working tree — what `git checkout .` discards) and `worktree_dirty` (plus untracked).
The tracked/untracked distinction is made there once; the detached-HEAD guard and the
session report both ask it, and the report now says `yes (N untracked file)` rather than
calling the tree dirty.

**The merge gate keeps three outcomes.** Step 0c reads `verdict_gate_line`: *ok* passes,
*findings* warns, *could-not-audit* **fails**. The old wiring printed the same soft warning
for the last two, which is the collapse the gate exists to prevent. Step 0c-2 does the same
through `verdict_state`.

## Tasks

- [x] Widen `scripts/lib/mainline.sh`: candidate precedence, integration record, one
      refusal, executable CLI for the Python consumers (stories 1, 2, 6, 7, 24)
- [x] Migrate the bash callers off their own candidate lists (stories 2, 3)
- [x] Fix the golden path's short ref (`golden-fast.sh`) — story 4, defect 1
- [x] Fix the reclamation path's short ref (`branch_reclamation_sweep.py`) — story 4,
      defect 2
- [x] Remove the local-`main` fallback from the status path (`doc-status.py`) — story 5
- [x] Make the Python consumers ask the resolver — story 8
- [x] Add the verdict module and emit from the family's checks — stories 9, 10, 12
- [x] Keep the merge gate's ok / findings / could-not-audit three-way — story 11
- [x] Add `scripts/lib/worktree.sh` and use it in the report and the detached-HEAD guard —
      stories 13, 14, 15, 25
- [x] Compose the session report from the resolver, the clean predicate and the guard's
      verdict — stories 15, 16
- [x] Add `tests/unit/check_check_family.sh`: resolver interface (3 states), both live
      defects with controls, gate three-way, clean-predicate agreement, Python drift
      (stories 18, 19, 24)
- [x] Gloss the new vocabulary: integration line, shadowed ref, integration refusal,
      verdict, tracked-dirty (story 21)
- [x] Cite #1470/#1559 in the code that enforces them (story 22)

## Verification

- [x] `make -C tests/unit run` — exit 0 (every check prerequisite, including the new
      `check-check-family`, and every C suite).
- [x] `make pre-merge-check` — exit 0 (change record, unmerged-branch audit, stale-worktree
      scan, doc corpus, clean build, cppcheck, visual/dev builds, host suite, memory budget).
- [x] `bash tests/unit/check_mainline_ref.sh` — PASS (the original #1470 controls, including
      the shadow refusal on `verify-fix-sha`, `check-unmerged-branches` and
      `check-chg-record`).
- [x] `bash tests/unit/check_mainline_checkout.sh` — PASS (MISSING / DIVERGED / SHADOWED are
      told apart; the MISSING result still says a missing ref is not a diverged one).
- [x] `bash tests/unit/check_mainline_doctrine.sh` — PASS (the canonical-fetch predicate is
      still one rule and both callers flip together when the URL stops being canonical).
- [x] `bash tests/unit/check_unmerged_branches_selftest.sh` — PASS (squash reads landed, new
      work is a finding, merged is silent).
- [x] `bash tests/unit/check_detached_head_work.sh` — PASS (the untracked-only control,
      which is the case the session report now agrees with).
- [x] `bash tests/unit/check_branch_docs_only_selftest.sh` — PASS.
- [x] `bash tests/unit/check_doc_status_selftest.sh` — PASS, including the new case: with no
      integration ref the check fails "freshness unknown" instead of measuring against local
      `main`.
- [x] `bash tests/unit/check_golden_fixtures_selftest.sh` — PASS.
- [x] `bash tests/unit/check_check_family.sh` — PASS (new).
- [x] `python3 tests/unit/branch_reclamation_control.py` — PASS, 8/8 (the control carries
      the resolver now).
- [x] `python3 tests/unit/lease_reachability_control.py` — PASS (the lease claim path asks
      the resolver through `fix_reachability`).
- [x] `python3 tests/unit/dispatch_already_landed_control.py` — PASS.

**The two live defects, before and after.** Each was driven through the shipped script on
the same fixture: `refs/remotes/github/main` at the tip, `refs/heads/github/main` one commit
behind.

| path | pre-change | after |
|---|---|---|
| `golden-fast.sh --print-only` | rc 0, scoped `menu:0` from the local branch | rc 2, "refusing to scope the golden tier against a shadowed name: refs/heads/github/main shadows …" |
| `branch_reclamation_sweep.py --json` | rc 0, classified branches against the local branch | rc 2, "refusing to sweep against a shadowed mainline: refs/heads/github/main shadows …" |
| `doc-status.py --check` with no remote ref | rc 0, freshness measured against `refs/heads/main` | rc 1, "distance to the mainline could not be measured — freshness unknown" |

**Controls re-run** (the second state of each pair, so a rule cannot silently stop biting):

- the resolver's shadow case vs the same fixture with `refs/heads/github/main` removed;
- `golden-fast` under a shadow vs the same fixture without it (`menu:0` scoped);
- the reclaim sweep under a shadow vs the same fixture without it (`at-risk` reported);
- the clean predicate on untracked-only work vs the same file tracked and edited
  (`tracked-dirty` flips);
- the gate's `findings` vs `could-not-audit` (`warn` vs `fail`, asserted different);
- `check_golden_fixtures.py` with no candidate list vs the resolver's canonical-URL path
  (`upstream/main` resolves, #1606).

## What I did not establish

- **Every check in the repo does not have a verdict.** The verdict module covers the checks
  whose exit codes the merge gate reads (`check-chg-record`, `check-unmerged-branches`,
  `check-mainline-checkout`, `check-detached-head-work`, `check-orphan-stashes`,
  `branch-is-docs-only`, `golden-fast`). `check-doc-index.py`, `check-context.sh`,
  `check-conflict-markers.sh` and the build rows still return codes without a state. They
  are outside the family the spec named, and adding states changes no caller.
- **Callers outside the family were not migrated.** `scripts/dispatch.py`
  (`DISPATCH_INTEGRATION_REF`) and `scripts/dispatch_worktree.py` (`BRANCH_REF`) still name
  `refs/remotes/github/main` / `github/main`. The first is already full; the second is read
  by the dispatch path, which is out of scope. Both are candidates for the next pass.
- **A checkout with no canonical remote now gets no default integration line.** The
  resolver's precedence stops at the documented names plus canonical-URL remotes; a fork
  whose only remote is non-canonical is not silently judged against it. Naming the ref
  explicitly is the escape hatch. That fail-closed choice is deliberate but was not
  exercised against a real fork checkout.
- **`make pre-merge-check`'s build rows** depend on the host PSP toolchain; the verification
  above is the check family, not a PSPSDK build.
- **The gate's could-not-audit failure was not exercised end to end** through
  `pre-merge-check.sh` (it would need a broken remote in the live checkout). The mapping it
  calls is tested directly (`verdict_gate_line`), and the wiring is asserted.

## Context sync

- [x] `docs/project/GIT_WORKFLOW.md` — new "Shared facts the checks ask for (#2462)"
      section: the resolver record, the shadow policy, the clean predicate, and the verdict
      states. The "cut from mainline" step now says to ask the resolver.
- [x] `GLOSSARY.md` — integration line, shadowed ref, integration refusal, verdict,
      tracked-dirty.
- [x] `docs/changes/INDEX.md` — this record's row.

## Notes

- **The diff is behaviour-preserving except where the spec asked for a difference.** The
  intended deltas are: the golden tier and the reclamation sweep refuse a shadow instead of
  producing a wrong verdict; the status page fails closed when no line resolves; the gate
  fails instead of warning on *could-not-audit*; and the session report says
  `yes (N untracked file)` where it used to say `no (unstaged changes)`. Each is a defect
  fix or the point of a story, and each is named above.
- **Why the resolver, not a new module.** Deleting the rule from the resolver would make it
  reappear in every caller. The bug was that the *line* and the *policy* were never moved
  alongside the shadow test; widening that module is the smallest move that gives the fact
  one home.
- **The Python seam is a subprocess on purpose.** Two real runtimes, one rule. The drift
  test asserts `fix_reachability` calls `mainline.sh` and no longer contains
  `refs/remotes/{ref}`; a future refactor that re-ports the rule fails it.
- **`mainline_record_field` uses awk, not `read`.** An IFS of tab is whitespace, so bash's
  `read` collapses the two empty fields a MISSING record carries and shifts source/reason
  into the wrong slots. awk preserves positional fields.

## See Also

- [[docs/changes/CHG-1470-mainline-ref-resolution|CHG-1470]] — the shadow rule this works
  preserves, and the first two modules that needed it
- [[docs/changes/CHG-1559-mainline-checkout-guard|CHG-1559]] — a missing ref is not a
  diverged one; the status path's local-`main` fallback was the same defect
- [[docs/changes/CHG-2328-drop-stale-backup-refs|CHG-2328]] — a remote is the line by URL,
  not by name
- [[docs/changes/CHG-2441-detached-head-guard|CHG-2441]] — the untracked-only control the
  clean predicate now agrees with
- [[docs/project/GIT_WORKFLOW|Git Workflow]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
