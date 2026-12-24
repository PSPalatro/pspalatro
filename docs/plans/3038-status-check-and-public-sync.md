---
type: doc
status: done
area: tooling
tags: [plan, status, public-sync, 3038]
---

# Plan: #3038 — status online check and public-sync base override

**Current** — implemented for #3038; once landed it is the record of the decision.
**Issue:** [#3038](https://github.com/scotthawes/PSP-latro/issues/3038)

Two retrospective follow-ups in one tooling change:

1. **Honour `PSP_LATRO_REF` in `scripts/doc-status.py`** — a public-sync branch
   checked out in a private-clone worktree must not measure freshness against
   the private `origin/main`. This mirrors `tests/unit/check_suite_erosion.sh`,
   which already accepts `PSP_LATRO_REF`.
2. **Detect stale generated queues online** — `doc-status.py --check` is
   deliberately offline and cannot notice that GitHub has fewer open issues than
   the generated queue block says. Add `--check-online`, wired as
   `make status-check`, which regenerates the two blocks with `gh` and compares
   them to the committed page, naming `make status` as the remedy.
3. Document the public-sync workflow in `docs/project/flip-runbook.md` and add
   the closure hint to `AGENTS.md`.

Seams under test: the `scripts/doc-status.py` CLI (`--check` with
`PSP_LATRO_REF`, `--check-online` with a stub `gh`) inside
`tests/unit/check_doc_status_selftest.sh`.

Verification: selftest, `make edit-gate`, `make landing-gate`, doc checks.
