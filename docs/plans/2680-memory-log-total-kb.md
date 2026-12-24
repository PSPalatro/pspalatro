---
type: doc
status: done
area: tooling
tags: [debug-log, memory, instrumentation]
---

# Plan: #2680 — remove the fabricated total_kb memory field

**Current** — implemented for #2680; once landed it is the record of the decision.
**Issue:** [#2680](https://github.com/scotthawes/PSP-Latro/issues/2680)

## Problem

The memory log line wrote `total_kb` as a literal `32 * 1024`, not a
measurement (`src/debug_log_cats.c`). That fabricated value was the only
evidence for the claim that MEMSIZE=2 was not honoured; real free/max block
values and the heap size show the partition is larger than 32 MB. The issue's
re-scoped defect is the unmeasured field itself.

## Fix

Delete `dbg_int("total_kb", 32 * 1024)` from `debug_log_memory()`, keeping the
real `free_kb` and `max_block_kb` measurements, and add a host check that pins
the absence of the fake field and the presence of the measured ones.

## Verification

- `make -C tests/unit check-memory-log-fields`
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
