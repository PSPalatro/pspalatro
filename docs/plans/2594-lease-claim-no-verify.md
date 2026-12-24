---
type: doc
status: done
area: tooling
tags: [issue-lease, git, push]
---

# Plan: #2594 — claim ref pushes bypass the code pre-push hook

**Current** — implemented for #2594; once landed it is the record of the decision.
**Issue:** [#2594](https://github.com/scotthawes/PSP-Latro/issues/2594)

## Problem

`lease claim` pushed `refs/heads/claims/issue-N` through the checkout's pre-push
hook. From a dirty checkout the code lane refused the push, and `issue-lease`
reported only "could not push claim ref" without the hook's reason. A lease is
bookkeeping, not source code.

## Fix

- Push claim refs (and the release deletion) with `git push --no-verify`; the
  code pre-push lane continues to judge source pushes.
- Extend `tests/unit/test_issue_lease.sh` with a fixture whose pre-push hook
  exits 1 and a staged dirty file; claim must still succeed and be readable.

## Verification

- `bash tests/unit/test_issue_lease.sh`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
