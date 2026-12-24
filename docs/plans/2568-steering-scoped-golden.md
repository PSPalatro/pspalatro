---
type: doc
status: done
area: project
tags: [golden, steering, docs]
---

# Plan: #2568 — steering names the scoped golden record

**Current** — implemented for #2568; once landed it is the record of the decision.
**Issue:** [#2568](https://github.com/scotthawes/PSP-Latro/issues/2568)

## Problem

`AGENTS.md`'s Versioning section said a changed build number changes two
goldens, then prescribed plain `make golden-update` (all screens, twice), and
did not point at the golden README that explains the map, deny-list/closure
and scoping. The cheap scoped idiom was undocumented in steering.

## Fix

- Update the Versioning line to name the two screens (`menu:0 title:4`) and
  the exact scoped command:
  `make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0 title:4"'`.
- Point at `tests/integration/golden/README.md` for the map, shared-infra
  closure and how a run is scoped; keep the explanation there, not duplicated
  here.
- Add `tests/unit/check_steering_scoped_golden.sh` + checks fragment asserting
  the steering names the screens/command/README and that the documented command
  prints exactly those two screens with `--print-only` (no runtime needed).

## Verification

- `make -C tests/unit check-steering-scoped-golden`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
