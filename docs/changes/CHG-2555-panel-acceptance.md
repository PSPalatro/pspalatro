---
type: doc
status: done
area: project
tags: [panel, acceptance, golden, tooling]
---

# CHG-2555-panel-acceptance

Issue: https://github.com/scotthawes/psp-latro/issues/2555

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The panel system's region tickets (#2547–#2554) closed individually, but
panel.md §6's acceptance pass had no single command and still described golden
re-records as required where a runtime exists. That conflicted with the #2585
frozen-baseline policy (no per-screen drip re-records; a deliberate all-25
refresh is the only route back). #2555's body was rewritten to the current five
checks (overflow, registry, bands, locks, goldens) and the frozen-golden rule.

## Approach

- Add `scripts/gates/panel-acceptance.sh` and `make panel-acceptance`: build and
  run the real `test_panel` suite (overflow, registry, bands, locks against the
  real tree, via `ui_find_by_id(ui_screen_root(...), …)` in the existing suite),
  then run `check-golden-stale.py --all` and report the golden tier explicitly:
  - exit 0 → `GOLDEN: CLEAN — live pixel baseline`
  - exit 5 → `GOLDEN: FROZEN / KNOWN-STALE (#2585) — explicit deferral, NOT GREEN`
  - any other exit → `GOLDEN: COULD-NOT-AUDIT …` and script exit 2 (incomplete, never green).
- Panel build/test failures exit 1. The script never records goldens.
- Note the command and frozen-baseline reporting in `docs/design/specs/panel.md` §6.
- Add hermetic control `tests/unit/check_panel_acceptance.sh` (`check-panel-acceptance`)
  covering frozen, clean, could-not-audit, build-failure and test-failure branches.

## Tasks

- [x] One command runs overflow/registry/bands/locks plus golden status.
- [x] Panel checks assert the real tree (existing `test_panel`).
- [x] Frozen goldens reported explicitly as NOT GREEN; unreadable state is could-not-audit.
- [x] Issue body reconciled with #2585 policy; no per-screen golden re-record.

## Verification

- [x] `make -C tests/unit check-panel-acceptance` / `check-gate-wiring`
- [x] `make panel-acceptance` (panel suite passes; golden tier FROZEN / KNOWN-STALE, NOT GREEN)
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] `docs/design/specs/panel.md` §6 updated with the acceptance command and
      frozen-golden reporting; no key-file/architecture change.

## Notes

Screens moved by the panel work were named in each child change record
(#2547–#2554); the baseline itself remains frozen under #2585. The deliberate
all-25 refresh remains the only way back to pixel gating.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
