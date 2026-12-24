---
type: doc
status: done
area: tooling
tags: [status, public-sync, tooling, 3043]
---

# CHG-3043-status-check-review-fixes

Issue: https://github.com/scotthawes/PSP-latro/issues/3043

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Code review of #3038 found that `--check-online` regenerated the identity block
at the current mainline tip, so a page one commit earlier within the 120-commit
freshness bound (or generated in a differently named public clone) failed; a
missing or failing `gh` raised a traceback instead of exit 2; and the online
check was skipped whenever offline problems existed.

## Approach

- `scripts/doc-status.py`: `identity_block()` accepts the stamped sha and ref
  label; `--check-online` compares the identity and issue-queue blocks against
  that stamped identity and GitHub, so freshness stays the offline bound and
  public-clone labels are stable. `run_gh`/`gh_json`/`gh_list` turn missing
  `gh`, non-zero exit and malformed output into `[COULD NOT AUDIT]` exit 2.
  Online block comparison now runs even when offline problems are present.
  Shared `split_block` backs `replace_block`/`block_text`.
- `tests/unit/check_doc_status_selftest.sh`: competing private `origin/main`
  vs `PSP_LATRO_REF`, mainline advance within the bound, failing/missing `gh`
  exit 2, and online check reported alongside an offline problem (25 cases).
- Docs: `CHANGELOG.md`, `docs/project/WORKFLOWS.md` (`make status-check`), and
  the `flip-runbook.md` public-sync section moved after step 10 and keyed on
  the public remote URL.

## Tasks

- [x] Write the plan and extend the selftest first.
- [x] Fix the online semantics and `gh` error handling in `doc-status.py`.
- [x] Update docs, CHANGELOG and the CHG record.
- [x] Run the selftest and gates.

## Verification

- [x] `bash tests/unit/check_doc_status_selftest.sh` (25 cases)
- [x] `python3 scripts/check-doc-index.py`, `check-context.sh`,
      `check-docs-portable.py`, `check-chg-record.sh origin/main`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main`, `make landing-gate`

## Context sync

- [x] Yes — `docs/project/WORKFLOWS.md`, `docs/project/flip-runbook.md`,
      `CHANGELOG.md`, `docs/README.md` plan row.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/plans/3043-status-check-review-fixes|Plan: #3043]]
- [[HOME|Back to Home]]
