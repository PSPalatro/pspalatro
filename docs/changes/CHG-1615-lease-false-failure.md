---
type: change
status: archived
area: project
tags: [chg, lease,false,failure]
created: |
---

# CHG-1615-lease-false-failure

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`bash scripts/issue-lease.sh claim <issue> <session>` reported

    FAIL: could not push claim ref for issue #N

while the push it made had in fact succeeded, and printed the *same* line when the
push had genuinely failed. The verdict was git's exit code, and on this remote that
code does not describe the ref:

- **Shape A** — the push exits non-zero and the ref lands anyway. On #1614 the worker
  was told it had lost a lease it held; the natural recovery (release it) hands the
  issue to the next worker mid-flight, and the guard stops being a guard.
- **Shape B** — the push exits non-zero and the ref really is absent. `FAIL` is the
  right verdict here, but the line it printed hid the one line that names the
  condition (`RPC failed; HTTP 400 …`), which is what cost a session its diagnosis.

`claim` is mandatory (`AGENTS.md`), so a report that cannot be trusted is worse than
no report.

## Approach

**The ref's state is the verdict.** `_push_claim()` now reads the claim ref back after
*every* push attempt (`ls-remote`, compare against the commit it built) and only then
decides:

- our commit is the remote tip → `won`, even when git exited non-zero mid-protocol;
- the tip is someone else's commit → `FAIL`, naming the session that actually holds the
  ref (`remote_owner`, read *after* the attempt — not the before-snapshot, which is not
  necessarily who holds it when the push lost);
- the ref is absent → `FAIL: could not push claim ref`, with git's own stderr echoed
  underneath by `_report_push_error()`.

`_push_claim()` returns a `PushResult` (won / previous_owner / remote_owner / remote_sha /
push_rc / push_error) rather than the old `(won, previous_owner)` tuple, so the caller can
tell those three apart. A non-zero push that still landed is not silent: `claim` and
`renew` print a `WARN` plus git's words, then the `OK`. One `_remote_lease()` helper backs
both the sha and the payload read, so the two always describe the same state of the ref.

`previous_owner` still drives the pre-existing "lease was active when we started →
overwritten (lease conflict)" check, unchanged.

## Tasks

- [x] `scripts/lib/issue_lease.py`: `PushResult`, `_remote_lease()`, ref-readback verdict,
      `_report_push_error()`; `cmd_claim`/`cmd_renew` updated
- [x] `tests/unit/test_issue_lease.sh`: a `git` shim on `PATH` that performs the real push
      and then exits non-zero, pinning shape A, shape B, and the rival-tip control
- [x] Teeth: reverted `issue_lease.py` → the new cases fail; restored → green
- [x] Change record, `check-chg-record.sh`, `pre-commit-checks.sh`
- [x] File the transport fault (#1624), `http.postBuffer` discriminator included

## Verification

- [x] `bash tests/unit/test_issue_lease.sh` — **27/27 pass** (was 14/14; +13 new)
- [x] Teeth, with the real output in the record: with `scripts/lib/issue_lease.py`
      reverted to `HEAD` and the new cases in place, the suite is **21 passed, 6 failed**,
      and all six failures are the new ones — shape A reports
      `FAIL: could not push claim ref for issue #400` for a push that landed the ref.
      Restored: 27/27.
- [x] Real transport, from the board's default checkout (`<local>/projects/psp-latro`),
      running the fixed tool: shape B now prints git's own words —
      `git push exited 1: error: RPC failed; HTTP 400 curl 22 …`, `send-pack: unexpected
      disconnect while reading sideband packet`, `fatal: the remote end hung up`. The ref
      was absent, so `FAIL` is the correct verdict there.
- [x] `make test` — see Run log below
- [x] `bash scripts/check-chg-record.sh`, `bash scripts/pre-commit-checks.sh`

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The transport fault is left alone, deliberately.** It is not the guard's verdict and
`#1615` asks for it as its own thing; filed as **#1624**. What was measured here, so the
next reader does not have to rediscover it:

- Fails and succeeds **intermittently** from this checkout: four consecutive probes at
  14:29:44–14:29:57 BST failed with `HTTP 400` and the ref **absent** (shape B); the same
  push at 12:42 on #1614 failed with the ref **present** (shape A).
- **Control, same machine, same minute**: the identical parentless push from
  `<local>/.herdr/worktrees/PSP-latro-1/<session>` exits 0 and lands
  — so it is not GitHub-wide.
- **Discriminator**: the control clone has `http.postbuffer=524288000`; this one does not.
  From this checkout, `git push github <sha>:refs/heads/claims/issue-9998-h1` fails with
  `HTTP 400`, while `git -c http.postBuffer=524288000 push github <same-refspec>` succeeds
  and lands. Explicitly setting the default (`1048576`) still fails.
- **Why the pack is big**: the lease commit is *parentless*, so the client has no commit
  boundary to prove the tree is common and sends the whole tree — 917 objects, 13.8 MB
  measured with `git pack-objects --stdout --revs`, far past the 1 MiB post buffer.
  A commit *parented* on a known commit pushes fine, and so does a parentless commit on the
  *empty* tree (~bytes). `_tree()` — the empty-tree helper, currently unused — is the
  obvious candidate for a fix, but that changes what a lease ref contains, so it is the
  follow-up's call, not this record's.

**Not verified / not changed.** `release` still decides by exit code. It was not observed
to misreport (a delete push is a different shape, and a false `FAIL` there is only
confusing, not wrong-recovery-inducing), so it keeps its behaviour rather than gaining
untested symmetric logic. `_read_head()` still reads the hardcoded `github` remote rather
than the resolved one — pre-existing, untouched.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
