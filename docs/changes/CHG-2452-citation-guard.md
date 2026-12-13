---
type: doc
status: done
area: project
tags: [change, tooling, branch-reclamation, 2452, 2449]
---

# CHG-2452-citation-guard

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

The branch-reclamation effort lost a git ref three times, each time because the
decision to delete it was recorded on one ticket and relied on a fact that a later
ticket was free to invalidate:

1. a prune loop whose keep-guard silently did not fire, deleting four branches it
   was meant to keep;
2. archive-then-delete, where the archive push failed while the delete succeeded;
3. a prune that deleted `archive/stale-backup-references` — an archive an earlier
   ticket's decision explicitly relied on — leaving `28878d2b`, which
   `CHG-2441` cites three times, reachable from nothing.

The audit that feeds the prune (#2449) answers "is this branch's *content* on main?".
That question is necessary and not sufficient. A sha written into a change record is
evidence a reader follows: `28878d2b` had landed in content, and the record still
pointed at it. When its last ref went, the citation became a dead end that no gate
in the repository could see. The assumption — "some other ref keeps this alive" —
was never checked by either ticket, because neither ticket knew what the other had
written down.

## Approach

A read-only guard, `scripts/check-citation-guard.sh`, that answers one question
before a deletion happens: **is it safe to delete this ref?**

It refuses (exit 1) when either rule holds:

- **Named.** The branch is named anywhere on the baseline in `docs scripts src
  tests` (`git grep -F`). The full name and its `refs/heads/` form are matched as
  plain substrings; the name with an `archive/` or `rescue/` prefix removed and the
  bare tail are matched only as boundary-delimited tokens. Citations are often
  written without the prefix the branch was filed under, but a fragment of a longer
  token is not a citation: on `github/main`, a DROP branch is not named anywhere
  while its bare tail is a substring of its own `CHG-<id>-<slug>.md` record
  filename. A reduced variant shorter than four characters is not tried at all — it
  would match prose everywhere and turn the guard into a refusal machine.
- **Last ref.** For a commit in `git log <baseline>..<branch>`, its full sha or a
  7–12 character short form is cited in `docs/`, and removing every branch in the
  proposed delete set leaves the commit held by no branch, remote-tracking ref or
  tag. `scripts/verify-fix-sha.sh` answers the adjacent question about a claimed
  fix; this one answers what *disappears*.

**The argument is the whole delete set, not one branch.** Two branches holding the
same cited commit are each safe to judge alone and unsafe to delete together; the
guard removes the whole set from the surviving refs before asking what still holds
the commit, so the set cannot be safer than its parts. The baseline is resolved
through `scripts/lib/mainline.sh` to a full refname, so a same-named local branch
cannot supply the citations (#1470), and a missing or shadowed baseline exits 3 or 4
instead of reading as "nothing is cited". It writes nothing to the repository and has
no `--force`: a refusal is a fact to act on (amend the citation, or keep the ref).

## Measurement

- Both arms are proven in a throwaway repository by
  `tests/unit/check_citation_guard.sh` — 17 assertions, including a branch cited
  only by its bare tail, a branch that is the last ref for a cited short sha, the
  two-branch set that is safe one at a time and refused together, and a
  `CHG-<id>-<slug>.md` lookalike that must not read as a branch citation.
- On `github/main` at `1d196a8f`, run against the real RECORD pair: judging
  `fix/stale-backup-references` alone is allowed by the last-ref rule because
  `github/archive/stale-backup-references` still holds `28878d2b`; judging the two
  refs together refuses and names `28878d2b` as the commit that would be stranded.
  That is the incident pattern reproduced as a verdict rather than a memory.
- On the same tree, the first cut of the bare-tail match refused a DROP branch
  because its tail is a substring of that branch's own `CHG-<id>-<slug>.md` record
  filename. That is the false positive the boundary rule above removes: the record
  is named, the branch is not. Re-run on the eight DROP branches from #2449, two are
  refused — both genuine name citations, one in a change record and one in a
  captured worktree report.

## Tasks

- [x] `scripts/check-citation-guard.sh`: the two rules, set semantics, read-only
- [x] `tests/unit/check_citation_guard.sh`: both arms, the set case, and the
      missing-unresolvable controls
- [x] Root `Makefile`: `check-citation-guard` target with `CITATION_GUARD_ARGS`
- [x] `tests/unit/Makefile`: rule in `.PHONY` and `CHECK_TARGETS` (the #2418 pool)
- [x] This record and its `docs/changes/INDEX.md` row
- [x] `docs/project/GIT_WORKFLOW.md`: the rule a session is expected to read

## Verification

- [x] `make -C tests/unit check-citation-guard` — 15/15 cases, exit 0
- [x] `make -C tests/unit check-gate-wiring` — the target runs the script it names
- [x] `make -C tests/unit run` — exit 0
- [x] `make pre-merge-check` — exit 0
- [x] Arm (a): a branch named in `docs/` is refused, exit 1, with the citing line
- [x] Arm (b): a branch neither named nor the last ref for a cited sha is allowed,
      exit 0, with an explicit OK verdict
- [x] Set case: `shared-a` alone allowed; `shared-a` + `shared-b` refused

## What I did not establish

- Whether any citation found by rule 1 is *stale* (the record has been superseded and
  no longer needs the ref). The guard cannot tell, and deliberately refuses on any
  occurrence rather than guessing. The remedy is an edit to the record or keeping the
  ref, decided by a human.
- The GitHub-issue side. A branch named only in an issue or PR body is not protected;
  the specified search surface is `docs scripts src tests`, and issue bodies are not
  in this clone. A remote-side prune (#2451) has the same gap unless it reads them
  too.
- Refs that exist only on the server. The guard counts refs in the clone it runs in;
  a remote branch that was never fetched is invisible to it. Computing the same set
  from `git ls-remote` for the remote deletion is #2451's side of this guard.
- Which of the two already-cited DROP branches the integrator should amend or keep.
  That is a decision about those records, not about this check.

## Context sync

- [x] `docs/project/GIT_WORKFLOW.md` gains the rule and the command under *Deleting a
      ref*. `AGENTS.md` is unchanged: this is a tool a prune must run, not a rule an
      agent has to know before any edit, and the guard is named where the deleting
      happens.
- [x] `docs/changes/INDEX.md` row added in the same commit.
- [x] No architecture, key-path or state-machine document changes.

## Notes

- `git grep` reads the baseline tree, not the working tree: an uncommitted edit is not
  a citation a reader of `main` can follow.
- Short-sha matching is exact-token: `docs/` hex tokens of 7–40 characters are read
  once, then a commit matches when its own 7..12-character prefix (or full sha) is one
  of them. A 40-character citation therefore is not found as a 7-character prefix of
  something else.
- Local branches win over remote-tracking refs of the same short name; name
  `<remote>/<branch>` explicitly to judge the remote-tracking ref.
- The guard is O(delete-set commits) in `git log`, and only cited commits pay for the
  `git for-each-ref --contains` lookup.

## See Also

- [[docs/changes/CHG-2441-detached-head-guard|CHG-2441]] — the record whose
  `28878d2b` citations the third incident stranded
- [[docs/changes/CHG-2450-rescue-provenance|CHG-2450]] — the provenance record that
  made a different set of resume commits safe to prune
- [[docs/project/GIT_WORKFLOW|Git Workflow]] — where the rule is stated for a session
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
