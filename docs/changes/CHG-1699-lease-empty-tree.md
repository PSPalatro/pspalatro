# CHG-1699-lease-empty-tree

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |
| Issue | #1699 — follow-up landing for #1624 |

## Context

Claiming an issue is a Git-ref lease: `scripts/issue-lease.sh claim` builds a commit and pushes
it to `refs/heads/claims/issue-N`, where Git's fast-forward-only push is the compare-and-swap. The
commit is a container for the payload — the lease JSON lives in the *message*, and
`_parse_payload` is its only reader — but it was built on the checkout's **HEAD tree**
(`_tree_from_head`). Because the commit is parentless, the client has no commit boundary against
which that tree is provably common, so the push wrote the whole tree instead of a delta.

Measured from the board's checkout (`http.postBuffer` unset, same minute, three attempts each, the
claim ref read back after every attempt):

| shape | objects the push wrote | payload | result |
|-------|------------------------|---------|--------|
| parentless commit on HEAD's tree | 1056 | 13.6 MiB | **3/3** `error: RPC failed; HTTP 400 curl 22 The requested URL returned error: 400` / `send-pack: unexpected disconnect`, ref **absent** every time |
| parentless commit on the empty tree | 2 | 167 B | **3/3** `rc=0`, ref landed at our commit |

13.6 MiB is far past Git's default 1 MiB `http.postBuffer` — the arm #1615 characterised, where
`-c http.postBuffer=524288000` was the only thing that made the old shape push. That is a property
of *whichever checkout happens to claim*, which a claim protocol cannot assume. #1615 and
CHG-1624-lease-push-retry / PR #1688 bounded the loss by retrying a push that left the ref unset;
this change removes the shape that triggers it, so the retry stays as a backstop rather than the
mechanism.

This is a **second landing for #1624**: its id is already on `main` as
`CHG-1624-lease-push-retry.md`, and the repo's rule for that (#1551, `docs/project/GIT_WORKFLOW.md`
"one id, two landings") is a derived issue — #1699 — keyed by the record.

## Approach

- `_tree(repo)` — the helper `issue_lease.py` already carried but never called — now returns the
  empty tree (`4b825dc…`, measured) and feeds `git hash-object -t tree --stdin` an **empty input**.
  `_tree_from_head()` is deleted.
- `cmd_claim` and `cmd_renew` both build on it, so a lease commit is a container for its message and
  nothing else: every claim push is a few hundred bytes, smaller than any post-buffer setting could
  turn into a rejected POST. The dependence on `http.postBuffer` is removed rather than configured
  around.
- The unused `_tree()` as written would have **hung** a claim: without an explicit input,
  `hash-object --stdin` inherits the caller's stdin and blocks until EOF (measured: still blocked at
  a 20 s timeout while a writer held the pipe open on a terminal).

Alternatives considered and not taken:

- Set `http.postBuffer` in the board's checkout — the working clone's workaround, and an
  improvement only for checkouts that happen to carry it. The lease path cannot assume it.
- Pass `-c http.postBuffer=524288000` (or pin HTTP/1.1) on the claim push itself — the same
  objection, and the empty tree makes both moot.

## Tasks

- [x] Build lease commits on the empty tree in `claim` and `renew`
- [x] Delete the now-unused `_tree_from_head()`
- [x] Test arms for the commit's tree, for the payload the push ships, and for stdin inheritance
- [x] Teeth measured against both the pre-fix implementation and an `input=""` mutant
- [ ] Root-cause the fault outside the lease path — deliberately not attempted here; #1624 holds the
      arm table

## Verification

- `bash tests/unit/test_issue_lease.sh` → **42 passed, 0 failed** (36 before this change). New arms:
  - `shape: the lease commit is built on the empty tree` — the ref's commit must name `4b825dc…`.
  - `shape: the claim ships the commit and the empty tree, not the checkout's tree` — `git rev-list
    --objects <tip> --not HEAD` must be ≤ 2 objects (18 with the old shape in the harness repo; 1056
    measured in this checkout).
  - `stdin: the claim does not wait on stdin` — a claim whose stdin is held open by a live writer
    must still finish inside 20 s.
- Before/after on the **real remote**, same minute, from this checkout: the table in Context (3/3
  HTTP 400 with the old shape, 3/3 clean with the empty tree). The probe refs were deleted
  afterwards; `claims/issue-1624` was left alone.
- Teeth, not assumed:
  - pre-fix implementation restored → **40/42**, exactly the tree arm and the payload arm fail
    (`lease commit tree is '4ed02772…'`, `introduces 18 objects beyond HEAD`), every other arm green.
  - `input=""` dropped from `_tree()` → **41/42**, exactly the stdin arm fails. Restoring the line
    returns 42/42.
- `make test` — see the PR body for the recorded run.

What could **not** be verified: golden frames and emulator boots need a runtime carrying the licensed
archive (a fresh worktree fails closed, exit 2), and no part of this change draws anything — the
claim's commit shape is proven from the ref itself, which is the artifact the change is about.

## Context sync

- [x] No `docs/project/*` or `AGENTS.md` change: the claim protocol those documents describe
      (claim / release / status / renew, 6 h TTL) is unchanged. Only the lease commit's tree differs,
      and nothing reads it.
- [x] `docs/changes/INDEX.md` row added by this branch.

## Notes

- The tree is not merely large, it is *unread*: the payload is the message, so the empty tree loses
  nothing. The ref still reads back through `git ls-remote`, `git log -1 --format=%s` and
  `status`, which the new arms exercise.
- A lease commit now names the empty tree for every issue, so two leases' commits differ only by
  their message and parent — the CAS still keys on the ref, as before.
- The retry added by #1688 remains correct and now fires only for faults originating outside the
  lease path.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
