---
type: decision
status: accepted
area: process
tags: [adr]
date: "2026-10-16"
---

**Current** — accepted architecture decision record.

# ADR-0003: Toolchain absence is environment signal, never a code verdict

## TL;DR
> A missing PSP toolchain reports `env-missing` and stops there; it must never read as a test failure, and no leniency flag may hide a real failure behind it.

## Context

Cold-clone CI on images without `psp-config` failed in a way indistinguishable from a code failure, repeatedly stalling integration on branches with green unit tests. Conversely, any skip-on-missing-toolchain behavior would let real breakage hide behind an environment label.

## Decision

Separate the two questions: the toolchain environment check always exits 0 with `ok` vs `env-missing` status and runs before any build output; code gates keep their failure semantics untouched, with no `continue-on-error` and no skipped-on-missing behavior. Integration notes report environment red as environment, and merge using the mergeable-plus-green-checks matrix.

## Consequences

- Integrators stop debugging code that is not broken.
- The check can never suppress a failure — worst case it adds one log line.
- Local `pre-merge-check` remains the authority when CI minutes are unavailable.

## Alternatives Considered

- `continue-on-error` on toolchain jobs: rejected — converts real failures into warnings silently.
- Installing the full PSP toolchain on every runner: rejected — minutes cost with no code-quality return for host-only lanes.
- Merging through red toolchain jobs without comment: rejected — normalizes red gates.

## References

- [[HOME|Back to Home]]
