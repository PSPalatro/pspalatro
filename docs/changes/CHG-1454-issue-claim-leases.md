---
type: change
status: archived
area: project
tags: [chg, issue,claim,leases]
created: |
---

# CHG-1454-issue-claim-leases

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

`scripts/pre-flight-claim-check.sh` checks the `in-progress` label on GitHub, then the claiming session adds the label separately. Two sessions starting within minutes both read the issue as free, both pass the check, and both add the label — producing duplicate work with no audit trail. Observed live on #1332.

## Approach

Replace the label-only protocol with Git-ref leases on the `github` remote:

- Each claim creates `refs/heads/claims/issue-N` on the remote via a fast-forward-only push.
- The claim payload (session ID, timestamps) is stored in the commit message.
- Two concurrent pushes to the same ref: Git rejects the non-fast-forward; only one succeeds.
- After push, the winner verifies its commit is the remote tip (handles edge cases where both pushes succeed).
- Expired leases (TTL-based, default 6h) are automatically overridden by new claims.
- Labels and comments remain informational (human scanning, audit trail); the Git ref is the source of truth.

Commands: `issue-lease claim|renew|release|status`.

## Tasks

- [x] Implement `scripts/lib/issue_lease.py` + `scripts/issue-lease.sh` launcher
- [x] Concurrent race test (deterministic, bare-remote, 5 runs)
- [x] TTL expiry test
- [x] Basic lifecycle test (claim/status/release)
- [x] CHG record + INDEX row

## Verification

- [x] `bash tests/unit/test_issue_lease.sh` — 14/14 pass
- [x] 5 independent race runs: exactly one winner each time
- [x] `bash scripts/check-chg-record.sh` — record valid

## Notes

- AGENTS.md workflow update (approval-gated) is a follow-up; the script is backward-compatible with the existing label protocol.
- The `claims/issue-N` branches on the remote are ephemeral; stale branches from dead sessions expire via TTL.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
