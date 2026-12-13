---
type: decision
status: accepted
area: ui
tags: [adr]
date: "2026-10-16"
---

**Current** — accepted architecture decision record.

# ADR-0001: ui_add_child reports allocation failure instead of dropping silently

## TL;DR
> `ui_add_child` returns `bool` and owns child-pointer growth policy, so allocation failure is observable at the interface rather than a silently dropped child.

## Context

`ui_add_child` grew the child-pointer array with a bare `realloc` and returned `void`. On allocation failure it silently returned, leaving the caller believing the child was attached. The multiplication feeding the new capacity could itself overflow before any guard ran. Hundreds of call sites across screen builders depend on append succeeding.

## Decision

Centralize growth inside `ui_add_child` with a `bool` contract (`true` appended, `false` rejected): validate capacity before doubling (`INT_MAX / 2` guard), size the allocation in `size_t` with an overflow guard, and return `false` on realloc failure. Growth stays doubling-only with no shrinking, preserving observable behavior. Callers may ignore the result as an expression statement; the failure edge is now testable through the interface.

## Consequences

- Allocation/capacity failure is assertable in host tests without pool internals.
- Existing callers are source-compatible; gradual adoption of `false` handling is possible per builder.
- The seam stays narrow (append acceptance), not a memory-compaction API.

## Alternatives Considered

- Abort on allocation failure: rejected — a PSP UI should degrade, and builders already tolerate missing nodes.
- Inline small-buffer per node with spillover: rejected — pays per-node cost on leaf-heavy trees for no measured gain.
- Shrinking on remove: rejected — realloc churn with no layout benefit.

## References

- [[HOME|Back to Home]]
