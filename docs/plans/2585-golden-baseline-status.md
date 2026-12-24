---
type: doc
status: done
area: tooling
tags: [golden, workflow, verification]
---

# Plan: #2585 — freeze the stale pixel golden baseline and make its status explicit

**Current** — implemented for #2585; once landed it is the record of the decision.
**Issue:** [#2585](https://github.com/scotthawes/PSP-latro/issues/2585)

## Problem

The steering says `make landing-gate` is the handoff gate and requires its pixel
stage to exit 0, but the committed 25-screen golden baseline is entirely stale:
`python3 scripts/check-golden-stale.py --all` reports 25/25 screens 309–792
commits behind, and a full `golden-sweep --jobs 4` matched 0 of 25 in 779s.
Change records call this the standing decision not to re-record; `#2585` is the
tracked debt. Agents still spend sessions chasing individual screens or running
full sweeps to rediscover the frozen state.

## Decision

Treat the pixel golden tier as **frozen / known-red until a deliberate all-25
baseline refresh**:

1. Add `make golden-status` as the cheap, runtime-free preflight that reports
   the stale set (`scripts/check-golden-stale.py --all`).
2. Add `landing-gate --no-pixels` so handoff can still prove cold-boot markers
   and CI state without pretending the frozen pixel baseline is a verdict.
   Pixel mode remains available and unchanged for a refreshed baseline.
3. Update `AGENTS.md`, `docs/project/WORKFLOWS.md` and the golden README to
   state the frozen status, point at `make golden-status` before any sweep, and
   make the handoff instruction accurate. Correct the stale statements that
   the menu draws a live `__DATE__ __TIME__` stamp (masked under
   `FRAMEBUFFER_DUMP`) and that the pre-TTF tolerance table still describes
   current text movement.
4. Add a test for the landing-gate pixel-skip path, so the tooling cannot
   silently regress into forcing the known-red stage again.

## Verification

- `make -C tests/unit check-landing-gate-pixels` (new)
- `make golden-status` — shows the 25 stale screens without a runtime
- `edit-gate`, `check-chg-record`, `check-doc-index`, `check-context`
- `make landing-gate LANDING_GATE_ARGS=--no-pixels` dry path via the unit fixture

## Record

- Change record: `docs/changes/CHG-2585-golden-baseline-status.md`.
