---
type: doc
status: done
area: tooling
tags: [debug-log, memory, instrumentation]
---

# CHG-2680-memory-log-total-kb

Issue: https://github.com/scotthawes/PSP-Latro/issues/2680

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The issue's original claim — MEMSIZE=2 was ignored because the app reported a
32 MB partition — rested on `debug_log_memory()` emitting
`dbg_int("total_kb", 32 * 1024)`. That field was a literal, not a measurement;
real `free_kb` / `max_block_kb` values plus the heap carve are consistent with
the 64 MB partition. The issue comment re-scoped the remaining defect to that
fabricated field.

## Approach

- Delete the `total_kb` emit from `debug_log_memory()` in
  `src/debug_log_cats.c`; keep the measured `free_kb` and `max_block_kb` fields
  and add a comment recording why there is no partition-size field.
- Add `tests/unit/check_memory_log_fields.py` + `checks/memory-log-fields.mk`
  to pin both halves: no fabricated `total_kb`, measured fields still present.
- Add plan `docs/plans/2680-memory-log-total-kb.md` and docs/README row.

## Verification

- [x] `make -C tests/unit check-memory-log-fields` — PASS
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — instrumentation field removal; no broader workflow change.

## Notes

`edit-gate` reports a coverage gap for `src/debug_log_cats.c`: it is a unity-only
sibling included by `src/main.c`, and no host suite links it; `test_debug_log`
covers the core logger only. The source guard `check-memory-log-fields` pins the
field contract until a host-linkable split exists.

No partition-size value is claimed in the log now; `free_kb` and
`max_block_kb` remain actual `sceKernel*FreeMemSize` readings.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
