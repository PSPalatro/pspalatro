---
type: doc
status: done
area: tooling
tags: [issue-lease, git, push]
---

# CHG-2594-lease-claim-no-verify

Issue: https://github.com/scotthawes/PSP-Latro/issues/2594

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`lease claim` pushed `refs/heads/claims/issue-N` through the checkout's
pre-push hook. On a dirty or failing checkout the code hook refused the push,
and `issue-lease` reduced the hook's reason to "could not push claim ref" —
sending agents after lease/CAS hypotheses instead of the dirty tree. A lease
ref is bookkeeping, not source code.

## Approach

- `scripts/lib/issue_lease.py`: pass `--no-verify` to the claim push (both
  attempt and retry) and to the release deletion push, so the code pre-push
  lane keeps judging source pushes but never blocks or masks a lease operation.
- `tests/unit/test_issue_lease.sh`: add a wrapper that stands in for the code
  hook (local file pushes skip real pre-push hooks) and refuses claim-ref
  pushes without `--no-verify`; stage a dirty file and assert claim + status +
  release succeed through it. All existing CAS/retry/error-message tests remain
  (101 tests pass).

## Tasks

- [x] `--no-verify` on claim push attempts, retry, and release deletion.
- [x] Regression test for a dirty checkout with a refusing pre-push guard.
- [x] Plan `docs/plans/2594-lease-claim-no-verify.md` and docs/README row.

## Verification

- [x] `bash tests/unit/test_issue_lease.sh` — 101 passed, 0 failed
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — lease push transport behavior only; no workflow/context changes.

## Notes

Chose the `--no-verify` option from the issue proposal: claim refs carry only a
lease commit on the empty tree, while source pushes still pass the pre-push
lane. `_report_push_error` remains for real transport failures.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
