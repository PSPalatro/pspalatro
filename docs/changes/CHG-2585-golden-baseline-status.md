---
type: doc
status: done
area: tooling
tags: [golden, workflow, verification]
---

# CHG-2585-golden-baseline-status

Issue: https://github.com/scotthawes/PSP-latro/issues/2585

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The steering required `make landing-gate` (pixel stage exit 0) as the handoff
gate, while the committed 25-screen golden baseline is entirely stale:
`python3 scripts/check-golden-stale.py --all` reports 25/25 screens 309–792
commits behind `origin/main`, and a full `golden-sweep --jobs 4` matched 0/25 in
779s. Many change records already call this the standing decision not to
re-record and point at `#2585`.

In that state the tooling wasted sessions: agents chased individual screens or
ran an expensive full sweep to rediscover a frozen baseline, while
`landing-gate` could not exit 0. The golden docs also carried two stale facts:
the menu's `__DATE__ __TIME__` stamp is masked to `00:00:00` under
`FRAMEBUFFER_DUMP`, and the old label-only tolerance table predates the runtime
TTF font change (#2951), where the current menu mismatch is 1,216 px against a
652 px budget.

## Approach

- Add `make golden-status`, a runtime-free (<1 s) preflight wrapping
  `scripts/check-golden-stale.py --all`; exit 5 means stale, 0 clean.
- Add `landing-gate.sh --no-pixels`: skips the diff-scoped pixel stage
  explicitly while keeping cold-boot markers and CI state active; the default
  path still calls `golden-fast` unchanged.
- Update `AGENTS.md`, `docs/project/WORKFLOWS.md`, `tests/integration/golden/README.md`,
  `README.md`, `CONTRIBUTING.md` and `docs/STATUS.md` to state that the committed
  pixel baseline is frozen/known-red (#2585), point at `make golden-status`
  before any sweep/re-record, use `LANDING_GATE_ARGS=--no-pixels` for handoff,
  and require a deliberate all-25 refresh before turning pixel gating back on.
- Fix the stale menu timestamp statement and annotate the tolerance table in
  the golden README; update the menu source list to match `golden.json`, and
  name the pre-existing `check_golden_fixtures.py`/`booster_row.h` map gap in
  AGENTS' known-red list.
- Add `tests/unit/check_landing_gate_pixels.sh` + `checks/landing-gate-pixels.mk`
  to pin the skip behaviour, the default pixel path, and the `golden-status`
  target.

## Tasks

- [x] `Makefile`: `golden-status` target + `.PHONY`.
- [x] `scripts/gates/landing-gate.sh`: `--no-pixels`, header/usage/exit docs.
- [x] Steering + golden docs aligned to the frozen-baseline decision.
- [x] New unit check `check-landing-gate-pixels`.

## Verification

- [x] `make -C tests/unit check-landing-gate-pixels` — 8 passed, 0 failed
- [x] `make -n golden-status` — runs `check-golden-stale.py --all`
- [x] `make golden-status` — reports 25/25 stale without a runtime
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`
- [x] `bash -n scripts/gates/landing-gate.sh tests/unit/check_landing_gate_pixels.sh`

## Context sync

- [x] Yes — updated `AGENTS.md`, `docs/project/WORKFLOWS.md`, golden README,
  `README.md`, `CONTRIBUTING.md` and `docs/STATUS.md` for the frozen baseline
  and handoff command.

## Notes

The pixel baseline stays available behind the default `landing-gate` path and
`make golden-test`/`golden-sweep`; only the handoff default instruction changes
while `#2585` is open. The route back is one deliberate all-25 refresh from a
runtime deployed from the current tree, not drip-fed individual re-records.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
