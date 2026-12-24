---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2433-prune-stale-refs

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

[#2433](https://github.com/scotthawes/PSP-Latro/issues/2433) surveyed the 118
unlanded branches against `af75396d` and left **61 prune candidates**: 57 proved
safe to drop (patch-identical or stale-tip) and 4 held for one human look. The 46
refs the citation rule protects were removed before that count. That survey stops
at the decision; it deletes nothing, and doing the deletion by hand is exactly the
shape of the three ref losses #2452 was written for.

The [#2622 rehearsal](https://github.com/scotthawes/PSP-Latro/issues/2622) executed
the delete path on a throwaway bare clone and found four things a naive batch gets
wrong:

1. a plain `update-ref -d` destroyed a claim commit that landed in the window —
   only a compare-and-swap on the audited tip refuses it;
2. a lease rejection prints `stale info` and nothing else, so "absent" and "moved"
   are indistinguishable to the operator;
3. `git push --dry-run` of a plain delete reports `- [deleted]` and exits 0 for a
   ref that never existed — the dry-run reviews the set, it is not a preflight;
4. a batch can be unsafe as a set while each ref is safe alone (#2452), so the
   guard must judge the whole delete set.

`research/prune-claim-refs.sh` on `research/claims-prune-rehearsal` proved the rule
for `claims/issue-*` with an embedded union guard. It is a research artefact: it
assumes a claims payload, does not know about refs outside `refs/heads/claims/`, and
was never wired to the citation guard. This change is the production form: one tool,
any ref, with the guard in front of the delete instead of beside it.

## Approach

`scripts/prune-stale-refs.sh` — bash and git plumbing, no `gh`, no network writes
outside the one push per ref.

- **The audit set is the input.** `--audit-set FILE` reads `<ref> <sha>` lines;
  `refs/heads/x`, `origin/x` and bare `x` name a branch, other namespaces must be
  full refnames. An 8-character sha (what the survey tables print) is expanded only
  when it prefixes the live tip, so a stale table row is refused rather than
  silently matched to a moved ref.
- **Dry-run is the default.** It prints exactly `<ref> <sha>` on stdout and deletes
  nothing; `--apply` is the only way to mutate. (It does fetch to read audited
  payloads, so local `refs/remotes/<remote>/*` move to the audited tips; no remote
  ref is touched.) stdout is still only the lines that were deleted, so the set can
  be piped and every verdict stays on stderr.
- **CAS only.** The shipped backend runs
  `git push --force-with-lease=<ref>:<sha> <remote> :<ref>`. There is no plain-delete
  path and no `--force` that could become one. A rejection is not retried: the tool
  re-reads the ref, prints `ABSENT` if another pruner got there, and otherwise
  re-fetches the new tip and prints its `issue-lease` payload, because the wire
  message cannot say why. A re-read that cannot answer is **not** `ABSENT`: it is
  `COULD NOT AUDIT`, names the ref and exits 2 with the state `UNKNOWN, not deleted`.
- **One `ls-remote`, then a re-fetch.** The batch reads remote state once, fetches
  every live ref to the audited tip, and compares the fetched object id to the
  audit. A tip that moved is named with its new payload and the run stops before
  any mutation. Comparing the ref's own object id (not its peeled commit) keeps
  annotated tags correct.
- **The citation guard judges the whole remaining set.** The script invokes
  `scripts/check-citation-guard.sh` with every ref it is about to delete, after the
  moved/held/absent classification, and stops on any non-zero verdict. The set is
  the argument because two branches can each be safe alone and unsafe together
  (#2452). The guard's survivor set comes from the local clone, so before asking it
  the script runs `git fetch --prune --no-tags <remote>
  '+refs/heads/*:refs/remotes/<remote>/*'`: the guard's view of *branches* is then
  the remote's, not the last fetch's. Tags, local branches and other remotes'
  refs are still as this clone holds them, and the run prints that freshness line
  every time.

- **Claims grace is separate from the CAS.** A `refs/heads/claims/*` ref is eligible
  only when its own payload says `expires_at + 2 x TTL` (2 x 6 h) is in the past;
  anything younger, or a claims ref with no readable payload, is held/refused. The
  CAS protects the window, the grace protects a session that may still be finishing.
  Both are needed: the CAS alone would have deleted `issue-2611`.
- **Exit codes fail closed.** `0` clean (a dry-run with pending work is still clean;
  absent and held are normal), `1` refused (moved tip, or the guard objects; the ref
  and reason are named), `2` could not audit (bad input, `ls-remote`/fetch failure,
  unreadable lease payload, guard infrastructure failure, a delete whose outcome
  cannot be re-read). Before the apply loop an un-auditable ref stops the run with
  nothing deleted; after a rejection the ref is named `UNKNOWN, not deleted`, the
  remaining refs are still attempted (each is its own CAS), and the run still exits
  2.
- **`--backend update-ref` is rehearsal-only.** It applies the same old-value
  transaction directly on `--delete-repo`, for a throwaway clone in a shell where
  `git push --force*` is denied (this one). It requires `--delete-repo`
  explicitly so it cannot be pointed at a checkout by accident.
- **Known caveat, inherited deliberately.** The guard's rule 1 under-reports for a
  ref passed as `origin/<branch>` (the documented blindness in the #2433 survey):
  it cannot reduce `archive/`/`rescue/` prefixes from that form. The tool therefore
  passes the refs the guard can resolve and treats its `OK` as necessary, not
  sufficient, for a branch cited only by its unprefixed name. The *other* direction
  — a stale local tracking ref making the guard print a false `OK` — is closed by
  the pruning fetch above. A local branch, a tag, or another remote's tracking ref
  is still a survivor this clone reports, so `OK` remains a statement about this
  clone's refs plus this remote's branches. Fixing the guard's name normalisation
  is the survey's follow-up ticket, not this change.

## Tasks

- [x] `scripts/prune-stale-refs.sh` — audit set, dry-run default, CAS apply, re-audit, guard, claims grace, exit codes
- [x] Keep stdout to `<ref> <sha>`; send every verdict and the summary to stderr
- [x] `--backend update-ref --delete-repo` for the throwaway rehearsal; `--apply` required
- [x] Rehearse the four outcomes on a bare clone in `$TMPDIR` (never `origin`)
- [x] Re-read failure after a rejected delete exits 2 as `UNKNOWN`, not absent
- [x] Prune-refresh the guard's branch view before it judges the set
- [x] Run the citation guard on the 61-ref candidate set (read-only)
- [x] Document the operator command in `docs/project/GIT_WORKFLOW.md`

## Verification

Rehearsed 2026-12-02 against `$TMPDIR/prune-stale-refs-rehearsal/` — a bare clone of
`origin` plus a client bare repo, with `upstream-readonly`'s push URL set to a
nonexistent path. No ref on `origin` was touched; no repository was created.

| Outcome | Command | Result |
|---|---|---|
| clean dry-run | 3 clean refs, no `--apply` | 3 `<ref> <sha>` lines, rc **0**, remote ref list byte-identical |
| moved tip | audit sha of the archived fixture branch (patch-identical to landed `acfdc1fb`), remote tip moved to a lease commit | `REFUSED` with new tip + `issue-lease` payload, rc **1**, ref kept |
| missing ref | ref deleted from the remote before the run | `ABSENT … not attempted`, rc **0** |
| guard refusal | clean `archive/p2132` + protected `archive/fix/2157-…` (`fac57fd5`) | guard `REFUSE`, rc **1**, neither ref deleted |
| clean apply | 2 clean refs, `--backend update-ref` | 2 lines, rc **0**, both refs gone; re-run rc 0 / absent |
| claims grace | `claims/issue-2611` at `--as-of 2026-11-29T16:42:26Z` | `HELD` (eligible 20:12:43Z), rc **0** |

Fail-closed arms measured in the same throwaway: a non-hex sha, an unresolvable
guard baseline, and a claims ref whose tip carries no `expires_at` each exit **2**
with nothing deleted.

### The PR review's two findings

Rehearsed on a second, smaller fixture (`$TMPDIR/prune-fix-rehearsal/`) so the
failure could be induced rather than waited for.

| Finding | Before the fix | After |
|---|---|---|
| rejected delete, then the re-read cannot answer | `ABSENT … another pruner?`, `late_absent=1`, rc **0**, ref still on the remote | `COULD NOT AUDIT … re-read … failed, exit 128; state UNKNOWN, not deleted`, `unknown=1`, rc **2**, ref kept |
| a stale `origin/ghost` tracking ref is the last holder of a cited sha | guard `OK`, `would_delete=1`, rc **0** — a false OK | the pruning fetch removes `origin/ghost`; guard `REFUSE … last ref for <sha>`, rc **1**, nothing deleted |

The re-read failure was induced with a `PATH` `git` wrapper: the first
`update-ref -d` moves the target so the delete is rejected, then every later read of
that repository exits 128 ("Could not resolve host"). The old script folded the
empty read into `ABSENT` and exited 0; the new one names the ref, prints `UNKNOWN,
not deleted` and exits 2. All four main outcomes were re-run on this fixture with the
new script: clean dry-run rc 0, moved tip rc 1 (payload printed), missing ref rc 0,
guard refusal rc 1, clean apply rc 0 (re-run rc 0 / absent), claims grace held rc 0.

The CAS was exercised as two halves because this shell denies `git push --force*`:
`git push --dry-run --force-with-lease=refs/heads/…:<sha> origin :refs/heads/…`
printed `- [deleted]` / rc 0 for the clean ref and `stale info` / rc 1 for the moved
one, with the remote ref list unchanged; `git update-ref -d <ref> <expected>` (the
server-side old-value transaction) did the delete in the apply run. One real
`git push --force-with-lease` over a wire remains a human step, as #2622 recorded.

The citation guard's answer on the 61-ref set (57 ready + 4 held, `--base
af75396d`): **`OK — safe to delete all 61 branch(es)`**, exit 0. That is the same
57-ref verdict the survey measured, now with the four held rows included; the guard
does not see the 46 name-protected refs because they are not in the set (and because
of the rule-1 caveat above).

Gates: `bash -n scripts/prune-stale-refs.sh` clean. There is no CI (#2577); the
local evidence is this rehearsal, not a red/green check.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The 61-ref set is the human's to run. This branch ships the tool and the evidence;
  it deletes nothing on `origin` and creates no repository.
- `--base` should be pinned to the tree the audit was measured against
  (`af75396d` for the #2433 survey). The guard reads citations from that tree; a
  moving `origin/main` would let a newly added citation slip past.
- The guard's remote-ref name blindness is real and is not fixed here. Until it is,
  a branch whose only citation is its unprefixed name can pass this tool; the #2433
  survey protected 36 such refs by hand. Treat this tool's `OK` as the mechanical
  half of the decision, not the whole of it.
- `archive/` is a class of deliberate records, not a queue (#2433). The tool does
  what it is told; it does not know a ref is an archive.


## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
