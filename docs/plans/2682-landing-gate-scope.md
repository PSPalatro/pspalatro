---
type: doc
status: done
area: project
tags: [tooling, gate, golden]
---

# Plan: #2682 — make the landing gate minutes-scale

**Current** — implemented for #2682; once landed it is the record of the decision.
**Issue:** [#2682](https://github.com/scotthawes/PSP-latro/issues/2682)

## Problem

`landing-gate.sh` defaulted to a serial capture (`JOBS=1`) and `golden-fast.sh`
treated every `src/main.c` edit as shared infra, so a logging/exit-plumbing change
paid the full 25-screen sweep (`~24 min` measured). The Makefile still advertised
`~3-5m`.

## Fix

1. Default `JOBS="${LANDING_GATE_JOBS:-4}"` in `scripts/gates/landing-gate.sh`.
2. Special-case `src/main.c` in `golden-fast.sh`: inspect the committed main.c
   diff; only lines touching unity `#include` or draw/text/frame tokens force
   the FULL sweep. Non-visual plumbing falls through to the diff-scoped set and
   core backstop.
3. Correct the budget claim in the Makefile and record the defaults in
   `docs/project/WORKFLOWS.md`.
4. Extend `tests/unit/check_check_family.sh` with logging-only vs `#include`
   main.c fixtures and a landing-gate default-jobs guard.

## Verification

- `PATH=.../3.12/bin:$PATH bash tests/unit/check_check_family.sh`
- `edit-gate --base origin/main`
- `check-chg-record`, `check-doc-index`, `check-context`

## Record

- Change record: `docs/changes/CHG-2682-landing-gate-scope.md`.
