---
type: doc
status: done
area: project
tags: [git_workflow]
---

# PSPalatro Git Workflow

**Current** — Branch, PR and merge flow.

One integration branch: `main`, on the remote that points at `scotthawes/PSP-latro`.
There is no `develop`, no `master`, and no `release/*` branch.

**The remote's *name* is not what makes it the line — its URL is.** The canonical repo has
appeared under both names here: some checkouts call it `github`, others `origin` (the
`PSP-latro-clean` checkout has both, pointing at `github.com/scotthawes/PSP-latro.git`).
Resolve the remote by URL, and never read a stale `main` as current.

## Which `main` am I reading? (#1559)

`main` is a **local branch**, and it is not the integration line. Where a checkout has one, it
is a local line of direct kanban-worktree merges, so `git show main:<path>` there answers a
question about a line nobody builds from — with nothing on screen to say so.

**Dated snapshot — measured 2026-09-19, not current fact.** Both checkouts named below have
since been removed (`<local>/PSP-latro-1`, and `<local>/projects/psp-latro` with the
kanban board); the numbers are kept as the observation that motivated the rule, not as a
description of any checkout that exists today. Re-measure before quoting them.

| checkout (at 2026-09-19) | remote for the canonical repo | `refs/heads/main` there |
|----------|------------------------------|-------------------------|
| the working clone `<local>/PSP-latro-1` | `github` | `4c8b5fb4` — an ancestor of the tip, **0 ahead / 78 behind** |
| the board's default checkout `<local>/projects/psp-latro` | `origin` | `9a486270` `Merge branch 'wt/…'` — **13 ahead / 376 behind** the tip `9ae7f157` |

So the rule is about the **ref**, not the path:

- Read the **remote-tracking** `main` (`refs/remotes/github/main`, or that checkout's
  `origin/main`). Never `refs/heads/main` — not for `git show`, not for `git log`, not for a
  reachability check.
- A **missing** ref is not a **diverged** one. `git merge-base --is-ancestor main github/main`
  fails in both situations: `github/main` does not resolve in the board's default checkout at all
  (`fatal: Not a valid object name`, exit 128), while the same command against a ref that exists
  but points elsewhere exits 1. One code for both has answered nothing, and "not an ancestor" must
  never be read off a ref that is simply absent.
- `git fetch` the remote you mean before believing a verdict: nothing fetches in the board's
  default checkout, so what you read there can be days old (the same trap in a different costume —
  #1559).

Ask the checkout itself, rather than reasoning about which one you are in:

```bash
make check-mainline-checkout          # or: bash scripts/check-mainline-checkout.sh
```

It judges the local `main` against the integration tip and keeps the failures apart:
`0` OK (an ancestor — behind, but not a different line — or no local `main` here at all),
`1` DIVERGED (a local line; the report prints how far, and says outright that it is not a
landed/not-landed verdict), `3` MISSING (no integration ref resolves: nothing was judged),
`4` SHADOWED (a local branch wears the integration name — refused, #1470), `2` usage error or not
a git repository. Name a ref as the second argument to judge something else:
`bash scripts/check-mainline-checkout.sh main refs/remotes/github/main`. `scripts/session-start.sh`
reports the same verdict as a warning at session start. That guard judges ONE branch; for the
whole fleet, `bash scripts/check-mainline-checkout.sh --worktrees` (or `make check-stale-worktrees`)
reports every linked worktree more than 100 commits behind the line, warning by default — see
`docs/project/WORKFLOWS.md` § *Sync and rebase expectations* (#2315).

## Never accumulate work on a detached HEAD (#19)

A detached HEAD names a commit, not a branch. On a branch, the branch is what holds
uncommitted work; on a detached HEAD nothing does, so `git checkout .` / `git restore .`
discards the edits and removing the worktree takes them with it — and no ref records where
they went. This is not hypothetical: four tickets each added working-tree edits to a
checkout sitting at detached `2486c34c`, and by the end six files existed nowhere but that
working tree. The recovery was a hand-built patch and a file-copy backup, which is the tell
that the environment, not the work, was the problem.

Detached HEAD is fine on its own — a golden-capture worktree sits detached at the tip and
is meant to — and a dirty tree is fine on its own, because on a branch the branch holds the
work. The two together are the state with no owner.

- **Before editing, be on a branch.** `git switch -c <type>/<short-name>` carries the
  uncommitted work onto the new branch; switching does not lose it.
- **Ask the checkout.** `make check-detached-head-work` (or
  `bash scripts/check-detached-head-work.sh`) reports a detached HEAD carrying uncommitted
  **tracked** changes. `1` is that state, `0` otherwise. Untracked files alone do not fire
  it, because `git checkout .` does not discard them.
- **It is read-only.** It reports; it never stashes, switches, restores or commits on the
  user's behalf. `scripts/session-start.sh` runs it at the start of work.

## Hook wiring: are the guards the ones git runs? (#2490)

A global `core.hooksPath = ~/.config/git/hooks` shadowed this repo's `.githooks/`, so
**every** pre-commit guard in the clone was inert — conflict markers, the CHG record
check, the doc index, the manifest check. Nothing said so, and six conflict markers
reached a pushed branch while the lane that exists to stop exactly that had not run.

- **Ask the clone.** `make check-hooks-path` (or `bash scripts/check-hooks-path.sh`)
  compares the effective `core.hooksPath` to this repo's `.githooks`. `1` means shadowed
  or unset, `0` means wired, `2` means it could not measure.
- **Unset is not fine.** Git falls back to its own built-in hooks directory, which does not carry this repo's
  guards — so an unset value is the same defect as a path pointing elsewhere.
- **The warning names both values and the fix**: the resolved path, the expected path, and
  `bash scripts/install-hooks.sh`.
- **Read-only.** It never runs `git config` and never installs; the installer is the one
  place that changes configuration.
- **In the gate it is findings, not could-not-audit**: the guards exist and are readable,
  they are simply not wired — a defect in the clone, not an unmeasurable state.

## Verified push: report the ref before and after (#2488)

`git push` printed success-shaped output while the remote ref never moved. A PR then
reported `CONFLICTING` against a branch that was clean locally, and the real cause only
surfaced after an explicit `HEAD:branch` push plus a read-back with `ls-remote`. The
command's own opinion of what it did is not the same thing as the ref having moved —
the same lesson as a test that asserts a field instead of the pixels.

- **Push through the helper.** `bash scripts/verify-push.sh <remote> <local-ref>
  <remote-branch>` (or `make verify-push REMOTE=github REF=HEAD BRANCH=<branch>`). It
  reads the remote ref, pushes an **explicit refspec**, reads the ref back, and prints
  `old -> new`.
- **Read the exit code as the verdict.** `0` means the remote now equals the local
  commit. `1` means it did not move — a refused push and an already-up-to-date push both
  land there, and **neither is a success**; the message reports the old ref either way.
  `2` means nothing could be read, so nothing is claimed.
- **It does not judge.** It reports what happened; whether a push *should* have been
  allowed is the caller's decision.
- `scripts/workflow/integrate.sh` uses it, and refuses to close the PR if the ref did not
  move.

## Free space: the run refuses before it cannot write (#2487)

The volume reached 100% mid-run — 492 MB free on 228 GB — and two agents died: one after
committing a `wip:` nobody wanted, one with uncommitted edits and no commit at all.
Nothing noticed, because no check asked whether the next write would land and a partial
write is not a failure any later step can see.

- **Ask the volume.** `make check-free-space` (or `bash scripts/check-free-space.sh`)
  measures the filesystem holding the worktree. `1` means below the threshold, `0` above,
  `2` means it could not measure.
- **The threshold is configuration.** `PSP_LATRO_MIN_FREE_MB`, default **2048** (2 GiB):
  a clean PSP build writes ~530 MB, a golden sweep adds frames on top, and git objects
  from a session of merges run to tens of MB. A genuinely smaller volume can lower it.
- **The session refuses.** `scripts/session-start.sh` exits `1` below the threshold and
  says why — the one check there that blocks, because a run that cannot write must not
  begin. Every other check in that script reports and exits `0`.
- **The gate does not call it a finding.** `pre-merge-check.sh` runs it as step 0a and
  reads `1` as **could not audit**, not as findings: below the threshold it is not the
  branch that is wrong, it is the run that cannot be trusted. That mapping lives in
  `scripts/lib/verdict.sh`.
- **It is read-only.** It measures; it never deletes, prunes or compacts anything.
  Reclaiming space is a decision, and a guard that "helpfully" removed something would be
  the same class of loss it exists to prevent.

## Shared facts the checks ask for (#2462)

The checks do not each decide these three things. One module owns each, so a rule
change is one edit:

| fact | owner | ask it with |
|---|---|---|
| the integration line | `scripts/lib/mainline.sh` | `mainline_integration_record` — one tab-separated record `state / name / full-ref / source / reason`, rc `0` OK, `3` SHADOWED, `1` MISSING. The candidate precedence lives in `mainline_candidates` and nowhere else. `mainline_refusal` is the one refusal sentence. |
| what a shadow means | the same record | A `SHADOWED` record is a refusal: a local branch wears the name, so a bare name answers about another commit (#1470). The record still carries the remote-tracking ref for a *report* to show; a *gate* must not judge through it. |
| is the tree clean | `scripts/lib/worktree.sh` | `worktree_tracked_dirty` (index + working tree — what `git checkout .` discards) and `worktree_dirty` (plus untracked). The tracked/untracked distinction is made there once. |

A check that produces a verdict writes it beside its prose with
`scripts/lib/verdict.sh`: `verdict_emit <check> <rc>` appends
`<check>\t<state>\t<key=value ...>` to `$PSP_VERDICT_FILE` when that is set (stdout is
unchanged), and `verdict_gate_outcome` keeps **ok**, **findings** and **could not
audit** three distinct outcomes. The merge gate reads the state, not the exit code:
a gate that could not audit is never reported as a pass.

## One issue = one worktree

The primary checkout is an integration point only: never edit, stage or commit in it.

```bash
# 0. Claim first — Git-ref lease prevents duplicate sessions
bash scripts/issue-lease.sh claim <issue> <session-id>
gh issue edit <issue> --add-assignee @me --add-label in-progress

# 1. Cut from mainline — ask the resolver, never a bare name
#    (scripts/lib/mainline.sh resolves github/main, then origin/main, then any other
#     canonical remote; a local branch of the same name is refused rather than silently
#     used — see CHG-1470 and the "Shared facts" section above)
git fetch github
git worktree add ../PSP-latro-1-<slug> -b issue/<issue>-<slug> github/main
cd ../PSP-latro-1-<slug>

# 2. Work, then record the change
#    docs/changes/CHG-NNN-<slug>.md (new file) + its index row
#    (docs/changes/rows/<record>.row above CHG-2479; see "Change records")
make verify-assets     # or whatever this change actually touches
make test              # host-side unit tests
git commit --no-verify -F <msg-file>    # --no-verify is fine when a hook needs absent local deps

# 3. Push and open the PR against main
git push github issue/<issue>-<slug>
gh pr create --repo scotthawes/PSP-latro --base main --head issue/<issue>-<slug> \
  --title "<type>: <summary> (GH #<issue>)" --body-file <body-file> < /dev/null
```

Merge with `--merge`. A GitHub call that reads a body from stdin must have stdin closed
(`< /dev/null`) or it hangs.

## The last local moment: the pre-push gate (#1639)

Every hygiene gate here runs at a **local** moment — the commit lane, and `make landing-gate`
before a push — and the agent that created a state is in a position to skip the one that would
catch it. CI cannot backstop them (every job is refused account-wide, #1532), so the seconds
before a ref leaves the machine are the last chance there is. `.githooks/pre-push` →
`scripts/pre-push-checks.sh` covers them, and refuses the push when either fails:

| check | what it refuses |
|---|---|
| `check-doc-index.py` | a record under `docs/changes/` that no index row names (the table or an `rows/*.row` fragment) — the #1615 state, where a branch-local merge resolution dropped the branch's own row and the merged PR's diff showed no `INDEX.md` change at all (the add and the removal cancelled out). The diagnostic names both counts (files the corpus holds vs files the index names). |
| `check-conflict-markers.sh --head` | committed `<<<<<<< ` / `>>>>>>> ` markers (`--head`, so a staged repair cannot hide them) |

- **Seconds-scale, measured.** No build, no suite, no `make`. The two checks are independent and
  read-only, so they run in **parallel** and the lane costs the slower one — ~0.5 s on this tree on
  a docs-only push. `tests/unit/check_pre_push_hook.sh` drives real pushes in a throwaway
  repository, refuses to let the hook exceed a second, and asserts the refusal itself.
- **A non-feature ref is not refused on a corpus row.** A push of `main` or of a tag skips the
  corpus check and says so: `main` carries merges `make release-gate` already gated, and a tag
  names a tree already reviewed. The marker check still runs — it is about content, not about a
  branch's own record.
- **`check-chg-record.sh` is deliberately not in the lane.** Measured, it was the most expensive of
  the three (0.5–1.0 s against 0.4 s and 0.3 s) and, advisory, could never refuse anything; the
  coverage half of its class is the corpus check's, and it is already a hard step 0 of
  `make release-gate` and a hard commit-lane check. CHG-1639 carries the numbers.
- **Install both hooks together:** `bash scripts/install-hooks.sh` sets `core.hooksPath=.githooks`
  and installs `pre-commit` and `pre-push`. A checkout carrying one moment of a two-moment lane is
  a checkout these docs misdescribe.
- **Escape:** `PSP_LATRO_SKIP_PRE_PUSH=1 git push …` skips the lane with a loud warning. The rule is
  the same one that keeps the commit lane honest (#1298): an escape that is documented and loud is
  what stops a hook from being `--no-verify`'d, which throws away the cheap signal with the
  expensive one.
- **The subject is the checkout.** The lane judges the working tree and `HEAD` of the checkout it
  runs in, exactly as the commit lane does — so a working tree that fails the corpus check refuses
  the push until it is committed or stashed.

## Done means reachable from github/main

A fix is only complete when its commit is an ancestor of `github/main`:

```bash
bash scripts/verify-fix-sha.sh --issue <n>
```

Closing an issue without a mainline commit is how #1252 was reported "fixed" while
`main` kept aborting. The gate checks the *claim in the issue*, not whether some
equivalent fix landed — a FAILED result means "look", not "reopen".

## Deleting a ref: ask the citation guard (#2452)

A branch's content can be on `main` and the branch can still be the only ref for a
commit somebody cited. `CHG-2441` cites `28878d2b` three times; the prune that deleted
its archive left the sha reachable from nothing, and no gate could see it, because the
citation was written on one ticket and the deletion decided on another.

Before deleting a branch — including a DROP branch from the reclamation audit — pass
the **whole delete set** to the guard:

```bash
make check-citation-guard CITATION_GUARD_ARGS='<branch> [<branch> ...]'
# or directly:
bash scripts/check-citation-guard.sh <branch> [<branch> ...]
```

It refuses (`1`) when a branch in the set is named on `github/main` (in `docs
scripts src tests`), or when deleting the set would leave a commit cited by sha in
`docs/` with no branch, remote-tracking ref or tag holding it. The set is the argument
because two branches holding one cited commit are each safe alone and unsafe together.
`2` is a usage error or an unresolvable branch, `3` and `4` mean the baseline could not
be resolved (missing or shadowed) and **nothing was judged**. It is read-only and has
no `--force`: amend the citation, or keep the ref. `scripts/verify-fix-sha.sh` answers
the adjacent question — whether a claimed fix is reachable from `main`.

### The delete, once the guard says safe

`scripts/prune-stale-refs.sh` is the mechanical half (#2433). It takes an audit set
of `<ref> <sha>` lines, reads the remote once, refuses any tip that moved, holds
`claims/` refs until their payload expired more than two TTLs ago, refreshes the
remote's branch tracking refs so the citation guard judges the remote rather than
the last fetch, runs the guard on the **whole** remaining set, and only then — with
`--apply` — deletes each ref by compare-and-swap:

```bash
bash scripts/prune-stale-refs.sh --audit-set ready.txt          # dry-run (default)
bash scripts/prune-stale-refs.sh --audit-set ready.txt --apply  # delete
```

Dry-run is the default and stdout carries only the `<ref> <sha>` set; verdicts and the
summary go to stderr. Exit `0` is clean, `1` refused (a moved tip or the guard), `2`
could not audit — and it fails closed on any `2`. A re-read that cannot answer after a
rejected delete is `UNKNOWN, not deleted` and exit 2, never `ABSENT`. There is no
plain-delete path: `--force-with-lease=<ref>:<sha>` is the only one. Pass `--base` at
the tree the audit was measured against, and remember the guard's rule-1 blindness for
remote-only names: its `OK` is necessary, not sufficient, for a branch cited only by
its unprefixed name.

## Sandbox fix (isolated work)

Worktrees are the sandbox; an agent never needs a shared checkout:

```bash
git worktree add -b agent/<task-id> <local>/tmp/<task-id> github/main
cd <local>/tmp/<task-id> && make release-gate
git push github agent/<task-id>
bash scripts/remove_worktree.sh <local>/tmp/<task-id>
```

`remove_worktree.sh` refuses to remove the directory the caller is standing in
(or a directory containing it), comparing real paths — so a session cannot
delete its own worktree and lose every subsequent shell call. `sandbox-run.sh`
uses the same guard before both of its cleanup removals.

Never clobber a branch another session may own. If a rebase really is needed, push with
`--force-with-lease=<ref>:<known-remote-head>` and explain the rebase on the PR.

## Hermes worktree mode (`hermes -w`)

Hermes cuts its own trees at the **primary checkout's** `.worktrees/` — a different location
from the sibling dirs above, and ignored from `.gitignore` (committed there so Hermes'
fail-soft auto-append is a no-op).

The rule that matters: the repo root is always resolved to the **primary checkout**, never to
whichever checkout the session happens to sit in. `git rev-parse --show-toplevel` answers with
the *linked worktree's* own path, so a session inside `<repo>/.worktrees/x` that used it created
`<repo>/.worktrees/x/.worktrees/y` — nested trees outside the shared `.worktrees/` sweep, easy to
miss at cleanup (#1392). The parent of the shared `--git-common-dir` is the primary root;
`tui_gateway/git_probe.py::common_repo_root` is the reference implementation.

`scripts/session-start.sh` warns when a doubly-nested tree exists, so a regression from any tool
surfaces at session start rather than at cleanup:

```bash
# expect no output
git worktree list --porcelain | awk '/^worktree /{print $2}' | grep '/\.worktrees/.*/\.worktrees/'
```

To repair one, move the inner tree out of its parent and re-add it (the branch is unaffected):
`git worktree move <inner> ../<name>`.

## Change records

Every branch carries one `docs/changes/CHG-<id>-<slug>.md` plus its index row. From
CHG-2479 the row is a **file of its own**, `docs/changes/rows/<record>.row`; rows up
to CHG-2479 are the historical table in `docs/changes/INDEX.md`, which is now closed to
new rows (#2479).

The id **is** the issue the branch serves — the one claimed in step 0 above:

```bash
bash scripts/workflow/chg-new.sh <issue> <kebab-name>   # scaffolds the record + its row
bash scripts/check-chg-record.sh                        # what pre-merge step 0 runs
```

The scaffold writes the row in the right place for the id, so a lane does not have to
remember the cutover. Both locations are one logical index: `check-doc-index.py` reads
the table and the fragments together, `check-chg-record.sh` accepts a row from either,
and the duplicate-row rule spans both — a record named twice by the union is the same
finding it always was.

### Why the row is not appended any more (#2479)

`docs/changes/INDEX.md` was one table, and every lane appended one row to its tail. Two
lanes in flight therefore conflicted **deterministically**, even when their work was
unrelated. `.gitattributes` gives it `merge=union`, which makes a *local* merge or
rebase keep both rows — verified, and still in place for the historical table — but
GitHub's merge commit does not run repository merge drivers. A branch that was green
against its base went "conflicting" the moment a sibling landed, and the resolution
happened by hand: a hand-resolved index is content no gate has seen. That is how
CHG-1615's row was dropped and, a little later, how a closing brace went missing from
`src/ui/sidebar.c` while the same conflict was being cleared.

A per-change row file has no shared region to conflict on: two lanes add two different
files, which git merges without asking a human. Generating the single table instead was
rejected on evidence — the rows carry curated descriptions that exist nowhere else, and
CHG-1657 already measured that removing the table means migrating the whole corpus, not
one ticket (see that record's *Why the table is not removed*).

The same shape is used for `tests/unit/Makefile`'s `.PHONY` and `CHECK_TARGETS`: they
are derived from the `check-*` rules by `tests/unit/gen_check_targets.sh`, so adding a
check edits no shared list. A check added from now on is a file of its own,
`tests/unit/checks/<name>.mk` (the target `check-<name>` plus its recipe), which the
Makefile includes — so the *definition* has no shared insertion point either. Two lanes
each adding a check add two files. `CHECK_TARGETS` is fixed at parse time and
`check-phase` fails closed on an empty list, because an empty list would run no checks
and pass.


Never derive the id from a local `max(INDEX)+1`. That table cannot see another session's
in-flight branch, so two lanes compute the same number: in the counter-numbered series six ids
appear twice on main, four of them genuine collisions — two different records sharing one id
(`CHG-005-run-setup-layout.md` next to `CHG-005-sprite-poc.md`,
`CHG-006-asset-pipeline-standardisation.md` next to `CHG-006-shop-item-disappear.md`,
`CHG-007-joker-blank-squares.md` next to `CHG-007-sprite-loop.md`, `CHG-008-asset-storage-org.md`
next to `CHG-008-pause-overlay.md`) — while 001 and 003 appear twice for a different reason: one
record each, present in both `docs/changes/` and `docs/changes/archived/`, which is an archive copy
rather than a collision. The issue-numbered series running alongside it has none across its 20
records.

**One id, two landings (#1551).** An issue whose work lands in two changes — a docs correction and
then the feature it describes, or an audit and then the fix that audit found — has one id, so it
cannot record the second landing: the check reports `CHG id <n> already exists on main as
<file>`. The id *is* the issue number, and that collision is indistinguishable from the double
claim this rule exists to catch, so the answer is **a derived issue**: file one for the second
landing, then key the record to that one. Two tempting workarounds do not hold:

- **accepting a same-id record under a different slug** is the signature of the retired
  counter-numbered collisions (`CHG-005-run-setup-layout.md` beside `CHG-005-sprite-poc.md`), and
  `tests/unit/check_chg_record_merge.sh` case 6 asserts the collision must still bite through a
  merge. Loosening 2a to accept it drops exactly the protection the rule was written for;
- **`PSP_LATRO_SKIP_FAST=1`** commits the branch but does not land it: the pre-merge gate runs the
  same check and has no skip for it, so the refusal simply arrives at the gate instead.

The failure message now carries the resolution at the point of failure, which is the whole of this
change: the guard's logic is untouched.



The gate checks only the ids *your branch adds*, so those historical duplicates stay as
record rather than making main red. It fails a record whose id disagrees between the filename,
the H1 and the INDEX row, and a branch that adds a record without its row.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
