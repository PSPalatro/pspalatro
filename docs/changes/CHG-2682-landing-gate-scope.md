---
type: doc
status: done
area: project
tags: [tooling, gate, golden]
---

# CHG-2682-landing-gate-scope

Issue: https://github.com/scotthawes/PSP-latro/issues/2682

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

`make landing-gate` is documented as a minutes-scale handoff gate, but two
settings compounded to make it a release-gate full sweep whenever `src/main.c`
was touched:

1. `scripts/gates/landing-gate.sh` defaulted `JOBS` to 1, so even a scoped run
   was serial (`~14 min` compare-only).
2. `src/main.c` sits on the golden `shared_infra` deny-list, so any edit there —
   including logging path or exit-order plumbing — forced the full 25-screen
   sweep.

Also the Makefile budget comment still claimed `~3-5m`, which was not true for
the worst case.

## Approach

- Default `landing-gate.sh` captures to 4 workers (`LANDING_GATE_JOBS` still
  overrides; `--jobs` unchanged), matching `golden-gate.sh`'s default cap.
- In `golden-fast.sh`, make `src/main.c` escalation content-aware: when the
  committed diff touches only lines without unity `#include` or draw/text/frame
  tokens, keep the diff-scoped set plus the core backstop; any suspicious token
  keeps the full sweep. Other `shared_infra` files remain unconditional.
- Correct the budget claim in the Makefile and document the 4-worker default and
  content-aware main.c rule in `docs/project/WORKFLOWS.md`.
- Extend `tests/unit/check_check_family.sh` with fixtures proving a logging-only
  main.c edit stays scoped, a unity-include main.c edit escalates to the FULL
  sweep, and landing-gate still defaults to 4 workers.

## Tasks

- Updated `scripts/golden-fast.sh` with content-aware main.c escalation.
- Updated `scripts/gates/landing-gate.sh`, `Makefile`, `docs/project/WORKFLOWS.md`.
- Added the selftest cases in `tests/unit/check_check_family.sh`.
- Documented the plan in `docs/plans/2682-landing-gate-scope.md` and linked it in
  `docs/README.md`.

## Verification

- [x] `check-check-family` selftest passes (including the new main.c scope cases)
- [x] `bash scripts/gates/edit-gate.sh --base origin/main` (after final edit)
- [x] `check-chg-record`, `check-doc-index`, `check-context`
- [ ] Live emulator timing — another session handles hardware/merge

## Context sync

- [x] Yes — `docs/project/WORKFLOWS.md` documents the new landing-gate defaults.

## Notes

The main.c classifier is deliberately conservative: it is a token check over
changed lines, and any match for draw/text/frame/unity include keeps the FULL
sweep. Only clearly non-visual plumbing falls through to diff-scoped scoping.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
