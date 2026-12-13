---
type: change
status: done
area: project
tags: [chg, lease, remote, fail-closed]
created: |
---

# CHG-2119-lease-remote-fail-closed

| Field | Value |
|-------|-------|
| Created | 2026-10-06 |
| Last updated | 2026-10-07 |
| Owner | build agent |
| Issue | #2119 |

## Context

Two independent fail-open holes in `scripts/lib/issue_lease.py`, in the one mechanism
AGENTS.md calls **mandatory** ("Two concurrent pushes to the same ref: only one wins (Git
fast-forward-only push is the CAS primitive)"). A lease that cannot be *read* was reported as
a lease that does not *exist*.

1. **`_read_head` hardcoded the remote.** It took no `remote` parameter and called
   `_remote_lease(repo, issue, "github")`. It backs all five commands (`claim` ×2,
   `renew`, `release`, `status`), each of which resolved `remote` from `--remote` and then
   used it for the *push* while ignoring it for the *read*. So `--remote origin` arbitrated
   against `github`: it would refuse a free issue because of a lease on a remote it was not
   pushing to, and — worse — could win a ref on `origin` without ever seeing the competing
   claim that existed there.

2. **A read failure collapsed into "no lease".** `_remote_lease` swallowed
   `CalledProcessError` and returned `(None, None)`, so "the remote was unreachable", "the
   remote name does not exist" and "no lease exists" were one value. `status` then printed
   `unclaimed` and exited **0**.

Measured pre-fix (`tests/unit/test_issue_lease.sh`, the `#2119` sections, against the
unmodified lib):

```
FAIL: remote: expected 'unclaimed' from side, got: issue #600: claimed by session-on-github
FAIL: remote: a github lease blocked a side claim (read/push mismatch)
FAIL: remote: side did not report its holder: issue #601: unclaimed
FAIL: status: expected a non-zero exit, got 0: issue #700: unclaimed
FAIL: unknown remote: expected a non-zero exit, got 0: issue #701: unclaimed
17 failed
```

## Approach

**Read and push are arbitrated against the same remote.** `_read_head` now takes `remote`
and passes it to `_remote_lease`. `cmd_status` was the one caller the first pass missed;
all five commands now resolve `remote_name` once and use it for every read, push and parent
lookup.

**A read failure is its own outcome.** `_remote_lease` raises `LeaseReadError` instead of
returning `(None, None)`, and each command catches it, prints
`ERROR: cannot read lease for issue #N from remote '<name>': <git's words>` plus a
`fail-closed:` line, and returns `EXIT_ERROR` (2). The word "unclaimed" is deliberately
absent from that output so the two cases cannot be confused by eye or by grep.

**The push verdict degrades honestly, not into a false loss.** `_push_claim` already
decides `won` by reading the ref back (#1615), so a failed read there means the verdict is
*unknown*, not *lost* — reporting FAIL would repeat the #1615 fault from the other side, and
the natural response to a FAIL (release and move on) hands a possibly-held issue away.
`PushResult` gained `read_error` / `state_unknown`; `cmd_claim` and `cmd_renew` fail closed
on it. The pre-push snapshot read is advisory (it only names a previous owner in a failure
message), so it degrades to "unknown" rather than aborting. The retry loop no longer fires
on an unreadable ref — retrying cannot fix a transport that cannot read.

**Parent lookups fail closed.** `_remote_tip_sha` in `claim` and `renew` supplies the parent
that makes the push fast-forward; proceeding without it would build a parentless commit and
push over the ref.

## Tasks

- [x] Thread the resolved `remote` through `_read_head` (all five commands, incl. `status`)
- [x] Raise `LeaseReadError` from `_remote_lease`; fail closed in every command
- [x] Carry an unreadable verdict on `PushResult` and fail closed on it
- [x] Guard the `_remote_tip_sha` parent lookups
- [x] Reject a named `--remote` this repository does not have, rather than substituting one
      (second pass — see "A named remote is honoured or rejected" below)
- [x] Tests: `--remote` reads the named remote; read failure is non-zero and never
      "unclaimed"; CAS still yields exactly one winner
- [x] Prove the new tests fail against the pre-fix lib

## A named remote is honoured or rejected, never substituted

The first pass left one hole open in the same mechanism, called out in its own Notes as
"left alone here". `_resolve_remote` still answered an explicit `--remote` with a fallback:

```python
if name:
    try:
        url = _git_ok("remote", "get-url", name, cwd=repo).stdout.strip()
        return name if url else "origin"          # ← a typo'd name became `origin`
    except subprocess.CalledProcessError:
        return "origin"                            # ← and so did a name that is not configured
```

So `--remote githbu` did not fail — it arbitrated against `origin`, a host the caller never
named, with the same class of fail-open as reading `github` regardless of `--remote`. It is
also *unlucky* to fail: in a checkout that happens to have an `origin`, the typo reads as a
successful claim against the wrong host.

`_resolve_remote` now honours an explicit name or rejects it, via `UnknownRemoteError`; the
`github` → `origin` walk survives, but only when the caller named nothing, where a best-effort
choice is the point. `main` resolves through `_resolve_for_cli`, which prints git's own words
and exits 2 — so all four verbs reject the name, not just `status`.

Measured, pre-second-pass, against the merged lib (`tests/unit/test_issue_lease.sh`, the
`unknown remote` case):

```
FAIL: unknown remote: does not name the requested remote: ERROR: cannot read lease for
  issue #701 from remote 'origin': fatal: 'origin' does not appear to be a git repository
85 tests: 84 passed, 1 failed
```

The exit code was right by luck — the substitution failed at `ls-remote` instead of at
resolution — which is exactly why the test asserts the *name*, not the code.

## Verification

`bash tests/unit/test_issue_lease.sh` — **85 tests, 85 passed, 0 failed** (was 71 before this
change: the `--remote` cases, the fail-closed matrix, and the CAS re-check).

New sections, all green against the fix:

- `=== issue-lease reads and pushes against --remote (#2119) ===` — 10 cases. Two bare
  remotes share one issue: `status 600 --remote side` reads `side` (pre-fix it printed
  `github`'s holder), a `github` lease does **not** block a claim against `side`, `side`'s
  own lease **does** block the next `side` claim, and the same issue can be leased on both
  remotes independently.
- `=== issue-lease read failure fails closed (#2119) ===` — 30 cases across all four
  commands, plus an unknown remote name (each of the four verbs) and a configured-but-URL-less
  remote: non-zero exit, no "unclaimed", the requested name echoed back, and nothing pushed.
- `=== issue-lease CAS survives the remote threading (#2119) ===` — 5 rounds of two
  concurrent claims, each with exactly one winner and one loser, and a surviving ref that
  names one racer. Exit 2 is counted separately as a regression.

Against the pre-fix lib the same suite reports **17 failures**, and against the merged lib
(the `--remote` half only, the second pass above) **1**. So the tests discriminate at both
steps.

`make test` cannot run in this worktree: `check-ci-parity` and `check-hook-fast-lane` read
`.github/workflows/ci.yml`, which is absent from the checkout (repo-wide, not caused by this
change). The lease suite is the gate this change touches and it is wired into
`make -C tests/unit run` via `check-issue-lease`.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The sibling failure mode in #2135 (`check-unmerged-branches.sh` reading a git rev-list
  failure) is a separate script and a separate fix.
- The second pass only changes behaviour for a caller that *named* a remote this repository
  does not have. A caller that named nothing still walks `github` → `origin` → `origin`, which
  is what every existing caller (dispatch.py, session-start.sh) relies on; that walk is
  unchanged, so no caller's default remote moved.
- A `--remote` run that reads *successfully* from a remote nobody has claimed against now
  returns "unclaimed" — correct, and a behaviour change worth noting: previously such a run
  was answering from `github` regardless.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]