---
type: doc
status: done
area: tooling
tags: [plan, status, public-sync, 3043]
---

# Plan: #3043 — status-check review fixes

**Current** — implemented for #3043; once landed it is the record of the decision.
**Issue:** [#3043](https://github.com/scotthawes/PSP-latro/issues/3043)

## Goal

Correct the findings from the #3038 code review in `scripts/doc-status.py` and
its docs/tests.

## Changes

1. **Online check uses the stamped sha** — `identity_block()` accepts an
   explicit sha and ref label; `--check-online` regenerates both blocks from
   the stamped sha/label (freshness stays the offline 120-commit bound) and
   compares the issue queue block with `gh`. A page one commit behind the
   mainline tip remains valid; a public-clone label does not fail against a
   differently named public ref.
2. **Clean `gh` failure** — missing `gh`, non-zero `gh`, or malformed/non-JSON
   output raises a `SystemExit` that `--check-online` reports as
   `[COULD NOT AUDIT]` with exit 2, never a traceback.
3. **Always check online blocks** — `--check-online` attempts the online block
   comparison even when the offline checks reported a problem, so a stale
   queue is still named alongside a stale stamp.
4. **Docs + tests** — add the `CHANGELOG.md` entry, a `make status-check`
   pointer in `docs/project/WORKFLOWS.md`, fix the runbook wording (remote URL,
   and keep the ten numbered steps contiguous); extend
   `tests/unit/check_doc_status_selftest.sh` with competing `origin/main` vs
   `PSP_LATRO_REF`, a mainline advance within the bound, missing/broken `gh`
   exit 2, and an online check alongside an offline problem.

## Seams under test

- `scripts/doc-status.py` CLI in `tests/unit/check_doc_status_selftest.sh`
  (fixture repo + stub `gh`).

## Verification

- `bash tests/unit/check_doc_status_selftest.sh`
- doc checks (`check-doc-index.py`, `check-context.sh`, `check-docs-portable.py`,
  `check-chg-record.sh origin/main`)
- `bash scripts/gates/edit-gate.sh --base origin/main`, `make landing-gate`
