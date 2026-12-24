---
type: doc
status: done
area: tooling
tags: [golden, scope]
---

# Plan: #2569 — new source files inherit their module's screens

**Current** — implemented for #2569; once landed it is the record of the decision.
**Issue:** [#2569](https://github.com/scotthawes/PSP-Latro/issues/2569)

## Problem

An untracked new file under `src/` widened the golden scope to every screen
because no screen declared it. A new file beside declared module siblings (for
example a new header beside `src/screen/shop.c`) should inherit those siblings'
screens; a new file with no declared sibling still sweeps every screen as the
conservative fallback.

## Fix

- `scripts/golden-scope.sh`: for each untracked `src/` file, find declared
  sources in the same directory with the same basename stem (module siblings);
  union the screens declaring them and emit a reason line naming the new file,
  sibling and inherited screens. No sibling → full sweep naming the orphan.
- `tests/unit/check_golden_scope.sh`: pins a new a hypothetical new header src/screen/shop.h inheriting
  shop/runinfo/booster/booster_hand and an orphan a hypothetical orphan src/new_module/new.c
  widening to all 25 with its reason.
- Add plan/change record/docs index row.

## Verification

- `bash tests/unit/check_golden_scope.sh` — 11 passed, 0 failed
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
