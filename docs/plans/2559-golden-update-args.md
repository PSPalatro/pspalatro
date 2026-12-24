---
type: doc
status: done
area: tooling
tags: [golden, tests]
---

# Plan: #2559 — validate golden-update screen pairs and repeated flags

**Current** — implemented for #2559; once landed it is the record of the decision.
**Issue:** [#2559](https://github.com/scotthawes/PSP-Latro/issues/2559)

## Problem

The retro's golden-update finding: repeated `--screens` flags silently
overrode each other (recording fewer screens than requested), and an unchecked
`name:id` pair could capture another screen under the wrong name.

## Fix

- `scripts/golden-update.sh` rejects a second `--screens` flag, rejects
  `--screens` combined with `--all`, validates every pair against
  `GOLDEN_ALL_SCREENS`, and refuses a wrong id naming the expected slot.
- Add `tests/unit/check_golden_update_args.sh` + checks fragment pinning all
  argument failures and the valid two-screen print-only selection.

## Verification

- `make -C tests/unit check-golden-update-args`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
